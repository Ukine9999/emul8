#pragma once

#include <optional>

#include <Emul8/Api/ComponentProfile.h>
#include <Emul8/Api/GuestAddress.h>
#include <Emul8/Api/InvocationMemoryLayout.h>
#include <Emul8/Api/RawCallFrame.h>
#include <Emul8/Api/X64CpuState.h>
#include <Emul8/Api/ExecutionLimits.h>

namespace Emul8::Api
{
    struct InvocationRequest final
    {
        GuestAddress targetAddress = 0;
        RawCallFrame callFrame = { };
        std::optional<X64CpuState> initialCpuState = { };
        std::optional<ComponentProfile> componentProfileOverride = { };
        std::optional<InvocationMemoryLayout> memoryLayoutOverride = { };
        std::optional<ExecutionLimits> executionLimitsOverride = { };
    };
}
