#pragma once

#include <array>
#include <cstdint>

#include <Emul8/Api/Cpu/X64Register.h>
#include <Emul8/Api/Cpu/X64VectorRegister.h>
#include <Emul8/Api/Cpu/XmmValue.h>

namespace Emul8::Api
{
    struct X64CpuState final
    {
        std::uint64_t rax = 0;
        std::uint64_t rbx = 0;
        std::uint64_t rcx = 0;
        std::uint64_t rdx = 0;
        std::uint64_t rsi = 0;
        std::uint64_t rdi = 0;
        std::uint64_t rbp = 0;
        std::uint64_t rsp = 0;
        std::uint64_t r8 = 0;
        std::uint64_t r9 = 0;
        std::uint64_t r10 = 0;
        std::uint64_t r11 = 0;
        std::uint64_t r12 = 0;
        std::uint64_t r13 = 0;
        std::uint64_t r14 = 0;
        std::uint64_t r15 = 0;
        std::uint64_t rip = 0;
        std::uint64_t rflags = 0;
        std::uint64_t fsBase = 0;
        std::uint64_t gsBase = 0;
        std::array<XmmValue, 16> xmm = { };

        [[nodiscard]] std::uint64_t GetRegister(EX64Register registerId) const;
        void SetRegister(EX64Register registerId, std::uint64_t value);
        [[nodiscard]] const XmmValue& GetVectorRegister(EX64VectorRegister registerId) const;
        void SetVectorRegister(EX64VectorRegister registerId, const XmmValue& value);
    };
}
