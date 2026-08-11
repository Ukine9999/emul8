#pragma once

#include <cstdint>
#include <string>

#include <Emul8/Api/GuestAddress.h>

namespace Emul8::Adapters::Windows
{
    struct ModuleInfo final
    {
        Api::GuestAddress baseAddress = 0;
        std::uint32_t imageSize = 0;
        std::wstring baseName;
        std::wstring fullPath;
    };
}
