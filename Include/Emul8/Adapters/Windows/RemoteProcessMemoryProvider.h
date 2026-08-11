#pragma once

#include <cstdint>

#include <cstddef>

#include <Windows.h>

#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Adapters::Windows
{
    class RemoteProcessMemoryProvider final : public Spi::IMemoryProvider
    {
    public:
        explicit RemoteProcessMemoryProvider(HANDLE processHandle);

        [[nodiscard]] Api::Result<Api::MemoryRegion> QueryRegion(std::uint64_t address) const override;
        [[nodiscard]] Api::Result<void> ReadMemory(std::uint64_t address, std::span<std::byte> destination) const override;
        [[nodiscard]] Api::Result<void> WriteMemory(std::uint64_t address, std::span<const std::byte> source) override;

        [[nodiscard]] HANDLE GetProcessHandle() const;

    private:
        HANDLE m_processHandle;
    };
}
