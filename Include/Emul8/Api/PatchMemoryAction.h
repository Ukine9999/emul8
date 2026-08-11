#pragma once

#include <vector>

#include <Emul8/Api/IExecutionAction.h>

namespace Emul8::Api
{
    class EMUL8_API PatchMemoryAction final : public IExecutionAction
    {
    public:
        PatchMemoryAction(
            GuestAddress address,
            std::vector<Byte> bytes,
            MirrorWriteMode writeMode = MirrorWriteMode::LocalOnly);

        [[nodiscard]] Result<void> Apply(
            IExecutionControl& control,
            const ExecutionSnapshot& snapshot) const override;

    private:
        GuestAddress m_address = 0;
        std::vector<Byte> m_bytes = { };
        MirrorWriteMode m_writeMode = { MirrorWriteMode::LocalOnly };
    };
}
