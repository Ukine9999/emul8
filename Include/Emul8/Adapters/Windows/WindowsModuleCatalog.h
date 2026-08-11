#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <Emul8/Api/Export.h>
#include <Emul8/Api/Result.h>
#include <Emul8/Adapters/Windows/ModuleInfo.h>
#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Adapters::Windows
{
    class EMUL8_API WindowsModuleCatalog final
    {
    public:
        WindowsModuleCatalog(const Spi::IMemoryProvider& memoryProvider, Api::GuestAddress processEnvironmentBlockAddress);

        [[nodiscard]] Api::Result<std::vector<ModuleInfo>> Enumerate(std::uint32_t maximumModules = 4096) const;
        [[nodiscard]] Api::Result<std::optional<ModuleInfo>> FindByName(const std::wstring& moduleName) const;
        [[nodiscard]] Api::Result<std::optional<Api::GuestAddress>> FindBaseAddress(const std::wstring& moduleName) const;
        [[nodiscard]] Api::Result<std::optional<std::wstring>> FindPath(const std::wstring& moduleName) const;

    private:
        const Spi::IMemoryProvider& m_memoryProvider;
        Api::GuestAddress m_processEnvironmentBlockAddress;
    };
}
