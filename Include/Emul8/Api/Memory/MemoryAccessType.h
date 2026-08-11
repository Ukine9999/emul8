#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class EMemoryAccessType : std::uint8_t
    {
        FETCH,
        READ,
        WRITE
    };
}
