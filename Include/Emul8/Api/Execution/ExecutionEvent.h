#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class EExecutionEvent : std::uint8_t
    {
        BEFORE_INSTRUCTION,
        BEFORE_CALL,
        BEFORE_RETURN,
        BEFORE_MEMORY_READ,
        BEFORE_MEMORY_WRITE,
        BEFORE_SYSTEM_CALL
    };
}
