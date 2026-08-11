#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <Emul8/Api/GuestAddress.h>

namespace Emul8::Adapters::Windows
{
    struct ImportInfo final
    {
        std::string moduleName;
        std::optional<std::string> symbolName = { };
        std::optional<std::uint16_t> ordinal = { };
        Api::GuestAddress thunkAddress = 0;
        Api::GuestAddress importAddress = 0;
        Api::GuestAddress resolvedAddress = 0;
    };
}
