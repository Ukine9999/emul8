#pragma once

#include <cstdint>

#include <Emul8/Api/GuestAddress.h>

namespace Emul8::Spi
{
    struct SystemCallRequest final
    {
        std::uint64_t serviceNumber = 0;
        Api::GuestAddress instructionPointer = 0;
    };
}
