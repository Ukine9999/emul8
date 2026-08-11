#include <Emul8/Api/Cpu/CpuState.h>

namespace Emul8::Api
{
    std::uint64_t X64CpuState::GetRegister(EX64Register registerId) const
    {
        switch (registerId)
        {
        case EX64Register::RAX:
            return rax;
        case EX64Register::RBX:
            return rbx;
        case EX64Register::RCX:
            return rcx;
        case EX64Register::RDX:
            return rdx;
        case EX64Register::RSI:
            return rsi;
        case EX64Register::RDI:
            return rdi;
        case EX64Register::RBP:
            return rbp;
        case EX64Register::RSP:
            return rsp;
        case EX64Register::R8:
            return r8;
        case EX64Register::R9:
            return r9;
        case EX64Register::R10:
            return r10;
        case EX64Register::R11:
            return r11;
        case EX64Register::R12:
            return r12;
        case EX64Register::R13:
            return r13;
        case EX64Register::R14:
            return r14;
        case EX64Register::R15:
            return r15;
        case EX64Register::RIP:
            return rip;
        case EX64Register::RFLAGS:
            return rflags;
        case EX64Register::FS_BASE:
            return fsBase;
        case EX64Register::GS_BASE:
            return gsBase;
        }

        return 0;
    }

    void X64CpuState::SetRegister(EX64Register registerId, std::uint64_t value)
    {
        switch (registerId)
        {
        case EX64Register::RAX:
            rax = value;
            return;
        case EX64Register::RBX:
            rbx = value;
            return;
        case EX64Register::RCX:
            rcx = value;
            return;
        case EX64Register::RDX:
            rdx = value;
            return;
        case EX64Register::RSI:
            rsi = value;
            return;
        case EX64Register::RDI:
            rdi = value;
            return;
        case EX64Register::RBP:
            rbp = value;
            return;
        case EX64Register::RSP:
            rsp = value;
            return;
        case EX64Register::R8:
            r8 = value;
            return;
        case EX64Register::R9:
            r9 = value;
            return;
        case EX64Register::R10:
            r10 = value;
            return;
        case EX64Register::R11:
            r11 = value;
            return;
        case EX64Register::R12:
            r12 = value;
            return;
        case EX64Register::R13:
            r13 = value;
            return;
        case EX64Register::R14:
            r14 = value;
            return;
        case EX64Register::R15:
            r15 = value;
            return;
        case EX64Register::RIP:
            rip = value;
            return;
        case EX64Register::RFLAGS:
            rflags = value;
            return;
        case EX64Register::FS_BASE:
            fsBase = value;
            return;
        case EX64Register::GS_BASE:
            gsBase = value;
            return;
        }
    }

    const XmmValue& X64CpuState::GetVectorRegister(EX64VectorRegister registerId) const
    {
        return xmm[static_cast<std::size_t>(registerId)];
    }

    void X64CpuState::SetVectorRegister(EX64VectorRegister registerId, const XmmValue& value)
    {
        xmm[static_cast<std::size_t>(registerId)] = value;
    }
}
