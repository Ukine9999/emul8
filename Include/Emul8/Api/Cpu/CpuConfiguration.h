#pragma once

#include <Emul8/Api/Core/ComponentProfile.h>
#include <Emul8/Api/Execution/ExecutionLimits.h>
#include <Emul8/Api/Execution/InvocationMemoryLayout.h>

namespace Emul8::Api
{
    struct CpuConfiguration final
    {
        ComponentProfile componentProfile;
        InvocationMemoryLayout memoryLayout = { };
        ExecutionLimits executionLimits = { };
    };
}
