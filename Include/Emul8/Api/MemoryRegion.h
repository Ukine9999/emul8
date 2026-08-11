#pragma once

#include <Emul8/Api/AddressRange.h>
#include <Emul8/Api/MemoryPermission.h>

namespace Emul8::Api
{
    struct MemoryRegion final
    {
        AddressRange range = { };
        MemoryPermission permissions = { MemoryPermission::None };
    };
}
