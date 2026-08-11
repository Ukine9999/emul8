#pragma once

#include <optional>

#include <Emul8/Api/Export.h>
#include <Emul8/Spi/IWindowsEnvironmentProvider.h>

namespace Emul8::Adapters::Windows
{
    class EMUL8_API RemoteProcessWindowsEnvironmentProvider final : public Spi::IWindowsEnvironmentProvider
    {
    public:
        RemoteProcessWindowsEnvironmentProvider(
            std::optional<Api::GuestAddress> processEnvironmentBlockAddress,
            std::optional<Api::GuestAddress> threadEnvironmentBlockAddress);

        [[nodiscard]] Api::Result<std::optional<Api::GuestAddress>> GetProcessEnvironmentBlockAddress() const override;
        [[nodiscard]] Api::Result<std::optional<Api::GuestAddress>> GetThreadEnvironmentBlockAddress() const override;

    private:
        std::optional<Api::GuestAddress> m_processEnvironmentBlockAddress;
        std::optional<Api::GuestAddress> m_threadEnvironmentBlockAddress;
    };
}
