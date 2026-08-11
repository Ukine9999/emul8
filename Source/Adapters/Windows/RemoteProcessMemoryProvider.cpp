#include <Emul8/Adapters/Windows/RemoteProcessMemoryProvider.h>

#include "WindowsMemoryProviderInternal.h"

namespace Emul8::Adapters::Windows
{
    RemoteProcessMemoryProvider::RemoteProcessMemoryProvider(HANDLE processHandle)
        : m_processHandle(processHandle)
    {
    }

    Api::Result<Api::MemoryRegion> RemoteProcessMemoryProvider::QueryRegion(std::uint64_t address) const
    {
        if (!m_processHandle || m_processHandle == INVALID_HANDLE_VALUE)
        {
            return Api::Result<Api::MemoryRegion>::Failure(
                Api::MakeError(Api::EErrorCode::MISSING_COMPONENT, "A valid remote process handle is required", address));
        }

        return Internal::QueryProcessMemory(m_processHandle, address);
    }

    Api::Result<void> RemoteProcessMemoryProvider::ReadMemory(std::uint64_t address, std::span<std::byte> destination) const
    {
        if (!m_processHandle || m_processHandle == INVALID_HANDLE_VALUE)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::EErrorCode::MISSING_COMPONENT, "A valid remote process handle is required", address));
        }

        return Internal::ReadProcessMemoryExact(m_processHandle, address, destination);
    }

    Api::Result<void> RemoteProcessMemoryProvider::WriteMemory(std::uint64_t address, std::span<const std::byte> source)
    {
        if (!m_processHandle || m_processHandle == INVALID_HANDLE_VALUE)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::EErrorCode::MISSING_COMPONENT, "A valid remote process handle is required", address));
        }

        return Internal::WriteProcessMemoryExact(m_processHandle, address, source);
    }

    HANDLE RemoteProcessMemoryProvider::GetProcessHandle() const
    {
        return m_processHandle;
    }
}
