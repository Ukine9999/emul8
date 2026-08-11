#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class MemoryPermission : std::uint8_t
    {
        None = 0,
        Read = 1,
        Write = 2,
        Execute = 4
    };

    constexpr MemoryPermission operator|(MemoryPermission left, MemoryPermission right)
    {
        return static_cast<MemoryPermission>(static_cast<std::uint8_t>(left) | static_cast<std::uint8_t>(right));
    }

    constexpr MemoryPermission operator&(MemoryPermission left, MemoryPermission right)
    {
        return static_cast<MemoryPermission>(static_cast<std::uint8_t>(left) & static_cast<std::uint8_t>(right));
    }

    constexpr bool HasPermission(MemoryPermission value, MemoryPermission required)
    {
        return (value & required) == required;
    }
}
