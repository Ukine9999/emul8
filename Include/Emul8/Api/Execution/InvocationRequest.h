#pragma once

#include <cstdint>

#include <memory>
#include <optional>

#include <Emul8/Api/Core/ComponentProfile.h>
#include <Emul8/Api/Execution/InvocationMemoryLayout.h>
#include <Emul8/Api/Call/RawCallFrame.h>
#include <Emul8/Api/Cpu/X64CpuState.h>
#include <Emul8/Api/Execution/ExecutionLimits.h>

namespace Emul8::Spi
{
    class IExecutionObserver;
}

namespace Emul8::Api
{
    struct InvocationRequest final
    {
        std::uint64_t targetAddress = 0;
        RawCallFrame callFrame = { };
        std::optional<X64CpuState> initialCpuState = { };
        std::optional<ComponentProfile> componentProfileOverride = { };
        std::optional<InvocationMemoryLayout> memoryLayoutOverride = { };
        std::optional<ExecutionLimits> executionLimitsOverride = { };
        std::shared_ptr<Spi::IExecutionObserver> executionObserver = { };
        bool retainProviderData = false;
    };
}
