#pragma once

#include <cstdint>
#include <vector>

#include <Emul8/Api/Export.h>
#include <Emul8/Api/RawCallFrame.h>
#include <Emul8/Api/Result.h>

namespace Emul8::Api
{
    class EMUL8_API Win64CallFrameBuilder final
    {
    public:
        [[nodiscard]] Result<void> AddInteger(std::uint64_t value);
        [[nodiscard]] Result<void> AddFloating(float value);
        [[nodiscard]] Result<void> AddFloating(double value);
        [[nodiscard]] Result<void> AddStackBytes(std::vector<Byte> bytes);
        [[nodiscard]] RawCallFrame Build() &&;

    private:
        std::uint32_t m_argumentIndex = 0;
        RawCallFrame m_callFrame = { };
    };
}
