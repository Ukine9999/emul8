#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include <Emul8/Api/Core/Result.h>
#include <Emul8/Adapters/Windows/ImportInfo.h>
#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Adapters::Windows
{
    class WindowsImportCatalog final
    {
    public:
        WindowsImportCatalog(const Spi::IMemoryProvider& memoryProvider, std::uint64_t moduleBaseAddress);

        [[nodiscard]] Api::Result<std::vector<ImportInfo>> Enumerate(std::uint32_t maximumDescriptors = 4096, std::uint32_t maximumSymbols = 65536) const;
        [[nodiscard]] Api::Result<std::optional<ImportInfo>> FindByImportAddress(std::uint64_t importAddress) const;
        [[nodiscard]] Api::Result<std::vector<ImportInfo>> FindByResolvedAddress(std::uint64_t resolvedAddress) const;

    private:
        const Spi::IMemoryProvider& m_memoryProvider;
        std::uint64_t m_moduleBaseAddress;
    };
}
