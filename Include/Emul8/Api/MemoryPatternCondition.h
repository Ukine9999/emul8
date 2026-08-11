#pragma once

#include <vector>

#include <Emul8/Api/IExecutionCondition.h>

namespace Emul8::Api
{
    class EMUL8_API MemoryPatternCondition final : public IExecutionCondition
    {
    public:
        MemoryPatternCondition(GuestAddress address, std::vector<Byte> expectedBytes);

        [[nodiscard]] Result<bool> Matches(
            const ExecutionSnapshot& snapshot,
            const IExecutionMemoryView& memoryView) const override;

    private:
        GuestAddress m_address = 0;
        std::vector<Byte> m_expectedBytes = { };
    };
}
