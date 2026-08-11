#include <Emul8/Adapters/Windows/RemoteProcessMemoryProvider.h>

#include "WindowsMemoryProviderInternal.h"

namespace Emul8::Adapters::Windows
{
    RemoteProcessMemoryProvider::RemoteProcessMemoryProvider(HANDLE processHandle)
        : m_processHandle(processHandle)
    {
    }

    Api::Result<Api::MemoryRegion> RemoteProcessMemoryProvider::QueryRegion(Api::GuestAddress address) const
    {
        if (!m_processHandle || m_processHandle == INVALID_HANDLE_VALUE)
        {
            return Api::Result<Api::MemoryRegion>::Failure(
                Api::MakeError(Api::ErrorCode::MissingComponent, "A valid remote process handle is required", address));
        }

        return Internal::QueryProcessMemory(m_processHandle, address);
    }

    Api::Result<void> RemoteProcessMemoryProvider::ReadMemory(Api::GuestAddress address, std::span<Api::Byte> destination) const
    {
        if (!m_processHandle || m_processHandle == INVALID_HANDLE_VALUE)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::ErrorCode::MissingComponent, "A valid remote process handle is required", address));
        }

        return Internal::ReadProcessMemoryExact(m_processHandle, address, destination);
    }

    Api::Result<void> RemoteProcessMemoryProvider::WriteMemory(Api::GuestAddress address, std::span<const Api::Byte> source)
    {
        if (!m_processHandle || m_processHandle == INVALID_HANDLE_VALUE)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::ErrorCode::MissingComponent, "A valid remote process handle is required", address));
        }

        return Internal::WriteProcessMemoryExact(m_processHandle, address, source);
    }

    HANDLE RemoteProcessMemoryProvider::GetProcessHandle() const
    {
        return m_processHandle;
    }
}
