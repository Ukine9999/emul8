#pragma once

#include <cstddef>

#include <cstdint>
#include <vector>

namespace Emul8::Api
{
    struct StackWrite final
    {
        std::uint64_t offset = 0;
        std::vector<std::byte> bytes = { };
    };
}
