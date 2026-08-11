#pragma once

#include <cstdint>
#include <optional>

#include <Emul8/Api/Error.h>
#include <Emul8/Api/InvocationState.h>
#include <Emul8/Api/InvocationStopReason.h>
#include <Emul8/Api/X64CpuState.h>

namespace Emul8::Api
{
    struct InvocationResult final
    {
        InvocationState state = { InvocationState::Ready };
        InvocationStopReason stopReason = { InvocationStopReason::None };
        X64CpuState cpuState = { };
        std::optional<Error> error = { };
        std::uint64_t executedInstructions = 0;
    };
}
