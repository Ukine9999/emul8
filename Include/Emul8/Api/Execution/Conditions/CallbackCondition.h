#pragma once

#include <functional>

#include <Emul8/Api/Execution/IExecutionCondition.h>

namespace Emul8::Api
{
    class CallbackCondition final : public IExecutionCondition
    {
    public:
        explicit CallbackCondition(std::function<Result<bool>(const ExecutionSnapshot&, const IExecutionMemoryView&)> callback);

        [[nodiscard]] Result<bool> Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const override;

    private:
        std::function<Result<bool>(const ExecutionSnapshot&, const IExecutionMemoryView&)> m_callback = { };
    };
}
