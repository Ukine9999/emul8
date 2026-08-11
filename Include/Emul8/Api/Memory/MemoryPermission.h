#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class EMemoryPermission : std::uint8_t
    {
        NONE = 0,
        READ = 1,
        WRITE = 2,
        EXECUTE = 4
    };

    constexpr EMemoryPermission operator|(EMemoryPermission left, EMemoryPermission right)
    {
        return static_cast<EMemoryPermission>(static_cast<std::uint8_t>(left) | static_cast<std::uint8_t>(right));
    }

    constexpr EMemoryPermission operator&(EMemoryPermission left, EMemoryPermission right)
    {
        return static_cast<EMemoryPermission>(static_cast<std::uint8_t>(left) & static_cast<std::uint8_t>(right));
    }

    constexpr bool HasPermission(EMemoryPermission value, EMemoryPermission required)
    {
        return (value & required) == required;
    }
}
