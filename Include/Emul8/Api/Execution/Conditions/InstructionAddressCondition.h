#pragma once

#include <cstdint>

#include <Emul8/Api/Execution/IExecutionCondition.h>

namespace Emul8::Api
{
    class InstructionAddressCondition final : public IExecutionCondition
    {
    public:
        explicit InstructionAddressCondition(std::uint64_t address);

        [[nodiscard]] Result<bool> Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const override;

    private:
        std::uint64_t m_address = 0;
    };
}
