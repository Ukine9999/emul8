#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class InvocationState : std::uint8_t
    {
        Ready,
        Running,
        Paused,
        Returned,
        Stopped,
        Faulted
    };
}
