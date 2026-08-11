#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class EMirrorWriteMode : std::uint8_t
    {
        LOCAL_ONLY,
        FORWARD,
        DENY
    };
}
