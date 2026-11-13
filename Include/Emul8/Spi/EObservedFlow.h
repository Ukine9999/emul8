#pragma once

#include <cstdint>

namespace Emul8::Spi
{
    enum class EObservedFlow : std::uint8_t
    {
        LINEAR,
        CONDITIONAL_BRANCH,
        UNCONDITIONAL_BRANCH,
        DIRECT_CALL,
        INDIRECT_CALL,
        REDIRECTED_CALL
    };
}

