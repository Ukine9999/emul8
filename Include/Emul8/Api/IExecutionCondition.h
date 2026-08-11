#pragma once

#include <Emul8/Api/ExecutionSnapshot.h>
#include <Emul8/Api/IExecutionMemoryView.h>

namespace Emul8::Api
{
    class EMUL8_API IExecutionCondition
    {
    public:
        virtual ~IExecutionCondition() = default;

        [[nodiscard]] virtual Result<bool> Matches(
            const ExecutionSnapshot& snapshot,
            const IExecutionMemoryView& memoryView) const = 0;
    };
}
