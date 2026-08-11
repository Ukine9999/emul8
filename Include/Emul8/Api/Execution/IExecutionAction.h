#pragma once

#include <Emul8/Api/Execution/ExecutionSnapshot.h>
#include <Emul8/Api/Execution/IExecutionControl.h>

namespace Emul8::Api
{
    class IExecutionAction
    {
    public:
        virtual ~IExecutionAction() = default;

        [[nodiscard]] virtual Result<void> Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const = 0;
    };
}
