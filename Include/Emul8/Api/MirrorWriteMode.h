#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class MirrorWriteMode : std::uint8_t
    {
        LocalOnly,
        Forward,
        Deny
    };
}
