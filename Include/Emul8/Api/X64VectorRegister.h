#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class X64VectorRegister : std::uint8_t
    {
        Xmm0,
        Xmm1,
        Xmm2,
        Xmm3,
        Xmm4,
        Xmm5,
        Xmm6,
        Xmm7,
        Xmm8,
        Xmm9,
        Xmm10,
        Xmm11,
        Xmm12,
        Xmm13,
        Xmm14,
        Xmm15
    };
}
