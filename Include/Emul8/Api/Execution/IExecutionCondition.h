#pragma once

#include <Emul8/Api/Execution/ExecutionSnapshot.h>
#include <Emul8/Api/Execution/IExecutionMemoryView.h>

namespace Emul8::Api
{
    class IExecutionCondition
    {
    public:
        virtual ~IExecutionCondition() = default;

        [[nodiscard]] virtual Result<bool> Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const = 0;
    };
}
