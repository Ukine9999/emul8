#pragma once

#include <cstdint>
#include <optional>

#include <Emul8/Api/Core/Error.h>
#include <Emul8/Api/Execution/InvocationState.h>
#include <Emul8/Api/Execution/InvocationStopReason.h>
#include <Emul8/Api/Cpu/X64CpuState.h>

namespace Emul8::Api
{
    struct InvocationResult final
    {
        EInvocationState state = { EInvocationState::READY };
        EInvocationStopReason stopReason = { EInvocationStopReason::NONE };
        X64CpuState cpuState = { };
        std::optional<Error> error = { };
        std::uint64_t executedInstructions = 0;
    };
}
