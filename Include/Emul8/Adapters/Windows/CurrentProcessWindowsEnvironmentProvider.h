#pragma once

#include <Emul8/Api/Export.h>
#include <Emul8/Spi/IWindowsEnvironmentProvider.h>

namespace Emul8::Adapters::Windows
{
    class EMUL8_API CurrentProcessWindowsEnvironmentProvider final : public Spi::IWindowsEnvironmentProvider
    {
    public:
        [[nodiscard]] Api::Result<std::optional<Api::GuestAddress>> GetProcessEnvironmentBlockAddress() const override;
        [[nodiscard]] Api::Result<std::optional<Api::GuestAddress>> GetThreadEnvironmentBlockAddress() const override;
    };
}
