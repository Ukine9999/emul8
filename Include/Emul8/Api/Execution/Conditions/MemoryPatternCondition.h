#pragma once

#include <cstdint>

#include <cstddef>

#include <vector>

#include <Emul8/Api/Execution/IExecutionCondition.h>

namespace Emul8::Api
{
    class MemoryPatternCondition final : public IExecutionCondition
    {
    public:
        MemoryPatternCondition(std::uint64_t address, std::vector<std::byte> expectedBytes);

        [[nodiscard]] Result<bool> Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const override;

    private:
        std::uint64_t m_address = 0;
        std::vector<std::byte> m_expectedBytes = { };
    };
}
