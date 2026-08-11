#pragma once

#include <array>

#include <Emul8/Api/Byte.h>

namespace Emul8::Api
{
    struct XmmValue final
    {
        std::array<Byte, 16> bytes = { };
    };
}
