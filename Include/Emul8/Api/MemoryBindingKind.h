#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class MemoryBindingKind : std::uint8_t
    {
        Replacement,
        SparseOverlay,
        CopyOnWrite,
        Alias
    };
}
