#pragma once

#include <Emul8/Api/IExecutionAction.h>

namespace Emul8::Api
{
    class EMUL8_API RedirectCallAction final : public IExecutionAction
    {
    public:
        explicit RedirectCallAction(GuestAddress address);

        [[nodiscard]] Result<void> Apply(
            IExecutionControl& control,
            const ExecutionSnapshot& snapshot) const override;

    private:
        GuestAddress m_address = 0;
    };
}
