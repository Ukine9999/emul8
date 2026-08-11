#include <Emul8/Adapters/Windows/CurrentProcessMemoryProvider.h>

#include "WindowsMemoryProviderInternal.h"

namespace Emul8::Adapters::Windows
{
    Api::Result<Api::MemoryRegion> CurrentProcessMemoryProvider::QueryRegion(std::uint64_t address) const
    {
        return Internal::QueryProcessMemory(GetCurrentProcess(), address);
    }

    Api::Result<void> CurrentProcessMemoryProvider::ReadMemory(std::uint64_t address, std::span<std::byte> destination) const
    {
        return Internal::ReadProcessMemoryExact(GetCurrentProcess(), address, destination);
    }

    Api::Result<void> CurrentProcessMemoryProvider::WriteMemory(std::uint64_t address, std::span<const std::byte> source)
    {
        return Internal::WriteProcessMemoryExact(GetCurrentProcess(), address, source);
    }
}
