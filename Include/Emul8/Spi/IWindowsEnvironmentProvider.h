#pragma once

#include <cstdint>

#include <optional>

#include <Emul8/Api/Core/Result.h>

namespace Emul8::Spi
{
    class IWindowsEnvironmentProvider
    {
    public:
        virtual ~IWindowsEnvironmentProvider() = default;

        [[nodiscard]] virtual Api::Result<std::optional<std::uint64_t>> GetProcessEnvironmentBlockAddress() const = 0;
        [[nodiscard]] virtual Api::Result<std::optional<std::uint64_t>> GetThreadEnvironmentBlockAddress() const = 0;
    };
}
