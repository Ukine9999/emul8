#pragma once

#include <string>

#include <Windows.h>

#include <Emul8/Api/GuestAddress.h>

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
        [[nodiscard]] Emul8::Api::GuestAddress GetFunctionAddress() const;
        [[nodiscard]] Emul8::Api::GuestAddress GetMarkerAddress() const;
        [[nodiscard]] bool WaitForVerification() const;
        [[nodiscard]] std::string ReadOutput() const;

    private:
        HANDLE m_processHandle = nullptr;
        HANDLE m_threadHandle = nullptr;
        HANDLE m_outputHandle = nullptr;
        Emul8::Api::GuestAddress m_functionAddress = 0;
        Emul8::Api::GuestAddress m_markerAddress = 0;
    };
}
