#pragma once

#include <memory>
#include <vector>

#include <Emul8/Api/IExecutionCondition.h>

namespace Emul8::Api
{
    class EMUL8_API AllOfCondition final : public IExecutionCondition
    {
    public:
        explicit AllOfCondition(std::vector<std::shared_ptr<const IExecutionCondition>> conditions);

        [[nodiscard]] Result<bool> Matches(
            const ExecutionSnapshot& snapshot,
            const IExecutionMemoryView& memoryView) const override;

    private:
        std::vector<std::shared_ptr<const IExecutionCondition>> m_conditions = { };
    };
}
