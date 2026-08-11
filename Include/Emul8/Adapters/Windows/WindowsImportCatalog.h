#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <Emul8/Api/Export.h>
#include <Emul8/Api/Result.h>
#include <Emul8/Adapters/Windows/ImportInfo.h>
#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Adapters::Windows
{
    class EMUL8_API WindowsImportCatalog final
    {
    public:
        WindowsImportCatalog(const Spi::IMemoryProvider& memoryProvider, Api::GuestAddress moduleBaseAddress);

        [[nodiscard]] Api::Result<std::vector<ImportInfo>> Enumerate(
            std::uint32_t maximumDescriptors = 4096,
            std::uint32_t maximumSymbols = 65536) const;
        [[nodiscard]] Api::Result<std::optional<ImportInfo>> FindByImportAddress(Api::GuestAddress importAddress) const;
        [[nodiscard]] Api::Result<std::vector<ImportInfo>> FindByResolvedAddress(Api::GuestAddress resolvedAddress) const;

    private:
        const Spi::IMemoryProvider& m_memoryProvider;
        Api::GuestAddress m_moduleBaseAddress;
    };
}
