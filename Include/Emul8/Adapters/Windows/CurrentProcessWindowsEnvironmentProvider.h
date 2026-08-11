#pragma once

#include <cstdint>

#include <Emul8/Spi/IWindowsEnvironmentProvider.h>

namespace Emul8::Adapters::Windows
{
    class CurrentProcessWindowsEnvironmentProvider final : public Spi::IWindowsEnvironmentProvider
    {
    public:
        [[nodiscard]] Api::Result<std::optional<std::uint64_t>> GetProcessEnvironmentBlockAddress() const override;
        [[nodiscard]] Api::Result<std::optional<std::uint64_t>> GetThreadEnvironmentBlockAddress() const override;
    };
}
