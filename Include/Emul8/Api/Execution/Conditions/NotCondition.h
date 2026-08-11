#pragma once

#include <memory>

#include <Emul8/Api/Execution/IExecutionCondition.h>

namespace Emul8::Api
{
    class NotCondition final : public IExecutionCondition
    {
    public:
        explicit NotCondition(std::shared_ptr<const IExecutionCondition> condition);

        [[nodiscard]] Result<bool> Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const override;

    private:
        std::shared_ptr<const IExecutionCondition> m_condition = { };
    };
}
