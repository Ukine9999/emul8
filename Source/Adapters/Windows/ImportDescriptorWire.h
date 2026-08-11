#pragma once

#include <cstdint>

namespace Emul8::Adapters::Windows::Internal
{
    struct ImportDescriptorWire final
    {
        std::uint32_t originalFirstThunk = 0;
        std::uint32_t timeDateStamp = 0;
        std::uint32_t forwarderChain = 0;
        std::uint32_t name = 0;
        std::uint32_t firstThunk = 0;
    };

    static_assert(sizeof(ImportDescriptorWire) == 0x14);
}
