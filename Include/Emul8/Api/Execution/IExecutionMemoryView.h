#pragma once

#include <cstdint>

#include <cstddef>

#include <span>

#include <Emul8/Api/Core/Result.h>
#include <Emul8/Api/Types.h>

namespace Emul8::Api
{
    class IExecutionMemoryView
    {
    public:
        virtual ~IExecutionMemoryView() = default;

        [[nodiscard]] virtual Result<void> ReadMemory(std::uint64_t address, std::span<std::byte> destination) const = 0;
    };
}
