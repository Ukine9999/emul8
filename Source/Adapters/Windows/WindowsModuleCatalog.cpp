#include <Emul8/Adapters/Windows/WindowsModuleCatalog.h>

#include <Windows.h>

#include "LdrDataTableEntryWire.h"

#include <array>
#include <cstddef>
#include <cstring>
#include <limits>
#include <unordered_set>
#include <utility>

namespace Emul8::Adapters::Windows
{
    namespace
    {
        using Internal::ListEntryWire;
        using Internal::UnicodeStringWire;
        using Internal::LdrDataTableEntryWire;

        [[nodiscard]] Api::Result<std::wstring> ReadUnicodeString(const Spi::IMemoryProvider& memoryProvider, const UnicodeStringWire& string)
        {
            if (string.length == 0)
                return Api::Result<std::wstring>::Success(L"");

            if ((string.length & 1) != 0 || string.length > string.maximumLength || string.buffer == 0)
            {
                return Api::Result<std::wstring>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The module name Unicode string is invalid", string.buffer));
            }

            std::vector<Api::Byte> bytes(string.length);
            const Api::Result<void> readResult = memoryProvider.ReadMemory(string.buffer, bytes);
            if (!readResult)
                return Api::Result<std::wstring>::Failure(readResult.Failure());

            std::wstring value(bytes.size() / sizeof(wchar_t), L'\0');
            std::memcpy(value.data(), bytes.data(), bytes.size());
            return Api::Result<std::wstring>::Success(std::move(value));
        }

