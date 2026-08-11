#pragma once

#include <cstdint>

#include <cstddef>

#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Adapters::Windows
{
    class CurrentProcessMemoryProvider final : public Spi::IMemoryProvider
    {
    public:
        [[nodiscard]] Api::Result<Api::MemoryRegion> QueryRegion(std::uint64_t address) const override;
        [[nodiscard]] Api::Result<void> ReadMemory(std::uint64_t address, std::span<std::byte> destination) const override;
        [[nodiscard]] Api::Result<void> WriteMemory(std::uint64_t address, std::span<const std::byte> source) override;
    };
}
