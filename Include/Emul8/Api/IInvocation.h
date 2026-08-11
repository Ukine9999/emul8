#pragma once

#include <cstdint>
#include <memory>
#include <span>

#include <Emul8/Api/Export.h>
#include <Emul8/Api/InvocationResult.h>
#include <Emul8/Api/Result.h>
#include <Emul8/Api/Types.h>
#include <Emul8/Api/X64Register.h>

namespace Emul8::Api
{
    class EMUL8_API IInvocation
    {
    public:
        virtual ~IInvocation() = default;

        [[nodiscard]] virtual InvocationResult Run() = 0;
        [[nodiscard]] virtual InvocationResult Resume() = 0;
        [[nodiscard]] virtual InvocationResult GetResult() const = 0;
        [[nodiscard]] virtual X64CpuState GetCpuState() const = 0;
        [[nodiscard]] virtual Result<void> SetCpuState(const X64CpuState& cpuState) = 0;
        [[nodiscard]] virtual Result<void> SetRegister(X64Register registerId, std::uint64_t value) = 0;
        [[nodiscard]] virtual Result<void> ReadMemory(GuestAddress address, std::span<Byte> destination) const = 0;
        [[nodiscard]] virtual Result<void> WriteMemory(GuestAddress address, std::span<const Byte> source, MirrorWriteMode writeMode) = 0;
        [[nodiscard]] virtual Result<void> PatchMemory(
            GuestAddress address,
            std::span<const Byte> source,
            MirrorWriteMode writeMode = MirrorWriteMode::LocalOnly) = 0;
        [[nodiscard]] virtual Result<void> InvalidateCode(GuestAddress address, std::uint64_t size) = 0;
    };
}
