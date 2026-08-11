#pragma once

#include <cstdint>

#include <Emul8/Api/Execution/IExecutionAction.h>

namespace Emul8::Api
{
    class RedirectInstructionAction final : public IExecutionAction
    {
    public:
        explicit RedirectInstructionAction(std::uint64_t address);

        [[nodiscard]] Result<void> Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const override;

    private:
        std::uint64_t m_address = 0;
    };
}
