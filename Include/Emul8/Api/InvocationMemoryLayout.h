#pragma once

#include <optional>

#include <Emul8/Api/AddressRange.h>
#include <Emul8/Api/GuestAddress.h>

namespace Emul8::Api
{
    struct InvocationMemoryLayout final
    {
        AddressRange stackRange = { };
        std::optional<AddressRange> scratchRange = { };
        GuestAddress returnSentinelAddress = 0;
    };
}
