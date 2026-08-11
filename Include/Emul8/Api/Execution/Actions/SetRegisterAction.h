#pragma once

#include <cstdint>

#include <Emul8/Api/Execution/IExecutionAction.h>
#include <Emul8/Api/Cpu/X64Register.h>

namespace Emul8::Api
{
    class SetRegisterAction final : public IExecutionAction
    {
    public:
        SetRegisterAction(EX64Register registerId, std::uint64_t value);

        [[nodiscard]] Result<void> Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const override;

    private:
        EX64Register m_registerId = { EX64Register::RAX };
        std::uint64_t m_value = 0;
    };
}
