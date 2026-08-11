#pragma once

#include <functional>

#include <Emul8/Api/Execution/IExecutionAction.h>

namespace Emul8::Api
{
    class CallbackExecutionAction final : public IExecutionAction
    {
    public:
        explicit CallbackExecutionAction(std::function<Result<void>(IExecutionControl&, const ExecutionSnapshot&)> callback);

        [[nodiscard]] Result<void> Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const override;

    private:
        std::function<Result<void>(IExecutionControl&, const ExecutionSnapshot&)> m_callback = { };
    };
}
