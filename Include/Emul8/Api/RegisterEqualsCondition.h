#pragma once

#include <cstdint>

#include <Emul8/Api/IExecutionCondition.h>
#include <Emul8/Api/X64Register.h>

namespace Emul8::Api
{
    class EMUL8_API RegisterEqualsCondition final : public IExecutionCondition
    {
    public:
        RegisterEqualsCondition(X64Register registerId, std::uint64_t value, std::uint64_t mask = ~std::uint64_t(0));

        [[nodiscard]] Result<bool> Matches(
            const ExecutionSnapshot& snapshot,
            const IExecutionMemoryView& memoryView) const override;

    private:
        X64Register m_registerId = { X64Register::Rax };
        std::uint64_t m_value = 0;
        std::uint64_t m_mask = 0;
    };
}
