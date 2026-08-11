#pragma once

#include <Emul8/Api/ExecutionSnapshot.h>
#include <Emul8/Api/IExecutionControl.h>

namespace Emul8::Api
{
    class EMUL8_API IExecutionAction
    {
    public:
        virtual ~IExecutionAction() = default;

        [[nodiscard]] virtual Result<void> Apply(
            IExecutionControl& control,
            const ExecutionSnapshot& snapshot) const = 0;
    };
}