        [[nodiscard]] Api::Result<std::vector<ModuleInfo>> EnumerateOnce(
            const Spi::IMemoryProvider& memoryProvider,
            Api::GuestAddress processEnvironmentBlockAddress,
            std::uint32_t maximumModules)
        {
            if (processEnvironmentBlockAddress > std::numeric_limits<Api::GuestAddress>::max() - 0x18)
            {
                return Api::Result<std::vector<ModuleInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The process environment block address is invalid", processEnvironmentBlockAddress));
            }

            const Api::Result<std::uint64_t> ldrResult = Spi::ReadObject<std::uint64_t>(memoryProvider, processEnvironmentBlockAddress + 0x18);
            if (!ldrResult)
                return Api::Result<std::vector<ModuleInfo>>::Failure(ldrResult.Failure());

            if (ldrResult.Value() == 0 || ldrResult.Value() > std::numeric_limits<Api::GuestAddress>::max() - 0x20)
            {
                return Api::Result<std::vector<ModuleInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The PEB loader pointer is invalid", processEnvironmentBlockAddress));
            }

            const Api::GuestAddress listHeadAddress = ldrResult.Value() + 0x20;
            const Api::Result<ListEntryWire> initialHeadResult = Spi::ReadObject<ListEntryWire>(memoryProvider, listHeadAddress);
            if (!initialHeadResult)
                return Api::Result<std::vector<ModuleInfo>>::Failure(initialHeadResult.Failure());

            std::vector<ModuleInfo> modules;
            std::unordered_set<Api::GuestAddress> visitedLinks;
            Api::GuestAddress linkAddress = initialHeadResult.Value().forwardLink;
            while (linkAddress != listHeadAddress)
            {
                if (modules.size() >= maximumModules)
                {
                    return Api::Result<std::vector<ModuleInfo>>::Failure(
                        Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The module list exceeded its configured node limit", linkAddress));
                }

                if (linkAddress < offsetof(LdrDataTableEntryWire, inMemoryOrderLinks) || !visitedLinks.insert(linkAddress).second)
                {
                    return Api::Result<std::vector<ModuleInfo>>::Failure(
                        Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The module list is cyclic or malformed", linkAddress));
                }

                const Api::GuestAddress entryAddress = linkAddress - offsetof(LdrDataTableEntryWire, inMemoryOrderLinks);
                const Api::Result<LdrDataTableEntryWire> entryResult = Spi::ReadObject<LdrDataTableEntryWire>(memoryProvider, entryAddress);
                if (!entryResult)
                    return Api::Result<std::vector<ModuleInfo>>::Failure(entryResult.Failure());

                const LdrDataTableEntryWire& entry = entryResult.Value();
                if (entry.inMemoryOrderLinks.forwardLink == 0)
                {
                    return Api::Result<std::vector<ModuleInfo>>::Failure(
                        Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The module list contains a null forward link", linkAddress));
                }

                const Api::Result<std::wstring> baseNameResult = ReadUnicodeString(memoryProvider, entry.baseDllName);
                if (!baseNameResult)
                    return Api::Result<std::vector<ModuleInfo>>::Failure(baseNameResult.Failure());

                const Api::Result<std::wstring> fullPathResult = ReadUnicodeString(memoryProvider, entry.fullDllName);
                if (!fullPathResult)
                    return Api::Result<std::vector<ModuleInfo>>::Failure(fullPathResult.Failure());

                modules.push_back(ModuleInfo(entry.dllBase, entry.imageSize, baseNameResult.Value(), fullPathResult.Value()));
                linkAddress = entry.inMemoryOrderLinks.forwardLink;
            }

            const Api::Result<ListEntryWire> finalHeadResult = Spi::ReadObject<ListEntryWire>(memoryProvider, listHeadAddress);
            if (!finalHeadResult)
                return Api::Result<std::vector<ModuleInfo>>::Failure(finalHeadResult.Failure());

            if (finalHeadResult.Value().forwardLink != initialHeadResult.Value().forwardLink ||
                finalHeadResult.Value().backwardLink != initialHeadResult.Value().backwardLink)
            {
                return Api::Result<std::vector<ModuleInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The module list changed during enumeration", listHeadAddress));
            }

            return Api::Result<std::vector<ModuleInfo>>::Success(std::move(modules));
        }

        [[nodiscard]] bool NamesEqualOrdinal(const std::wstring& left, const std::wstring& right)
        {
            return CompareStringOrdinal(left.c_str(), static_cast<int>(left.size()), right.c_str(), static_cast<int>(right.size()), TRUE) == CSTR_EQUAL;
        }
    }

    WindowsModuleCatalog::WindowsModuleCatalog(const Spi::IMemoryProvider& memoryProvider, Api::GuestAddress processEnvironmentBlockAddress)
        : m_memoryProvider(memoryProvider),
          m_processEnvironmentBlockAddress(processEnvironmentBlockAddress)
    {
    }

    Api::Result<std::vector<ModuleInfo>> WindowsModuleCatalog::Enumerate(std::uint32_t maximumModules) const
    {
        if (maximumModules == 0)
        {
            return Api::Result<std::vector<ModuleInfo>>::Failure(
                Api::MakeError(Api::ErrorCode::InvalidArgument, "The module node limit must be nonzero"));
        }

        Api::Result<std::vector<ModuleInfo>> finalResult = Api::Result<std::vector<ModuleInfo>>::Failure(
            Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "Module enumeration did not run"));
        for (std::uint32_t attempt = 0; attempt < 3; ++attempt)
        {
            finalResult = EnumerateOnce(m_memoryProvider, m_processEnvironmentBlockAddress, maximumModules);
            if (finalResult)
                return finalResult;
        }

        return finalResult;
    }

    Api::Result<std::optional<ModuleInfo>> WindowsModuleCatalog::FindByName(const std::wstring& moduleName) const
    {
        const Api::Result<std::vector<ModuleInfo>> modulesResult = Enumerate();
        if (!modulesResult)
            return Api::Result<std::optional<ModuleInfo>>::Failure(modulesResult.Failure());

        for (const ModuleInfo& module : modulesResult.Value())
        {
            if (NamesEqualOrdinal(module.baseName, moduleName))
                return Api::Result<std::optional<ModuleInfo>>::Success(module);
        }

        return Api::Result<std::optional<ModuleInfo>>::Success(std::nullopt);
    }

    Api::Result<std::optional<Api::GuestAddress>> WindowsModuleCatalog::FindBaseAddress(const std::wstring& moduleName) const
    {
        const Api::Result<std::optional<ModuleInfo>> moduleResult = FindByName(moduleName);
        if (!moduleResult)
            return Api::Result<std::optional<Api::GuestAddress>>::Failure(moduleResult.Failure());

        if (!moduleResult.Value().has_value())
            return Api::Result<std::optional<Api::GuestAddress>>::Success(std::nullopt);

        return Api::Result<std::optional<Api::GuestAddress>>::Success(moduleResult.Value()->baseAddress);
    }

    Api::Result<std::optional<std::wstring>> WindowsModuleCatalog::FindPath(const std::wstring& moduleName) const
    {
        const Api::Result<std::optional<ModuleInfo>> moduleResult = FindByName(moduleName);
        if (!moduleResult)
            return Api::Result<std::optional<std::wstring>>::Failure(moduleResult.Failure());

        if (!moduleResult.Value().has_value())
            return Api::Result<std::optional<std::wstring>>::Success(std::nullopt);

        return Api::Result<std::optional<std::wstring>>::Success(moduleResult.Value()->fullPath);
    }
}
