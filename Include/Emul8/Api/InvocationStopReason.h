#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class InvocationStopReason : std::uint8_t
    {
        None,
        Returned,
        Paused,
        Stopped,
        InstructionBudgetExceeded,
        TimeBudgetExceeded,
        Faulted
    };
}
