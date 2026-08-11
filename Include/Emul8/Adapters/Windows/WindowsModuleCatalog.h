#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <Emul8/Api/Core/Result.h>
#include <Emul8/Adapters/Windows/ModuleInfo.h>
#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Adapters::Windows
{
    class WindowsModuleCatalog final
    {
    public:
        WindowsModuleCatalog(const Spi::IMemoryProvider& memoryProvider, std::uint64_t processEnvironmentBlockAddress);

        [[nodiscard]] Api::Result<std::vector<ModuleInfo>> Enumerate(std::uint32_t maximumModules = 4096) const;
        [[nodiscard]] Api::Result<std::optional<ModuleInfo>> FindByName(const std::wstring& moduleName) const;
        [[nodiscard]] Api::Result<std::optional<std::uint64_t>> FindBaseAddress(const std::wstring& moduleName) const;
        [[nodiscard]] Api::Result<std::optional<std::wstring>> FindPath(const std::wstring& moduleName) const;

    private:
        const Spi::IMemoryProvider& m_memoryProvider;
        std::uint64_t m_processEnvironmentBlockAddress;
    };
}
