#pragma once

#include <cstdint>

#include <Emul8/Api/Execution/IExecutionCondition.h>
#include <Emul8/Api/Cpu/X64Register.h>

namespace Emul8::Api
{
    class RegisterEqualsCondition final : public IExecutionCondition
    {
    public:
        RegisterEqualsCondition(EX64Register registerId, std::uint64_t value, std::uint64_t mask = ~std::uint64_t(0));

        [[nodiscard]] Result<bool> Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const override;

    private:
        EX64Register m_registerId = { EX64Register::RAX };
        std::uint64_t m_value = 0;
        std::uint64_t m_mask = 0;
    };
}
