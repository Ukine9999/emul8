#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class ExecutionEvent : std::uint8_t
    {
        BeforeInstruction,
        BeforeCall,
        BeforeReturn,
        BeforeMemoryRead,
        BeforeMemoryWrite,
        BeforeSystemCall
    };
}
