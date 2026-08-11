#pragma once

#include <cstdint>

#include <Emul8/Spi/ExternalCallDisposition.h>

namespace Emul8::Spi
{
    struct ExternalCallResponse final
    {
        EExternalCallDisposition disposition = { EExternalCallDisposition::NOT_HANDLED };
        std::uint64_t redirectAddress = 0;
    };
}
