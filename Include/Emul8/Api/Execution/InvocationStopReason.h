#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class EInvocationStopReason : std::uint8_t
    {
        NONE,
        RETURNED,
        PAUSED,
        STOPPED,
        INSTRUCTION_BUDGET_EXCEEDED,
        TIME_BUDGET_EXCEEDED,
        FAULTED
    };
}
