#pragma once

#include <cstdint>

namespace Emul8::Spi
{
    enum class EExternalCallDisposition : std::uint8_t
    {
        NOT_HANDLED,
        RETURN_TO_CALLER,
        REDIRECT
    };
}
