#include "RemoteFixtureProcess.h"

#include <array>
#include <stdexcept>
#include <vector>

namespace Emul8Tests
{
    namespace
    {
        void Require(bool condition, const std::string& message)
        {
            if (!condition)
                throw std::runtime_error(message);
        }

        [[nodiscard]] std::wstring GetCurrentExecutablePath()
        {
            std::vector<wchar_t> pathBuffer(512);
            for (;;)
            {
                const DWORD pathLength = GetModuleFileNameW(nullptr, pathBuffer.data(), static_cast<DWORD>(pathBuffer.size()));
                Require(pathLength != 0, "test executable path lookup failed");
                if (pathLength + 1 < pathBuffer.size())
                    return std::wstring(pathBuffer.data(), pathLength);

                pathBuffer.resize(pathBuffer.size() * 2);
            }
        }

        [[nodiscard]] std::uint64_t ParseHexAddress(const std::string& value)
        {
            std::size_t parsedLength = 0;
            const std::uint64_t address = std::stoull(value, &parsedLength, 16);
            Require(parsedLength == value.size(), "remote fixture returned an invalid address");
            return address;
        }

        [[nodiscard]] std::string ReadPipeLine(HANDLE pipeHandle)
        {
            std::string line;
            for (;;)
            {
                char character = 0;
                DWORD bytesRead = 0;
                const BOOL readResult = ReadFile(pipeHandle, &character, 1, &bytesRead, nullptr);
                Require(readResult != FALSE && bytesRead == 1, "remote fixture output ended unexpectedly");
                if (character == '\n')
                {
                    if (!line.empty() && line.back() == '\r')
                        line.pop_back();

                    return line;
                }

                line.push_back(character);
            }
        }

        [[nodiscard]] std::string ReadPipeRemainder(HANDLE pipeHandle)
        {
            std::string output;
            std::array<char, 256> buffer = { };
            for (;;)
            {
                DWORD bytesRead = 0;
                const BOOL readResult = ReadFile(pipeHandle, buffer.data(), static_cast<DWORD>(buffer.size()), &bytesRead, nullptr);
                if (!readResult || bytesRead == 0)
                    break;

                output.append(buffer.data(), bytesRead);
            }

            return output;
        }
    }

    RemoteFixtureProcess::RemoteFixtureProcess()
    {
        auto securityAttributes = SECURITY_ATTRIBUTES();
        securityAttributes.nLength = sizeof(securityAttributes);
        securityAttributes.bInheritHandle = TRUE;

        HANDLE parentReadHandle = nullptr;
        HANDLE childWriteHandle = nullptr;
        Require(CreatePipe(&parentReadHandle, &childWriteHandle, &securityAttributes, 0) != FALSE, "remote fixture output pipe creation failed");
        if (SetHandleInformation(parentReadHandle, HANDLE_FLAG_INHERIT, 0) == FALSE)
        {
            CloseHandle(parentReadHandle);
            CloseHandle(childWriteHandle);
            Require(false, "remote fixture pipe inheritance setup failed");
        }

        const std::wstring executablePath = GetCurrentExecutablePath();
        const std::size_t separator = executablePath.find_last_of(L"\\/");
        const std::wstring fixturePath = executablePath.substr(0, separator + 1) + L"Emul8RemoteFixture.exe";
        std::wstring commandLine = L"\"" + fixturePath + L"\"";
        std::vector<wchar_t> commandLineBuffer(commandLine.begin(), commandLine.end());
        commandLineBuffer.push_back(L'\0');

        auto startupInfo = STARTUPINFOW();
        startupInfo.cb = sizeof(startupInfo);
        startupInfo.dwFlags = STARTF_USESTDHANDLES;
        startupInfo.hStdOutput = childWriteHandle;
        startupInfo.hStdError = childWriteHandle;

        auto processInformation = PROCESS_INFORMATION();
        const BOOL processResult = CreateProcessW(
            nullptr,
            commandLineBuffer.data(),
            nullptr,
            nullptr,
            TRUE,
            CREATE_NO_WINDOW,
            nullptr,
            nullptr,
            &startupInfo,
            &processInformation);
        CloseHandle(childWriteHandle);
        if (processResult == FALSE)
        {
            CloseHandle(parentReadHandle);
            Require(false, "remote fixture process creation failed");
        }

        m_processHandle = processInformation.hProcess;
        m_threadHandle = processInformation.hThread;
        m_outputHandle = parentReadHandle;
        try
        {
            m_functionAddress = ParseHexAddress(ReadPipeLine(m_outputHandle));
            m_markerAddress = ParseHexAddress(ReadPipeLine(m_outputHandle));
        }
        catch (...)
        {
            TerminateProcess(m_processHandle, 1);
            WaitForSingleObject(m_processHandle, 1000);
            CloseHandle(m_outputHandle);
            CloseHandle(m_threadHandle);
            CloseHandle(m_processHandle);
            m_outputHandle = nullptr;
            m_threadHandle = nullptr;
            m_processHandle = nullptr;
            throw;
        }
    }

    RemoteFixtureProcess::~RemoteFixtureProcess()
    {
        if (m_processHandle)
        {
            TerminateProcess(m_processHandle, 1);
            WaitForSingleObject(m_processHandle, 1000);
        }

        if (m_outputHandle)
            CloseHandle(m_outputHandle);
        if (m_threadHandle)
            CloseHandle(m_threadHandle);
        if (m_processHandle)
            CloseHandle(m_processHandle);
    }

    HANDLE RemoteFixtureProcess::GetProcessHandle() const
    {
        return m_processHandle;
    }

    Emul8::Api::GuestAddress RemoteFixtureProcess::GetFunctionAddress() const
    {
        return m_functionAddress;
    }

    Emul8::Api::GuestAddress RemoteFixtureProcess::GetMarkerAddress() const
    {
        return m_markerAddress;
    }

    bool RemoteFixtureProcess::WaitForVerification() const
    {
        return WaitForSingleObject(m_processHandle, 5000) == WAIT_OBJECT_0;
    }

    std::string RemoteFixtureProcess::ReadOutput() const
    {
        return ReadPipeRemainder(m_outputHandle);
    }
}
