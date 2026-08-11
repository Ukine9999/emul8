#pragma once

#include <cstdint>

namespace Emul8::Spi
{
    enum class ExternalCallDisposition : std::uint8_t
    {
        NotHandled,
        ReturnToCaller,
        Redirect
    };
}
