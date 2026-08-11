#pragma once

#include <cstddef>

#include <cstdint>
#include <vector>

#include <Emul8/Api/Call/RawCallFrame.h>
#include <Emul8/Api/Core/Result.h>

namespace Emul8::Api
{
    class Win64CallFrameBuilder final
    {
    public:
        [[nodiscard]] Result<void> AddInteger(std::uint64_t value);
        [[nodiscard]] Result<void> AddFloating(float value);
        [[nodiscard]] Result<void> AddFloating(double value);
        [[nodiscard]] Result<void> AddStackBytes(std::vector<std::byte> bytes);
        [[nodiscard]] RawCallFrame Build() &&;

    private:
        std::uint32_t m_argumentIndex = 0;
        RawCallFrame m_callFrame = { };
    };
}
