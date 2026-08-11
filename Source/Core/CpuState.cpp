#include <Emul8/Api/CpuState.h>

namespace Emul8::Api
{
    std::uint64_t X64CpuState::GetRegister(X64Register registerId) const
    {
        switch (registerId)
        {
        case X64Register::Rax:
            return rax;
        case X64Register::Rbx:
            return rbx;
        case X64Register::Rcx:
            return rcx;
        case X64Register::Rdx:
            return rdx;
        case X64Register::Rsi:
            return rsi;
        case X64Register::Rdi:
            return rdi;
        case X64Register::Rbp:
            return rbp;
        case X64Register::Rsp:
            return rsp;
        case X64Register::R8:
            return r8;
        case X64Register::R9:
            return r9;
        case X64Register::R10:
            return r10;
        case X64Register::R11:
            return r11;
        case X64Register::R12:
            return r12;
        case X64Register::R13:
            return r13;
        case X64Register::R14:
            return r14;
        case X64Register::R15:
            return r15;
        case X64Register::Rip:
            return rip;
        case X64Register::Rflags:
            return rflags;
        case X64Register::FsBase:
            return fsBase;
        case X64Register::GsBase:
            return gsBase;
        }

        return 0;
    }

    void X64CpuState::SetRegister(X64Register registerId, std::uint64_t value)
    {
        switch (registerId)
        {
        case X64Register::Rax:
            rax = value;
            return;
        case X64Register::Rbx:
            rbx = value;
            return;
        case X64Register::Rcx:
            rcx = value;
            return;
        case X64Register::Rdx:
            rdx = value;
            return;
        case X64Register::Rsi:
            rsi = value;
            return;
        case X64Register::Rdi:
            rdi = value;
            return;
        case X64Register::Rbp:
            rbp = value;
            return;
        case X64Register::Rsp:
            rsp = value;
            return;
        case X64Register::R8:
            r8 = value;
            return;
        case X64Register::R9:
            r9 = value;
            return;
        case X64Register::R10:
            r10 = value;
            return;
        case X64Register::R11:
            r11 = value;
            return;
        case X64Register::R12:
            r12 = value;
            return;
        case X64Register::R13:
            r13 = value;
            return;
        case X64Register::R14:
            r14 = value;
            return;
        case X64Register::R15:
            r15 = value;
            return;
        case X64Register::Rip:
            rip = value;
            return;
        case X64Register::Rflags:
            rflags = value;
            return;
        case X64Register::FsBase:
            fsBase = value;
            return;
        case X64Register::GsBase:
            gsBase = value;
            return;
        }
    }

    const XmmValue& X64CpuState::GetVectorRegister(X64VectorRegister registerId) const
    {
        return xmm[static_cast<std::size_t>(registerId)];
    }

    void X64CpuState::SetVectorRegister(X64VectorRegister registerId, const XmmValue& value)
    {
        xmm[static_cast<std::size_t>(registerId)] = value;
    }
}
