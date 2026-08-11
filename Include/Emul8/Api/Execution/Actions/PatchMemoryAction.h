#pragma once

#include <cstdint>

#include <cstddef>

#include <vector>

#include <Emul8/Api/Execution/IExecutionAction.h>

namespace Emul8::Api
{
    class PatchMemoryAction final : public IExecutionAction
    {
    public:
        PatchMemoryAction(std::uint64_t address, std::vector<std::byte> bytes, EMirrorWriteMode writeMode = EMirrorWriteMode::LOCAL_ONLY);

        [[nodiscard]] Result<void> Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const override;

    private:
        std::uint64_t m_address = 0;
        std::vector<std::byte> m_bytes = { };
        EMirrorWriteMode m_writeMode = { EMirrorWriteMode::LOCAL_ONLY };
    };
}
