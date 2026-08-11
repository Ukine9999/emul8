#pragma once

#include <optional>
#include <string>
#include <utility>

#include <Emul8/Api/ErrorCode.h>
#include <Emul8/Api/GuestAddress.h>

namespace Emul8::Api
{
    struct Error final
    {
        ErrorCode code = { ErrorCode::InvalidState };
        std::string message;
        std::optional<GuestAddress> address = { };
    };

    [[nodiscard]] inline Error MakeError(
        ErrorCode code,
        std::string message,
        std::optional<GuestAddress> address = std::nullopt)
    {
        return Error(code, std::move(message), address);
    }
}
