#pragma once

#include <cstdint>

#include <Emul8/Api/IExecutionAction.h>
#include <Emul8/Api/X64Register.h>

namespace Emul8::Api
{
    class EMUL8_API SetRegisterAction final : public IExecutionAction
    {
    public:
        SetRegisterAction(X64Register registerId, std::uint64_t value);

        [[nodiscard]] Result<void> Apply(
            IExecutionControl& control,
            const ExecutionSnapshot& snapshot) const override;

    private:
        X64Register m_registerId = { X64Register::Rax };
        std::uint64_t m_value = 0;
    };
}
