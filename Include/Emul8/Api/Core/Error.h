#pragma once

#include <cstdint>

#include <optional>
#include <string>
#include <utility>

#include <Emul8/Api/Core/ErrorCode.h>

namespace Emul8::Api
{
    struct Error final
    {
        EErrorCode code = { EErrorCode::INVALID_STATE };
        std::string message;
        std::optional<std::uint64_t> address = { };
    };

    [[nodiscard]] inline Error MakeError(EErrorCode code, std::string message, std::optional<std::uint64_t> address = std::nullopt)
    {
        return Error(code, std::move(message), address);
    }
}
