#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class EInvocationControlRequest : std::uint8_t
    {
        NONE,
        PAUSE,
        STOP,
        SKIP_INSTRUCTION,
        REDIRECT_INSTRUCTION,
        REDIRECT_CALL
    };
}
