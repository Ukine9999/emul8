#pragma once

#include <cstdint>
#include <optional>

#include <Emul8/Api/Execution/ExecutionEvent.h>
#include <Emul8/Api/Memory/MemoryAccessType.h>
#include <Emul8/Api/Types.h>
#include <Emul8/Api/Cpu/X64CpuState.h>

namespace Emul8::Api
{
    struct ExecutionSnapshot final
    {
        EExecutionEvent event = { EExecutionEvent::BEFORE_INSTRUCTION };
        X64CpuState cpuState = { };
        std::uint64_t instructionPointer = 0;
        std::uint32_t instructionSize = 0;
        std::optional<std::uint64_t> callTarget = { };
        std::optional<EMemoryAccessType> memoryAccessType = { };
        std::optional<std::uint64_t> memoryAddress = { };
        std::optional<std::uint64_t> memoryValue = { };
        std::optional<std::uint32_t> memorySize = { };
    };
}
