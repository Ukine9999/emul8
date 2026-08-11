#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class EInvocationState : std::uint8_t
    {
        READY,
        RUNNING,
        PAUSED,
        RETURNED,
        STOPPED,
        FAULTED
    };
}
