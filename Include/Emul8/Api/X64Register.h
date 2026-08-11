#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class X64Register : std::uint8_t
    {
        Rax,
        Rbx,
        Rcx,
        Rdx,
        Rsi,
        Rdi,
        Rbp,
        Rsp,
        R8,
        R9,
        R10,
        R11,
        R12,
        R13,
        R14,
        R15,
        Rip,
        Rflags,
        FsBase,
        GsBase
    };
}
