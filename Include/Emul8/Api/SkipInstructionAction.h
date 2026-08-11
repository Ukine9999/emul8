#pragma once

#include <Emul8/Api/IExecutionAction.h>

namespace Emul8::Api
{
    class EMUL8_API SkipInstructionAction final : public IExecutionAction
    {
    public:
        [[nodiscard]] Result<void> Apply(
            IExecutionControl& control,
            const ExecutionSnapshot& snapshot) const override;
    };
}
