#pragma once

#include <optional>

#include <Emul8/Api/Export.h>
#include <Emul8/Api/Result.h>

namespace Emul8::Spi
{
    class EMUL8_API IWindowsEnvironmentProvider
    {
    public:
        virtual ~IWindowsEnvironmentProvider() = default;

        [[nodiscard]] virtual Api::Result<std::optional<Api::GuestAddress>> GetProcessEnvironmentBlockAddress() const = 0;
        [[nodiscard]] virtual Api::Result<std::optional<Api::GuestAddress>> GetThreadEnvironmentBlockAddress() const = 0;
    };
}
