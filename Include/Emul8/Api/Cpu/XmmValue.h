#pragma once

#include <cstddef>

#include <array>

namespace Emul8::Api
{
    struct XmmValue final
    {
        std::array<std::byte, 16> bytes = { };
    };
}
