#pragma once

#include <cstdint>

namespace Emul8::Api
{
    enum class ErrorCode : std::uint32_t
    {
        InvalidArgument,
        InvalidState,
        MissingComponent,
        MemoryUnavailable,
        MemoryDenied,
        MemoryReadFailed,
        MemoryWriteFailed,
        MemoryMappingFailed,
        DecodeFailed,
        ExecutionFault,
        ExecutionStopped,
        InstructionBudgetExceeded,
        TimeBudgetExceeded,
        UnsupportedInstruction,
        UnsupportedSystemCall,
        RuleFailed,
        ExternalCallFailed,
        WindowsEnvironmentUnavailable,
        ModuleCatalogFailed
    };
}
