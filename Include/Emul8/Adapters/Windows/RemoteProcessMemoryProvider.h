#pragma once

#include <Windows.h>

#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Adapters::Windows
{
    class EMUL8_API RemoteProcessMemoryProvider final : public Spi::IMemoryProvider
    {
    public:
        explicit RemoteProcessMemoryProvider(HANDLE processHandle);

        [[nodiscard]] Api::Result<Api::MemoryRegion> QueryRegion(Api::GuestAddress address) const override;
        [[nodiscard]] Api::Result<void> ReadMemory(Api::GuestAddress address, std::span<Api::Byte> destination) const override;
        [[nodiscard]] Api::Result<void> WriteMemory(Api::GuestAddress address, std::span<const Api::Byte> source) override;

        [[nodiscard]] HANDLE GetProcessHandle() const;

    private:
        HANDLE m_processHandle;
    };
}
