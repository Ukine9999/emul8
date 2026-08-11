#pragma once

#include <cstdint>

#include <Emul8/Api/Byte.h>

namespace Emul8::Api
{
    struct SparseMemoryByte final
    {
        std::uint64_t offset = 0;
        Byte value = { };
    };
}
