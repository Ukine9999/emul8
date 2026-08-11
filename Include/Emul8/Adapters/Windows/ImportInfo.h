#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace Emul8::Adapters::Windows
{
    struct ImportInfo final
    {
        std::string moduleName;
        std::optional<std::string> symbolName = { };
        std::optional<std::uint16_t> ordinal = { };
        std::uint64_t thunkAddress = 0;
        std::uint64_t importAddress = 0;
        std::uint64_t resolvedAddress = 0;
    };
}
