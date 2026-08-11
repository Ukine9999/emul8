#pragma once

#include <cstddef>

#include <cstdint>

namespace Emul8::Api
{
    struct SparseMemoryByte final
    {
        std::uint64_t offset = 0;
        std::byte value = { };
    };
}
