#pragma once

#include <cstdint>

namespace Emul8::Api
{
    struct ExecutionLimits final
    {
        std::uint64_t maximumInstructions = 0;
        std::uint64_t timeoutMicroseconds = 0;
    };
}
