#pragma once

#include <Emul8/Api/ComponentProfile.h>
#include <Emul8/Api/ExecutionLimits.h>
#include <Emul8/Api/InvocationMemoryLayout.h>

namespace Emul8::Api
{
    struct CpuConfiguration final
    {
        ComponentProfile componentProfile;
        InvocationMemoryLayout memoryLayout = { };
        ExecutionLimits executionLimits = { };
    };
}
