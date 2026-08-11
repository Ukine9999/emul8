#pragma once

#include <Emul8/Api/Core/AddressRange.h>
#include <Emul8/Api/Memory/MemoryPermission.h>

namespace Emul8::Api
{
    struct MemoryRegion final
    {
        AddressRange range = { };
        EMemoryPermission permissions = { EMemoryPermission::NONE };
    };
}
