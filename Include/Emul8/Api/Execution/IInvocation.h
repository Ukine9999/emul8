#pragma once

#include <cstddef>

#include <cstdint>
#include <memory>
#include <span>

#include <Emul8/Api/Execution/InvocationResult.h>
#include <Emul8/Api/Core/Result.h>
#include <Emul8/Api/Types.h>
#include <Emul8/Api/Cpu/X64Register.h>

namespace Emul8::Api
{
    class IInvocation
    {
    public:
        virtual ~IInvocation() = default;

        [[nodiscard]] virtual InvocationResult Run() = 0;
        [[nodiscard]] virtual InvocationResult Resume() = 0;
        [[nodiscard]] virtual InvocationResult GetResult() const = 0;
        [[nodiscard]] virtual X64CpuState GetCpuState() const = 0;
        [[nodiscard]] virtual Result<void> SetCpuState(const X64CpuState& cpuState) = 0;
        [[nodiscard]] virtual Result<void> SetRegister(EX64Register registerId, std::uint64_t value) = 0;
        [[nodiscard]] virtual Result<void> ReadMemory(std::uint64_t address, std::span<std::byte> destination) const = 0;
        [[nodiscard]] virtual Result<void> WriteMemory(std::uint64_t address, std::span<const std::byte> source, EMirrorWriteMode writeMode) = 0;
        [[nodiscard]] virtual Result<void> PatchMemory(std::uint64_t address, std::span<const std::byte> source, EMirrorWriteMode writeMode = EMirrorWriteMode::LOCAL_ONLY) = 0;
        [[nodiscard]] virtual Result<void> InvalidateCode(std::uint64_t address, std::uint64_t size) = 0;
        [[nodiscard]] virtual Result<void> Restart() = 0;
        [[nodiscard]] virtual Result<void> FlushData() = 0;
    };
}
