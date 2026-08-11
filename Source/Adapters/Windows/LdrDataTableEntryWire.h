#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include <Emul8/Api/Byte.h>
#include "ListEntryWire.h"
#include "UnicodeStringWire.h"

namespace Emul8::Adapters::Windows::Internal
{
    struct LdrDataTableEntryWire final
    {
        std::array<Api::Byte, 0x10> reservedBeforeMemoryOrder = { };
        ListEntryWire inMemoryOrderLinks = { };
        std::array<Api::Byte, 0x10> reservedBeforeDllBase = { };
        std::uint64_t dllBase = 0;
        std::array<Api::Byte, 0x8> reservedBeforeImageSize = { };
        std::uint32_t imageSize = 0;
        std::uint32_t imageSizePadding = 0;
        UnicodeStringWire fullDllName = { };
        UnicodeStringWire baseDllName = { };
    };

    static_assert(offsetof(LdrDataTableEntryWire, inMemoryOrderLinks) == 0x10);
    static_assert(offsetof(LdrDataTableEntryWire, dllBase) == 0x30);
    static_assert(offsetof(LdrDataTableEntryWire, imageSize) == 0x40);
    static_assert(offsetof(LdrDataTableEntryWire, fullDllName) == 0x48);
    static_assert(offsetof(LdrDataTableEntryWire, baseDllName) == 0x58);
}
