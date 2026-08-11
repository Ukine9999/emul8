#pragma once

#include <Emul8/Api/GuestAddress.h>
#include <Emul8/Spi/ExternalCallDisposition.h>

namespace Emul8::Spi
{
    struct ExternalCallResponse final
    {
        ExternalCallDisposition disposition = { ExternalCallDisposition::NotHandled };
        Api::GuestAddress redirectAddress = 0;
    };
}
