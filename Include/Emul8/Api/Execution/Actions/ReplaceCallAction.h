#pragma once

#include <memory>

#include <Emul8/Api/Execution/IExecutionAction.h>

namespace Emul8::Api
{
    class ReplaceCallAction final : public IExecutionAction
    {
    public:
        explicit ReplaceCallAction(std::shared_ptr<const IExecutionAction> replacement);

        [[nodiscard]] Result<void> Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const override;

    private:
        std::shared_ptr<const IExecutionAction> m_replacement = { };
    };
}
