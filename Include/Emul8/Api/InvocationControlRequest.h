#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class InvocationControlRequest : std::uint8_t
    {
        None,
        Pause,
        Stop,
        SkipInstruction,
        RedirectInstruction,
        RedirectCall
    };
}
