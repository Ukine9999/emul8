#pragma once

#include <cstddef>

#include <cstdint>
#include <span>

#include <Emul8/Api/Execution/IExecutionMemoryView.h>
#include <Emul8/Api/Execution/InvocationControlRequest.h>
#include <Emul8/Api/Cpu/X64CpuState.h>
#include <Emul8/Api/Cpu/X64Register.h>

namespace Emul8::Api
{
    class IExecutionControl : public IExecutionMemoryView
    {
    public:
        ~IExecutionControl() override = default;

        [[nodiscard]] virtual X64CpuState GetCpuState() const = 0;
        [[nodiscard]] virtual Result<void> SetCpuState(const X64CpuState& cpuState) = 0;
        [[nodiscard]] virtual Result<void> SetRegister(EX64Register registerId, std::uint64_t value) = 0;
        [[nodiscard]] virtual Result<void> WriteMemory(std::uint64_t address, std::span<const std::byte> source, EMirrorWriteMode writeMode) = 0;
        [[nodiscard]] virtual Result<void> PatchMemory(std::uint64_t address, std::span<const std::byte> source, EMirrorWriteMode writeMode) = 0;
        [[nodiscard]] virtual EInvocationControlRequest GetPendingControlRequest() const = 0;
        [[nodiscard]] virtual Result<void> RequestPause() = 0;
        [[nodiscard]] virtual Result<void> RequestStop() = 0;
        [[nodiscard]] virtual Result<void> SkipCurrentInstruction() = 0;
        [[nodiscard]] virtual Result<void> RedirectCurrentInstruction(std::uint64_t address) = 0;
        [[nodiscard]] virtual Result<void> RedirectCurrentCall(std::uint64_t address) = 0;
    };
}
