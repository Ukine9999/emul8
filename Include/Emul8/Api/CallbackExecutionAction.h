#pragma once

#include <functional>

#include <Emul8/Api/IExecutionAction.h>

namespace Emul8::Api
{
    class EMUL8_API CallbackExecutionAction final : public IExecutionAction
    {
    public:
        using Callback = std::function<Result<void>(IExecutionControl&, const ExecutionSnapshot&)>;

        explicit CallbackExecutionAction(Callback callback);

        [[nodiscard]] Result<void> Apply(
            IExecutionControl& control,
            const ExecutionSnapshot& snapshot) const override;

    private:
        Callback m_callback = { };
    };
}
