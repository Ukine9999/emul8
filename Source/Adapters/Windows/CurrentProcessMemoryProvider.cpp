#include <Emul8/Adapters/Windows/CurrentProcessMemoryProvider.h>

#include "WindowsMemoryProviderInternal.h"

namespace Emul8::Adapters::Windows
{
    Api::Result<Api::MemoryRegion> CurrentProcessMemoryProvider::QueryRegion(Api::GuestAddress address) const
    {
        return Internal::QueryProcessMemory(GetCurrentProcess(), address);
    }

    Api::Result<void> CurrentProcessMemoryProvider::ReadMemory(Api::GuestAddress address, std::span<Api::Byte> destination) const
    {
        return Internal::ReadProcessMemoryExact(GetCurrentProcess(), address, destination);
    }

    Api::Result<void> CurrentProcessMemoryProvider::WriteMemory(Api::GuestAddress address, std::span<const Api::Byte> source)
    {
        return Internal::WriteProcessMemoryExact(GetCurrentProcess(), address, source);
    }
}
