#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class EX64Register : std::uint8_t
    {
        RAX,
        RBX,
        RCX,
        RDX,
        RSI,
        RDI,
        RBP,
        RSP,
        R8,
        R9,
        R10,
        R11,
        R12,
        R13,
        R14,
        R15,
        RIP,
        RFLAGS,
        FS_BASE,
        GS_BASE
    };
}
