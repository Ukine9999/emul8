#pragma once

#include "EObservedFlow.h"
#include <cstddef>
#include <cstdint>
#include <span>

namespace Emul8::Spi
{
    class IExecutionObserver
    {
    public:
        virtual ~IExecutionObserver() = default;
        virtual void EnterBlock(std::uint64_t address, std::uint32_t size) noexcept = 0;
        virtual void BeginInstruction(std::uint64_t address, std::span<const std::byte> bytes, EObservedFlow flow) noexcept = 0;
        virtual void EndInstruction(std::uint64_t nextAddress, bool completed) noexcept = 0;
        virtual void ReadMemory(std::uint64_t address, std::uint32_t size, std::uint64_t value) noexcept = 0;
        virtual void BeginMemoryWrite(std::uint64_t address, std::uint32_t size, std::uint64_t value) noexcept = 0;
        virtual void ConfirmMemoryWrite() noexcept = 0;
        virtual void ExternalStateChange() noexcept = 0;
    };
}

