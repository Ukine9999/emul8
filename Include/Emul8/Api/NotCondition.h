#pragma once

#include <memory>

#include <Emul8/Api/IExecutionCondition.h>

namespace Emul8::Api
{
    class EMUL8_API NotCondition final : public IExecutionCondition
    {
    public:
        explicit NotCondition(std::shared_ptr<const IExecutionCondition> condition);

        [[nodiscard]] Result<bool> Matches(
            const ExecutionSnapshot& snapshot,
            const IExecutionMemoryView& memoryView) const override;

    private:
        std::shared_ptr<const IExecutionCondition> m_condition = { };
    };
}
