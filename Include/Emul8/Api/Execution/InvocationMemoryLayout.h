#pragma once

#include <cstdint>

#include <optional>

#include <Emul8/Api/Core/AddressRange.h>

namespace Emul8::Api
{
    struct InvocationMemoryLayout final
    {
        AddressRange stackRange = { };
        std::optional<AddressRange> scratchRange = { };
        std::uint64_t returnSentinelAddress = 0;
    };
}
