#pragma once

#include <cstdint>
#include <optional>

#include <Emul8/Api/ExecutionEvent.h>
#include <Emul8/Api/MemoryAccessType.h>
#include <Emul8/Api/Types.h>
#include <Emul8/Api/X64CpuState.h>

namespace Emul8::Api
{
    struct ExecutionSnapshot final
    {
        ExecutionEvent event = { ExecutionEvent::BeforeInstruction };
        X64CpuState cpuState = { };
        GuestAddress instructionPointer = 0;
        std::uint32_t instructionSize = 0;
        std::optional<GuestAddress> callTarget = { };
        std::optional<MemoryAccessType> memoryAccessType = { };
        std::optional<GuestAddress> memoryAddress = { };
        std::optional<std::uint64_t> memoryValue = { };
        std::optional<std::uint32_t> memorySize = { };
    };
}
