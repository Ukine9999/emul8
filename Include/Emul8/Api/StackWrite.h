#pragma once

#include <cstdint>
#include <vector>

#include <Emul8/Api/Byte.h>

namespace Emul8::Api
{
    struct StackWrite final
    {
        std::uint64_t offset = 0;
        std::vector<Byte> bytes = { };
    };
}
