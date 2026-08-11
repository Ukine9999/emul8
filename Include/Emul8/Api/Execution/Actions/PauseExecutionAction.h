#pragma once

#include <Emul8/Api/Execution/IExecutionAction.h>

namespace Emul8::Api
{
    class PauseExecutionAction final : public IExecutionAction
    {
    public:
        [[nodiscard]] Result<void> Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const override;
    };
}
