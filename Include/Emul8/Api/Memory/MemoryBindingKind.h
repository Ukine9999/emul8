#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class EMemoryBindingKind : std::uint8_t
    {
        REPLACEMENT,
        SPARSE_OVERLAY,
        COPY_ON_WRITE,
        ALIAS
    };
}
