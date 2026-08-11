#pragma once

#include <cstdint>
#include <span>

#include <Emul8/Api/IExecutionMemoryView.h>
#include <Emul8/Api/InvocationControlRequest.h>
#include <Emul8/Api/X64CpuState.h>
#include <Emul8/Api/X64Register.h>

namespace Emul8::Api
{
    class EMUL8_API IExecutionControl : public IExecutionMemoryView
    {
    public:
        ~IExecutionControl() override = default;

        [[nodiscard]] virtual X64CpuState GetCpuState() const = 0;
        [[nodiscard]] virtual Result<void> SetCpuState(const X64CpuState& cpuState) = 0;
        [[nodiscard]] virtual Result<void> SetRegister(X64Register registerId, std::uint64_t value) = 0;
        [[nodiscard]] virtual Result<void> WriteMemory(GuestAddress address, std::span<const Byte> source, MirrorWriteMode writeMode) = 0;
        [[nodiscard]] virtual Result<void> PatchMemory(GuestAddress address, std::span<const Byte> source, MirrorWriteMode writeMode) = 0;
        [[nodiscard]] virtual InvocationControlRequest GetPendingControlRequest() const = 0;
        [[nodiscard]] virtual Result<void> RequestPause() = 0;
        [[nodiscard]] virtual Result<void> RequestStop() = 0;
        [[nodiscard]] virtual Result<void> SkipCurrentInstruction() = 0;
        [[nodiscard]] virtual Result<void> RedirectCurrentInstruction(GuestAddress address) = 0;
        [[nodiscard]] virtual Result<void> RedirectCurrentCall(GuestAddress address) = 0;
    };
}
