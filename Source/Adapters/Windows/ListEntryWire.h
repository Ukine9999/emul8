#pragma once

#include <cstdint>

namespace Emul8::Adapters::Windows::Internal
{
    struct ListEntryWire final
    {
        std::uint64_t forwardLink = 0;
        std::uint64_t backwardLink = 0;
    };

    static_assert(sizeof(ListEntryWire) == 0x10);
}
