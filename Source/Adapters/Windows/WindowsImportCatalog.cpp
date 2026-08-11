#include <Emul8/Adapters/Windows/WindowsImportCatalog.h>

#include <array>
#include <cstddef>
#include <limits>
#include <utility>

#include "ImportDescriptorWire.h"

namespace Emul8::Adapters::Windows
{
    namespace
    {
        using Internal::ImportDescriptorWire;

        [[nodiscard]] bool AddAddress(Api::GuestAddress baseAddress, std::uint64_t offset, Api::GuestAddress& result)
        {
            if (offset > std::numeric_limits<Api::GuestAddress>::max() - baseAddress)
                return false;

            result = baseAddress + offset;
            return true;
        }

        [[nodiscard]] Api::Result<std::string> ReadAsciiString(
            const Spi::IMemoryProvider& memoryProvider,
            Api::GuestAddress address,
            std::uint32_t maximumLength)
        {
            if (maximumLength == 0)
            {
                return Api::Result<std::string>::Failure(
                    Api::MakeError(Api::ErrorCode::InvalidArgument, "The string length limit must be nonzero", address));
            }

            std::string value;
            value.reserve(maximumLength);
            for (std::uint32_t index = 0; index < maximumLength; ++index)
            {
                Api::GuestAddress byteAddress = 0;
                if (!AddAddress(address, index, byteAddress))
                {
                    return Api::Result<std::string>::Failure(
                        Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import string address overflowed", address));
                }

                const Api::Result<Api::Byte> byteResult = Spi::ReadObject<Api::Byte>(memoryProvider, byteAddress);
                if (!byteResult)
                    return Api::Result<std::string>::Failure(byteResult.Failure());

                const char character = static_cast<char>(std::to_integer<unsigned char>(byteResult.Value()));
                if (character == '\0')
                    return Api::Result<std::string>::Success(std::move(value));

                value.push_back(character);
            }

            return Api::Result<std::string>::Failure(
                Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import string exceeded its configured length limit", address));
        }

        [[nodiscard]] Api::Result<std::vector<ImportInfo>> EnumerateImports(
            const Spi::IMemoryProvider& memoryProvider,
            Api::GuestAddress moduleBaseAddress,
            std::uint32_t maximumDescriptors,
            std::uint32_t maximumSymbols)
        {
            if (moduleBaseAddress == 0 || maximumDescriptors == 0 || maximumSymbols == 0)
            {
                return Api::Result<std::vector<ImportInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::InvalidArgument, "A module base and nonzero import limits are required", moduleBaseAddress));
            }

            const Api::Result<std::uint16_t> dosMagicResult = Spi::ReadObject<std::uint16_t>(memoryProvider, moduleBaseAddress);
            if (!dosMagicResult || dosMagicResult.Value() != 0x5a4d)
            {
                return Api::Result<std::vector<ImportInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The module does not contain a valid DOS header", moduleBaseAddress));
            }

            const Api::Result<std::uint32_t> ntOffsetResult = Spi::ReadObject<std::uint32_t>(memoryProvider, moduleBaseAddress + 0x3c);
            if (!ntOffsetResult)
                return Api::Result<std::vector<ImportInfo>>::Failure(ntOffsetResult.Failure());

            Api::GuestAddress ntHeaderAddress = 0;
            if (!AddAddress(moduleBaseAddress, ntOffsetResult.Value(), ntHeaderAddress))
            {
                return Api::Result<std::vector<ImportInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The NT header address overflowed", moduleBaseAddress));
            }

            const Api::Result<std::uint32_t> signatureResult = Spi::ReadObject<std::uint32_t>(memoryProvider, ntHeaderAddress);
            if (!signatureResult || signatureResult.Value() != 0x00004550)
            {
                return Api::Result<std::vector<ImportInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The module does not contain a valid NT header", ntHeaderAddress));
            }

            Api::GuestAddress optionalHeaderAddress = 0;
            if (!AddAddress(ntHeaderAddress, 0x18, optionalHeaderAddress))
            {
                return Api::Result<std::vector<ImportInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The optional header address overflowed", ntHeaderAddress));
            }

            const Api::Result<std::uint16_t> optionalMagicResult = Spi::ReadObject<std::uint16_t>(memoryProvider, optionalHeaderAddress);
            if (!optionalMagicResult || optionalMagicResult.Value() != 0x20b)
            {
                return Api::Result<std::vector<ImportInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The module is not a PE32+ image", optionalHeaderAddress));
            }

            Api::GuestAddress importDirectoryAddress = 0;
            if (!AddAddress(optionalHeaderAddress, 0x78, importDirectoryAddress))
            {
                return Api::Result<std::vector<ImportInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import directory address overflowed", optionalHeaderAddress));
            }

            const Api::Result<std::uint32_t> importRvaResult = Spi::ReadObject<std::uint32_t>(memoryProvider, importDirectoryAddress);
            if (!importRvaResult)
                return Api::Result<std::vector<ImportInfo>>::Failure(importRvaResult.Failure());

            if (importRvaResult.Value() == 0)
                return Api::Result<std::vector<ImportInfo>>::Success({});

            Api::GuestAddress descriptorAddress = 0;
            if (!AddAddress(moduleBaseAddress, importRvaResult.Value(), descriptorAddress))
            {
                return Api::Result<std::vector<ImportInfo>>::Failure(
                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import descriptor address overflowed", moduleBaseAddress));
            }

            std::vector<ImportInfo> imports;
            std::uint32_t symbolCount = 0;
            for (std::uint32_t descriptorIndex = 0; descriptorIndex < maximumDescriptors; ++descriptorIndex)
            {
                Api::GuestAddress currentDescriptorAddress = 0;
                if (!AddAddress(descriptorAddress, static_cast<std::uint64_t>(descriptorIndex) * sizeof(ImportDescriptorWire), currentDescriptorAddress))
                {
                    return Api::Result<std::vector<ImportInfo>>::Failure(
                        Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import descriptor address overflowed", descriptorAddress));
                }

                const Api::Result<ImportDescriptorWire> descriptorResult = Spi::ReadObject<ImportDescriptorWire>(memoryProvider, currentDescriptorAddress);
                if (!descriptorResult)
                    return Api::Result<std::vector<ImportInfo>>::Failure(descriptorResult.Failure());

                const ImportDescriptorWire& descriptor = descriptorResult.Value();
                if (descriptor.originalFirstThunk == 0 && descriptor.name == 0 && descriptor.firstThunk == 0)
                    return Api::Result<std::vector<ImportInfo>>::Success(std::move(imports));

                if (descriptor.name == 0 || descriptor.firstThunk == 0)
                {
                    return Api::Result<std::vector<ImportInfo>>::Failure(
                        Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import descriptor is malformed", currentDescriptorAddress));
                }

                Api::GuestAddress moduleNameAddress = 0;
                if (!AddAddress(moduleBaseAddress, descriptor.name, moduleNameAddress))
                {
                    return Api::Result<std::vector<ImportInfo>>::Failure(
                        Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import module name address overflowed", moduleBaseAddress));
                }

                const Api::Result<std::string> moduleNameResult = ReadAsciiString(memoryProvider, moduleNameAddress, 1024);
                if (!moduleNameResult)
                    return Api::Result<std::vector<ImportInfo>>::Failure(moduleNameResult.Failure());

                const bool hasNameTable = descriptor.originalFirstThunk != 0;
                const std::uint32_t thunkRva = hasNameTable ? descriptor.originalFirstThunk : descriptor.firstThunk;
                Api::GuestAddress thunkAddress = 0;
                Api::GuestAddress importAddress = 0;
                if (!AddAddress(moduleBaseAddress, thunkRva, thunkAddress) ||
                    !AddAddress(moduleBaseAddress, descriptor.firstThunk, importAddress))
                {
                    return Api::Result<std::vector<ImportInfo>>::Failure(
                        Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import thunk address overflowed", moduleBaseAddress));
                }

                for (std::uint32_t symbolIndex = 0; symbolIndex < maximumSymbols; ++symbolIndex)
                {
                    if (symbolCount >= maximumSymbols)
                    {
                        return Api::Result<std::vector<ImportInfo>>::Failure(
                            Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import symbol limit was exceeded", thunkAddress));
                    }

                    Api::GuestAddress currentThunkAddress = 0;
                    Api::GuestAddress currentImportAddress = 0;
                    const std::uint64_t thunkOffset = static_cast<std::uint64_t>(symbolIndex) * sizeof(std::uint64_t);
                    if (!AddAddress(thunkAddress, thunkOffset, currentThunkAddress) ||
                        !AddAddress(importAddress, thunkOffset, currentImportAddress))
                    {
                        return Api::Result<std::vector<ImportInfo>>::Failure(
                            Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import thunk address overflowed", thunkAddress));
                    }

                    const Api::Result<std::uint64_t> resolvedAddressResult = Spi::ReadObject<std::uint64_t>(memoryProvider, currentImportAddress);
                    if (!resolvedAddressResult)
                        return Api::Result<std::vector<ImportInfo>>::Failure(resolvedAddressResult.Failure());

                    if (resolvedAddressResult.Value() == 0)
                        break;

                    auto importInfo = ImportInfo();
                    importInfo.moduleName = moduleNameResult.Value();
                    importInfo.thunkAddress = hasNameTable ? currentThunkAddress : currentImportAddress;
                    importInfo.importAddress = currentImportAddress;

                    if (hasNameTable)
                    {
                        const Api::Result<std::uint64_t> thunkValueResult = Spi::ReadObject<std::uint64_t>(memoryProvider, currentThunkAddress);
                        if (!thunkValueResult)
                            return Api::Result<std::vector<ImportInfo>>::Failure(thunkValueResult.Failure());

                        const std::uint64_t ordinalFlag = 1ull << 63;
                        if ((thunkValueResult.Value() & ordinalFlag) != 0)
                        {
                            importInfo.ordinal = static_cast<std::uint16_t>(thunkValueResult.Value() & 0xffff);
                        }
                        else
                        {
                            Api::GuestAddress importByNameAddress = 0;
                            if (!AddAddress(moduleBaseAddress, static_cast<std::uint32_t>(thunkValueResult.Value()), importByNameAddress) ||
                                !AddAddress(importByNameAddress, sizeof(std::uint16_t), importByNameAddress))
                            {
                                return Api::Result<std::vector<ImportInfo>>::Failure(
                                    Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import name address overflowed", moduleBaseAddress));
                            }

                            const Api::Result<std::string> symbolNameResult = ReadAsciiString(memoryProvider, importByNameAddress, 2048);
                            if (!symbolNameResult)
                                return Api::Result<std::vector<ImportInfo>>::Failure(symbolNameResult.Failure());

                            importInfo.symbolName = symbolNameResult.Value();
                        }
                    }

                    importInfo.resolvedAddress = resolvedAddressResult.Value();
                    imports.push_back(std::move(importInfo));
                    ++symbolCount;
                }
            }

            return Api::Result<std::vector<ImportInfo>>::Failure(
                Api::MakeError(Api::ErrorCode::ModuleCatalogFailed, "The import descriptor limit was exceeded", descriptorAddress));
        }
    }

    WindowsImportCatalog::WindowsImportCatalog(const Spi::IMemoryProvider& memoryProvider, Api::GuestAddress moduleBaseAddress)
        : m_memoryProvider(memoryProvider)
        , m_moduleBaseAddress(moduleBaseAddress)
    {
    }

    Api::Result<std::vector<ImportInfo>> WindowsImportCatalog::Enumerate(
        std::uint32_t maximumDescriptors,
        std::uint32_t maximumSymbols) const
    {
        return EnumerateImports(m_memoryProvider, m_moduleBaseAddress, maximumDescriptors, maximumSymbols);
    }

    Api::Result<std::optional<ImportInfo>> WindowsImportCatalog::FindByImportAddress(Api::GuestAddress importAddress) const
    {
        const Api::Result<std::vector<ImportInfo>> importsResult = Enumerate();
        if (!importsResult)
            return Api::Result<std::optional<ImportInfo>>::Failure(importsResult.Failure());

        for (const ImportInfo& importInfo : importsResult.Value())
        {
            if (importInfo.importAddress == importAddress)
                return Api::Result<std::optional<ImportInfo>>::Success(importInfo);
        }

        return Api::Result<std::optional<ImportInfo>>::Success(std::nullopt);
    }

    Api::Result<std::vector<ImportInfo>> WindowsImportCatalog::FindByResolvedAddress(Api::GuestAddress resolvedAddress) const
    {
        const Api::Result<std::vector<ImportInfo>> importsResult = Enumerate();
        if (!importsResult)
            return Api::Result<std::vector<ImportInfo>>::Failure(importsResult.Failure());

        std::vector<ImportInfo> matches;
        for (const ImportInfo& importInfo : importsResult.Value())
        {
            if (importInfo.resolvedAddress == resolvedAddress)
                matches.push_back(importInfo);
        }

        return Api::Result<std::vector<ImportInfo>>::Success(std::move(matches));
    }
}
