#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class MemoryAccessType : std::uint8_t
    {
        Fetch,
        Read,
        Write
    };
}
