#pragma once

#include <cstdint>

#include <optional>

#include <Emul8/Spi/IWindowsEnvironmentProvider.h>

namespace Emul8::Adapters::Windows
{
    class RemoteProcessWindowsEnvironmentProvider final : public Spi::IWindowsEnvironmentProvider
    {
    public:
        RemoteProcessWindowsEnvironmentProvider(std::optional<std::uint64_t> processEnvironmentBlockAddress, std::optional<std::uint64_t> threadEnvironmentBlockAddress);

        [[nodiscard]] Api::Result<std::optional<std::uint64_t>> GetProcessEnvironmentBlockAddress() const override;
        [[nodiscard]] Api::Result<std::optional<std::uint64_t>> GetThreadEnvironmentBlockAddress() const override;

    private:
        std::optional<std::uint64_t> m_processEnvironmentBlockAddress;
        std::optional<std::uint64_t> m_threadEnvironmentBlockAddress;
    };
}
