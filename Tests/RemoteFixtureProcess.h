#pragma once

#include <cstddef>

#include <string>

#include <Windows.h>

#include <cstdint>
namespace Emul8Tests
{
    class RemoteFixtureProcess final
    {
    public:
        RemoteFixtureProcess();
        ~RemoteFixtureProcess();

        RemoteFixtureProcess(const RemoteFixtureProcess&) = delete;
        RemoteFixtureProcess& operator=(const RemoteFixtureProcess&) = delete;

        [[nodiscard]] HANDLE GetProcessHandle() const;
        [[nodiscard]] std::uint64_t GetFunctionAddress() const;
        [[nodiscard]] std::uint64_t GetMarkerAddress() const;
        [[nodiscard]] bool WaitForVerification() const;
        [[nodiscard]] std::string ReadOutput() const;

    private:
        HANDLE m_processHandle = nullptr;
        HANDLE m_threadHandle = nullptr;
        HANDLE m_outputHandle = nullptr;
        std::uint64_t m_functionAddress = 0;
        std::uint64_t m_markerAddress = 0;
    };
}
