#pragma once

#include <cstdint>
#include <string>

namespace Emul8::Adapters::Windows
{
    struct ModuleInfo final
    {
        std::uint64_t baseAddress = 0;
        std::uint32_t imageSize = 0;
        std::wstring baseName;
        std::wstring fullPath;
    };
}
