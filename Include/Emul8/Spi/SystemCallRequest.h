#pragma once

#include <cstdint>

namespace Emul8::Spi
{
    struct SystemCallRequest final
    {
        std::uint64_t serviceNumber = 0;
        std::uint64_t instructionPointer = 0;
    };
}
