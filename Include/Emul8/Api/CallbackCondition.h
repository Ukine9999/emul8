#pragma once

#include <functional>

#include <Emul8/Api/IExecutionCondition.h>

namespace Emul8::Api
{
    class EMUL8_API CallbackCondition final : public IExecutionCondition
    {
    public:
        using Callback = std::function<Result<bool>(const ExecutionSnapshot&, const IExecutionMemoryView&)>;

        explicit CallbackCondition(Callback callback);

        [[nodiscard]] Result<bool> Matches(
            const ExecutionSnapshot& snapshot,
            const IExecutionMemoryView& memoryView) const override;

    private:
        Callback m_callback = { };
    };
}
