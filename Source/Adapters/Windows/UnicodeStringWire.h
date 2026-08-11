#pragma once

#include <cstdint>

namespace Emul8::Adapters::Windows::Internal
{
    struct UnicodeStringWire final
    {
        std::uint16_t length = 0;
        std::uint16_t maximumLength = 0;
        std::uint32_t padding = 0;
        std::uint64_t buffer = 0;
    };

    static_assert(sizeof(UnicodeStringWire) == 0x10);
}
