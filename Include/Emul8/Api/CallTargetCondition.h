#pragma once

#include <Emul8/Api/IExecutionCondition.h>

namespace Emul8::Api
{
    class EMUL8_API CallTargetCondition final : public IExecutionCondition
    {
    public:
        explicit CallTargetCondition(GuestAddress address);

        [[nodiscard]] Result<bool> Matches(
            const ExecutionSnapshot& snapshot,
            const IExecutionMemoryView& memoryView) const override;

    private:
        GuestAddress m_address = 0;
    };
}
