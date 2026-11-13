#include "MemorySpace.h"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace Emul8::Core
{
    MemorySpace::MemorySpace(std::shared_ptr<Spi::IMemoryProvider> baseProvider, std::shared_ptr<const Api::MemoryProfile> memoryProfile, bool retainProviderData)
        : m_baseProvider(std::move(baseProvider)), m_retainProviderData(retainProviderData)
    {
        if (!memoryProfile)
            return;

        for (const Api::MemoryProfileBinding& definition : memoryProfile->GetBindings())
        {
            auto binding = RuntimeBinding();
            binding.definition = definition;
            binding.replacementBytes = definition.replacementBytes;
            for (const Api::SparseMemoryByte& byte : definition.sparseBytes)
                binding.localBytes.emplace(byte.offset, byte.value);

            m_bindings.push_back(std::move(binding));
        }
    }

    Api::Result<void> MemorySpace::AddLocalRange(Api::AddressRange range, Api::EMemoryPermission permissions)
    {
        if (!range.IsValid())
            return Api::Result<void>::Failure(Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "Invocation-local range is invalid", range.address));

        if (permissions == Api::EMemoryPermission::NONE)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "Invocation-local range requires a permission", range.address));
        }

        for (const LocalRange& localRange : m_localRanges)
        {
            if (localRange.range.Overlaps(range))
            {
                return Api::Result<void>::Failure(
                    Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "Invocation-local ranges overlap", range.address));
            }
        }

        auto localRange = LocalRange();
        localRange.range = range;
        localRange.permissions = permissions;
        localRange.bytes.resize(static_cast<std::size_t>(range.size));
        m_localRanges.push_back(std::move(localRange));
        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::CheckAccess(std::uint64_t address, std::uint64_t size, Api::EMemoryAccessType accessType) const
    {
        const Api::Result<void> rangeResult = ValidateRange(address, size);
        if (!rangeResult)
            return rangeResult;

        const Api::EMemoryPermission requiredPermission = RequiredPermission(accessType);
        for (std::uint64_t byteOffset = 0; byteOffset < size; ++byteOffset)
        {
            const std::uint64_t byteAddress = address + byteOffset;
            const Api::Result<Api::EMemoryPermission> permissionResult = ResolvePermissions(byteAddress, 0, true, true);
            if (!permissionResult)
                return Api::Result<void>::Failure(permissionResult.Failure());

            if (!Api::HasPermission(permissionResult.Value(), requiredPermission))
            {
                return Api::Result<void>::Failure(
                    Api::MakeError(Api::EErrorCode::MEMORY_DENIED, "The effective memory view denied the requested access", byteAddress));
            }
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::ReadMemory(std::uint64_t address, std::span<std::byte> destination) const
    {
        const Api::Result<void> rangeResult = ValidateRange(address, destination.size());
        if (!rangeResult)
            return rangeResult;

        const Api::Result<void> accessResult = CheckAccess(address, destination.size(), Api::EMemoryAccessType::READ);
        if (!accessResult)
            return accessResult;

        std::size_t byteIndex = 0;
        while (byteIndex < destination.size())
        {
            const std::uint64_t byteAddress = address + byteIndex;
            const Api::Result<ReadSource> sourceResult = ResolveReadSource(byteAddress, 0, true);
            if (!sourceResult)
                return Api::Result<void>::Failure(sourceResult.Failure());

            const ReadSource& source = sourceResult.Value();
            std::size_t byteCount = 1;
            while (byteIndex + byteCount < destination.size())
            {
                const Api::Result<ReadSource> nextSourceResult = ResolveReadSource(address + byteIndex + byteCount, 0, true);
                if (!nextSourceResult)
                    return Api::Result<void>::Failure(nextSourceResult.Failure());

                if (!IsContiguousReadSource(source, nextSourceResult.Value()))
                    break;

                ++byteCount;
            }

            if (source.kind == EReadSourceKind::PROVIDER)
            {
                const Api::Result<void> readResult = ReadProviderMemory(*source.provider,
                    source.providerAddress,
                    destination.subspan(byteIndex, byteCount));
                if (!readResult)
                    return readResult;
            }
            else
            {
                for (std::size_t sourceByteIndex = 0; sourceByteIndex < byteCount; ++sourceByteIndex)
                {
                    ReadSource byteSource = source;
                    byteSource.sourceOffset += sourceByteIndex;
                    const Api::Result<std::byte> byteResult = ReadSourceByte(byteSource);
                    if (!byteResult)
                        return Api::Result<void>::Failure(byteResult.Failure());

                    destination[byteIndex + sourceByteIndex] = byteResult.Value();
                }
            }

            byteIndex += byteCount;
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::ReadBestEffort(std::uint64_t address, std::span<std::byte> destination) const
    {
        const Api::Result<void> rangeResult = ValidateRange(address, destination.size());
        if (!rangeResult)
            return rangeResult;

        std::fill(destination.begin(), destination.end(), std::byte());
        const bool baseRead = m_baseProvider && ReadProviderMemory(*m_baseProvider, address, destination);
        for (std::size_t byteIndex = 0; byteIndex < destination.size(); ++byteIndex)
        {
            const std::uint64_t byteAddress = address + byteIndex;
            const Api::Result<ReadSource> sourceResult = ResolveReadSource(byteAddress, 0, true);
            if (!sourceResult)
                continue;

            const ReadSource& source = sourceResult.Value();
            if (baseRead && source.kind == EReadSourceKind::PROVIDER && source.provider == m_baseProvider.get() &&
                source.providerAddress == byteAddress)
                continue;

            const Api::Result<std::byte> byteResult = ReadSourceByte(source);
            if (byteResult)
                destination[byteIndex] = byteResult.Value();
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::ReadStrictPage(std::uint64_t address, std::span<std::byte> destination) const
    {
        const Api::Result<void> rangeResult = ValidateRange(address, destination.size());
        if (!rangeResult)
            return rangeResult;

        const Api::Result<void> baseResult = ReadProviderMemory(*m_baseProvider, address, destination);
        if (!baseResult)
            return ReadMemory(address, destination);

        for (std::size_t byteIndex = 0; byteIndex < destination.size(); ++byteIndex)
        {
            const std::uint64_t byteAddress = address + byteIndex;
            const Api::Result<ReadSource> sourceResult = ResolveReadSource(byteAddress, 0, true);
            if (!sourceResult)
                return Api::Result<void>::Failure(sourceResult.Failure());

            const ReadSource& source = sourceResult.Value();
            if (source.kind == EReadSourceKind::PROVIDER && source.provider == m_baseProvider.get() &&
                source.providerAddress == byteAddress)
                continue;

            const Api::Result<std::byte> byteResult = ReadSourceByte(source);
            if (!byteResult)
                return Api::Result<void>::Failure(byteResult.Failure());
            destination[byteIndex] = byteResult.Value();
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::WriteGuestMemory(std::uint64_t address, std::span<const std::byte> source)
    {
        const Api::Result<void> rangeResult = ValidateRange(address, source.size());
        if (!rangeResult)
            return rangeResult;

        const Api::Result<void> accessResult = CheckAccess(address, source.size(), Api::EMemoryAccessType::WRITE);
        if (!accessResult)
            return accessResult;

        std::vector<WriteTarget> targets;
        targets.reserve(source.size());
        for (std::size_t byteIndex = 0; byteIndex < source.size(); ++byteIndex)
        {
            const Api::Result<WriteTarget> targetResult = ResolveGuestWriteTarget(address + byteIndex, 0, true, true);
            if (!targetResult)
                return Api::Result<void>::Failure(targetResult.Failure());

            targets.push_back(targetResult.Value());
        }

        const Api::Result<void> providerResult = WriteProviderTargets(source, targets);
        if (!providerResult)
            return providerResult;

        return CommitLocalTargets(source, targets);
    }

    Api::Result<void> MemorySpace::WriteMemory(std::uint64_t address, std::span<const std::byte> source, Api::EMirrorWriteMode writeMode)
    {
        const Api::Result<void> rangeResult = ValidateRange(address, source.size());
        if (!rangeResult)
            return rangeResult;

        if (writeMode == Api::EMirrorWriteMode::DENY)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::EErrorCode::MEMORY_DENIED, "The requested memory write was denied", address));
        }

        if (writeMode == Api::EMirrorWriteMode::LOCAL_ONLY)
            return PatchMemory(address, source, Api::EMirrorWriteMode::LOCAL_ONLY);

        std::vector<WriteTarget> targets;
        targets.reserve(source.size());
        for (std::size_t byteIndex = 0; byteIndex < source.size(); ++byteIndex)
        {
            const Api::Result<WriteTarget> targetResult = ResolveDirectForwardTarget(address + byteIndex, 0);
            if (!targetResult)
                return Api::Result<void>::Failure(targetResult.Failure());

            const Api::Result<void> accessResult = CheckForwardTargetAccess(targetResult.Value());
            if (!accessResult)
                return accessResult;

            targets.push_back(targetResult.Value());
        }

        const Api::Result<void> providerResult = WriteProviderTargets(source, targets);
        if (!providerResult)
            return providerResult;

        return CommitLocalTargets(source, targets);
    }

    Api::Result<void> MemorySpace::PatchMemory(
        std::uint64_t address,
        std::span<const std::byte> source,
        Api::EMirrorWriteMode writeMode,
        bool codePublication)
    {
        const Api::Result<void> rangeResult = ValidateRange(address, source.size());
        if (!rangeResult)
            return rangeResult;

        if (writeMode == Api::EMirrorWriteMode::DENY)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::EErrorCode::MEMORY_DENIED, "The requested memory patch was denied", address));
        }

        const Api::Result<void> readAccessResult = CheckAccess(address, source.size(), Api::EMemoryAccessType::READ);
        if (!readAccessResult)
            return readAccessResult;

        if (writeMode == Api::EMirrorWriteMode::FORWARD)
        {
            const Api::Result<void> forwardResult = WriteMemory(address, source, Api::EMirrorWriteMode::FORWARD);
            if (!forwardResult)
                return forwardResult;
        }

        for (std::size_t byteIndex = 0; byteIndex < source.size(); ++byteIndex)
        {
            auto patch = PatchByte(source[byteIndex], writeMode);
            patch.m_originalValue = source[byteIndex];
            patch.m_codePublication = codePublication;
            m_patches[address + byteIndex] = patch;
        }

        return Api::Result<void>::Success();
    }

    Api::Result<Api::MemoryRegion> MemorySpace::QueryRegion(std::uint64_t address) const
    {
        const Api::Result<Api::EMemoryPermission> permissionResult = ResolvePermissions(address, 0, true, true);
        if (!permissionResult)
            return Api::Result<Api::MemoryRegion>::Failure(permissionResult.Failure());

        return Api::Result<Api::MemoryRegion>::Success(
            Api::MemoryRegion(Api::AddressRange(address, 1), permissionResult.Value()));
    }

    Api::Result<void> MemorySpace::ReadProviderMemory(const Spi::IMemoryProvider& provider, std::uint64_t address, std::span<std::byte> destination) const
    {
        if (!m_retainProviderData)
            return provider.ReadMemory(address, destination);

        auto& pages = m_providerPages[&provider];
        auto byteIndex = std::size_t(0);
        while (byteIndex < destination.size())
        {
            const auto currentAddress = address + byteIndex;
            const auto pageAddress = Api::AlignDown(currentAddress, Api::MemoryPageSize);
            const auto pageOffset = static_cast<std::size_t>(currentAddress - pageAddress);
            const auto byteCount = (std::min)(destination.size() - byteIndex, static_cast<std::size_t>(Api::MemoryPageSize) - pageOffset);
            auto& page = pages.try_emplace(pageAddress).first->second;
            if (page.m_complete)
                std::copy_n(page.m_bytes.data() + pageOffset, byteCount, destination.data() + byteIndex);
            else
            {
                auto sourceIndex = std::size_t(0);
                while (sourceIndex < byteCount)
                {
                    if (page.m_validBytes[pageOffset + sourceIndex])
                    {
                        destination[byteIndex + sourceIndex] = page.m_bytes[pageOffset + sourceIndex];
                        ++sourceIndex;
                        continue;
                    }

                    const auto missingStart = sourceIndex;
                    while (sourceIndex < byteCount && !page.m_validBytes[pageOffset + sourceIndex])
                        ++sourceIndex;

                    const auto missingCount = sourceIndex - missingStart;
                    const auto readResult = provider.ReadMemory(
                        currentAddress + missingStart,
                        std::span<std::byte>(page.m_bytes).subspan(pageOffset + missingStart, missingCount));
                    if (!readResult)
                    {
                        if (page.m_validBytes.none())
                            pages.erase(pageAddress);

                        return readResult;
                    }

                    if (pageOffset + missingStart == 0 && missingCount == Api::MemoryPageSize)
                        page.m_validBytes.set();
                    else
                    {
                        for (auto validIndex = std::size_t(0); validIndex < missingCount; ++validIndex)
                            page.m_validBytes.set(pageOffset + missingStart + validIndex);
                    }
                    std::copy_n(page.m_bytes.data() + pageOffset + missingStart, missingCount, destination.data() + byteIndex + missingStart);
                }
                page.m_complete = page.m_validBytes.all();
            }
            byteIndex += byteCount;
        }
        return Api::Result<void>::Success();
    }

    void MemorySpace::UpdateCachedProviderMemory(const Spi::IMemoryProvider& provider, std::uint64_t address, std::span<const std::byte> source)
    {
        const auto providerPages = m_providerPages.find(&provider);
        if (providerPages == m_providerPages.end())
            return;

        auto byteIndex = std::size_t(0);
        while (byteIndex < source.size())
        {
            const auto currentAddress = address + byteIndex;
            const auto pageAddress = Api::AlignDown(currentAddress, Api::MemoryPageSize);
            const auto pageOffset = static_cast<std::size_t>(currentAddress - pageAddress);
            const auto byteCount = (std::min)(source.size() - byteIndex, static_cast<std::size_t>(Api::MemoryPageSize) - pageOffset);
            const auto cached = providerPages->second.find(pageAddress);
            if (cached != providerPages->second.end())
            {
                auto& page = cached->second;
                std::copy_n(source.data() + byteIndex, byteCount, page.m_bytes.data() + pageOffset);
                if (!page.m_complete)
                {
                    for (auto validIndex = std::size_t(0); validIndex < byteCount; ++validIndex)
                        page.m_validBytes.set(pageOffset + validIndex);

                    page.m_complete = page.m_validBytes.all();
                }
            }
            byteIndex += byteCount;
        }
    }

    void MemorySpace::InvalidateCachedProviderMemory(const Spi::IMemoryProvider& provider, std::uint64_t address, std::uint64_t size)
    {
        const auto providerPages = m_providerPages.find(&provider);
        if (providerPages == m_providerPages.end())
            return;

        auto remaining = size;
        auto cursor = address;
        while (remaining != 0)
        {
            const auto pageAddress = Api::AlignDown(cursor, Api::MemoryPageSize);
            const auto pageOffset = static_cast<std::size_t>(cursor - pageAddress);
            const auto byteCount = (std::min)(remaining, Api::MemoryPageSize - pageOffset);
            const auto cached = providerPages->second.find(pageAddress);
            if (cached != providerPages->second.end())
            {
                if (pageOffset == 0 && byteCount == Api::MemoryPageSize)
                    providerPages->second.erase(cached);
                else
                {
                    auto& page = cached->second;
                    for (auto validIndex = std::size_t(0); validIndex < byteCount; ++validIndex)
                        page.m_validBytes.reset(pageOffset + validIndex);

                    page.m_complete = false;
                    if (page.m_validBytes.none())
                        providerPages->second.erase(cached);
                }
            }
            cursor += byteCount;
            remaining -= byteCount;
        }
    }

    void MemorySpace::InvalidateCode(std::uint64_t address, std::uint64_t size)
    {
        for (auto patch = m_patches.begin(); patch != m_patches.end();)
        {
            if (patch->first >= address && patch->first - address < size && patch->second.m_fromPreviousInvocation)
            {
                if (patch->second.m_changedAfterRestart)
                {
                    patch->second.m_persistent = false;
                    patch->second.m_codePublication = false;
                    patch->second.m_fromPreviousInvocation = false;
                    ++patch;
                }
                else
                    patch = m_patches.erase(patch);
            }
            else
                ++patch;
        }
        if (!m_retainProviderData)
            return;

        auto remaining = size;
        auto cursor = address;
        while (remaining != 0)
        {
            auto byteCount = remaining;
            for (const auto& binding : m_bindings)
            {
                const auto& range = binding.definition.targetRange;
                if (range.Contains(cursor))
                    byteCount = (std::min)(byteCount, range.size - (cursor - range.address));
                else if (range.address > cursor)
                    byteCount = (std::min)(byteCount, range.address - cursor);
            }

            const auto source = ResolveReadSource(cursor, 0, false, false);
            if (source && source.Value().kind == EReadSourceKind::PROVIDER)
                InvalidateCachedProviderMemory(*source.Value().provider, source.Value().providerAddress, byteCount);

            cursor += byteCount;
            remaining -= byteCount;
        }
    }

    void MemorySpace::FlushProviderData()
    {
        m_providerPages.clear();
    }

    bool MemorySpace::RetainExecutablePatches(std::uint64_t address, std::uint64_t size)
    {
        auto transientData = false;
        for (auto& [patchAddress, patch] : m_patches)
        {
            if (patchAddress < address || patchAddress - address >= size || IsInvocationLocalData(patchAddress, 1))
                continue;

            if (patch.m_codePublication)
                patch.m_persistent = true;
            else if (!patch.m_persistent)
                transientData = true;
        }
        return transientData;
    }

    bool MemorySpace::IsInvocationLocalData(std::uint64_t address, std::uint64_t size) const
    {
        for (const auto& range : m_localRanges)
        {
            if (!Api::HasPermission(range.permissions, Api::EMemoryPermission::EXECUTE) && range.range.Contains(address, size))
                return true;
        }
        return false;
    }

    bool MemorySpace::IsInvocationLocalPage(std::uint64_t address, bool includeExecutableRanges) const
    {
        const auto page = Api::AddressRange(address, Api::MemoryPageSize);
        for (const auto& range : m_localRanges)
        {
            if (!includeExecutableRanges && Api::HasPermission(range.permissions, Api::EMemoryPermission::EXECUTE))
                continue;

            if (range.range.Overlaps(page))
                return true;
        }
        return false;
    }

    void MemorySpace::Reset()
    {
        for (auto patch = m_patches.begin(); patch != m_patches.end();)
        {
            if (patch->second.m_persistent)
            {
                patch->second.value = patch->second.m_originalValue;
                patch->second.m_fromPreviousInvocation = true;
                patch->second.m_changedAfterRestart = false;
                ++patch;
            }
            else
                patch = m_patches.erase(patch);
        }
        for (RuntimeBinding& binding : m_bindings)
        {
            binding.replacementBytes = binding.definition.replacementBytes;
            binding.localBytes.clear();
            for (const Api::SparseMemoryByte& byte : binding.definition.sparseBytes)
                binding.localBytes.emplace(byte.offset, byte.value);
        }
        for (LocalRange& localRange : m_localRanges)
            std::fill(localRange.bytes.begin(), localRange.bytes.end(), std::byte());
    }

    Api::Result<void> MemorySpace::ValidateRange(std::uint64_t address, std::uint64_t size) const
    {
        if (size == 0)
            return Api::Result<void>::Success();

        if (address > (std::numeric_limits<std::uint64_t>::max)() - (size - 1))
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "Memory range overflows guest address space", address));
        }

        return Api::Result<void>::Success();
    }

    Api::Result<Api::EMemoryPermission> MemorySpace::ResolvePermissions(
        std::uint64_t address,
        std::size_t bindingIndex,
        bool includePatches,
        bool includeLocalRanges) const
    {
        if (includePatches && m_patches.contains(address))
            return ResolvePermissions(address, 0, false, true);

        if (includeLocalRanges)
        {
            if (const LocalRange* localRange = FindLocalRange(address))
                return Api::Result<Api::EMemoryPermission>::Success(localRange->permissions);
        }

        for (std::size_t currentBindingIndex = bindingIndex; currentBindingIndex < m_bindings.size(); ++currentBindingIndex)
        {
            const RuntimeBinding& binding = m_bindings[currentBindingIndex];
            if (!binding.definition.targetRange.Contains(address))
                continue;

            const std::uint64_t offset = address - binding.definition.targetRange.address;
            Api::Result<Api::EMemoryPermission> permissionResult = Api::Result<Api::EMemoryPermission>::Failure(
                Api::MakeError(Api::EErrorCode::MEMORY_UNAVAILABLE, "The memory binding has no permission source", address));
            if (binding.definition.permissionOverride.has_value())
            {
                permissionResult = Api::Result<Api::EMemoryPermission>::Success(*binding.definition.permissionOverride);
            }
            else if (binding.definition.kind == Api::EMemoryBindingKind::ALIAS)
            {
                permissionResult = QueryProviderPermissions(*binding.definition.aliasProvider, binding.definition.aliasAddress + offset);
            }
            else
            {
                permissionResult = ResolvePermissions(address, currentBindingIndex + 1, false, false);
            }

            if (!permissionResult)
                return permissionResult;

            Api::EMemoryPermission permissions = permissionResult.Value();
            if (binding.definition.writeMode == Api::EMirrorWriteMode::LOCAL_ONLY)
                permissions = AddPermission(permissions, Api::EMemoryPermission::WRITE);
            else if (binding.definition.writeMode == Api::EMirrorWriteMode::DENY)
                permissions = RemovePermission(permissions, Api::EMemoryPermission::WRITE);

            return Api::Result<Api::EMemoryPermission>::Success(permissions);
        }

        return QueryProviderPermissions(*m_baseProvider, address);
    }

    Api::Result<Api::EMemoryPermission> MemorySpace::QueryProviderPermissions(const Spi::IMemoryProvider& provider, std::uint64_t address) const
    {
        const Api::Result<Api::MemoryRegion> regionResult = provider.QueryRegion(address);
        if (!regionResult)
            return Api::Result<Api::EMemoryPermission>::Failure(regionResult.Failure());

        const Api::MemoryRegion& region = regionResult.Value();
        if (!region.range.Contains(address))
        {
            return Api::Result<Api::EMemoryPermission>::Failure(
                Api::MakeError(Api::EErrorCode::MEMORY_UNAVAILABLE, "A memory provider returned a region that excludes the queried address", address));
        }

        return Api::Result<Api::EMemoryPermission>::Success(region.permissions);
    }

    Api::Result<MemorySpace::ReadSource> MemorySpace::ResolveReadSource(
        std::uint64_t address,
        std::size_t bindingIndex,
        bool includeHigherLayers,
        bool includeBindingWrites) const
    {
        if (includeHigherLayers)
        {
            const auto patch = m_patches.find(address);
            if (patch != m_patches.end())
            {
                auto source = ReadSource();
                source.kind = EReadSourceKind::PATCH;
                source.patch = &patch->second;
                return Api::Result<ReadSource>::Success(source);
            }

            if (const LocalRange* localRange = FindLocalRange(address))
            {
                auto source = ReadSource();
                source.kind = EReadSourceKind::LOCAL_RANGE;
                source.localRange = localRange;
                source.sourceOffset = address - localRange->range.address;
                return Api::Result<ReadSource>::Success(source);
            }
        }

        for (std::size_t currentBindingIndex = bindingIndex; currentBindingIndex < m_bindings.size(); ++currentBindingIndex)
        {
            const RuntimeBinding& binding = m_bindings[currentBindingIndex];
            if (!binding.definition.targetRange.Contains(address))
                continue;

            const std::uint64_t offset = address - binding.definition.targetRange.address;
            if (binding.definition.kind == Api::EMemoryBindingKind::REPLACEMENT)
            {
                auto source = ReadSource();
                source.kind = EReadSourceKind::REPLACEMENT;
                source.binding = &binding;
                source.sourceOffset = offset;
                return Api::Result<ReadSource>::Success(source);
            }

            if (includeBindingWrites)
            {
                if (const auto localByte = binding.localBytes.find(offset); localByte != binding.localBytes.end())
                {
                    auto source = ReadSource();
                    source.kind = EReadSourceKind::BINDING_LOCAL;
                    source.binding = &binding;
                    source.sourceOffset = offset;
                    return Api::Result<ReadSource>::Success(source);
                }
            }

            if (binding.definition.kind == Api::EMemoryBindingKind::ALIAS)
            {
                auto source = ReadSource();
                source.kind = EReadSourceKind::PROVIDER;
                source.provider = binding.definition.aliasProvider.get();
                source.providerAddress = binding.definition.aliasAddress + offset;
                return Api::Result<ReadSource>::Success(source);
            }

            return ResolveReadSource(address, currentBindingIndex + 1, false, includeBindingWrites);
        }

        auto source = ReadSource();
        source.kind = EReadSourceKind::PROVIDER;
        source.provider = m_baseProvider.get();
        source.providerAddress = address;
        return Api::Result<ReadSource>::Success(source);
    }

    Api::Result<MemorySpace::WriteTarget> MemorySpace::ResolveGuestWriteTarget(
        std::uint64_t address,
        std::size_t bindingIndex,
        bool includePatch,
        bool includeLocalRange)
    {
        if (includePatch)
        {
            const auto patch = m_patches.find(address);
            if (patch != m_patches.end())
            {
                if (patch->second.writeMode == Api::EMirrorWriteMode::LOCAL_ONLY)
                {
                    auto target = WriteTarget();
                    target.kind = EWriteTargetKind::PATCH;
                    target.patch = &patch->second;
                    return Api::Result<WriteTarget>::Success(target);
                }

                const Api::Result<WriteTarget> forwardTargetResult = ResolveGuestWriteTarget(address, 0, false, true);
                if (!forwardTargetResult)
                    return forwardTargetResult;

                WriteTarget target = forwardTargetResult.Value();
                target.patchAfterForward = &patch->second;
                return Api::Result<WriteTarget>::Success(target);
            }

        }

        if (includeLocalRange)
        {
            if (LocalRange* localRange = FindLocalRange(address))
            {
                auto target = WriteTarget();
                target.kind = EWriteTargetKind::LOCAL_RANGE;
                target.localRange = localRange;
                target.sourceOffset = address - localRange->range.address;
                return Api::Result<WriteTarget>::Success(target);
            }
        }

        for (std::size_t currentBindingIndex = bindingIndex; currentBindingIndex < m_bindings.size(); ++currentBindingIndex)
        {
            RuntimeBinding& binding = m_bindings[currentBindingIndex];
            if (!binding.definition.targetRange.Contains(address))
                continue;

            if (binding.definition.writeMode == Api::EMirrorWriteMode::DENY)
            {
                return Api::Result<WriteTarget>::Failure(
                    Api::MakeError(Api::EErrorCode::MEMORY_DENIED, "A memory mirror denied a guest write", address));
            }

            const std::uint64_t offset = address - binding.definition.targetRange.address;
            if (binding.definition.writeMode == Api::EMirrorWriteMode::LOCAL_ONLY)
            {
                auto target = WriteTarget();
                target.kind = EWriteTargetKind::BINDING_LOCAL;
                target.binding = &binding;
                target.sourceOffset = offset;
                return Api::Result<WriteTarget>::Success(target);
            }

            if (binding.definition.kind == Api::EMemoryBindingKind::ALIAS)
            {
                auto target = WriteTarget();
                target.kind = EWriteTargetKind::PROVIDER;
                target.provider = binding.definition.aliasProvider.get();
                target.providerAddress = binding.definition.aliasAddress + offset;
                return Api::Result<WriteTarget>::Success(target);
            }

            return ResolveGuestWriteTarget(address, currentBindingIndex + 1, false, false);
        }

        auto target = WriteTarget();
        target.kind = EWriteTargetKind::PROVIDER;
        target.provider = m_baseProvider.get();
        target.providerAddress = address;
        return Api::Result<WriteTarget>::Success(target);
    }

    Api::Result<MemorySpace::WriteTarget> MemorySpace::ResolveDirectForwardTarget(std::uint64_t address, std::size_t bindingIndex)
    {
        if (bindingIndex == 0)
        {
            if (LocalRange* localRange = FindLocalRange(address))
            {
                auto target = WriteTarget();
                target.kind = EWriteTargetKind::LOCAL_RANGE;
                target.localRange = localRange;
                target.sourceOffset = address - localRange->range.address;
                return Api::Result<WriteTarget>::Success(target);
            }
        }

        for (std::size_t currentBindingIndex = bindingIndex; currentBindingIndex < m_bindings.size(); ++currentBindingIndex)
        {
            RuntimeBinding& binding = m_bindings[currentBindingIndex];
            if (!binding.definition.targetRange.Contains(address))
                continue;

            if (binding.definition.writeMode == Api::EMirrorWriteMode::DENY)
            {
                return Api::Result<WriteTarget>::Failure(
                    Api::MakeError(Api::EErrorCode::MEMORY_DENIED, "A memory mirror denied a forwarded write", address));
            }

            const std::uint64_t offset = address - binding.definition.targetRange.address;
            if (binding.definition.kind == Api::EMemoryBindingKind::ALIAS)
            {
                auto target = WriteTarget();
                target.kind = EWriteTargetKind::PROVIDER;
                target.provider = binding.definition.aliasProvider.get();
                target.providerAddress = binding.definition.aliasAddress + offset;
                return Api::Result<WriteTarget>::Success(target);
            }

            return ResolveDirectForwardTarget(address, currentBindingIndex + 1);
        }

        auto target = WriteTarget();
        target.kind = EWriteTargetKind::PROVIDER;
        target.provider = m_baseProvider.get();
        target.providerAddress = address;
        return Api::Result<WriteTarget>::Success(target);
    }

    Api::Result<void> MemorySpace::CheckForwardTargetAccess(const WriteTarget& target) const
    {
        if (target.kind == EWriteTargetKind::LOCAL_RANGE)
        {
            if (Api::HasPermission(target.localRange->permissions, Api::EMemoryPermission::WRITE))
                return Api::Result<void>::Success();

            return Api::Result<void>::Failure(
                Api::MakeError(Api::EErrorCode::MEMORY_DENIED, "The invocation-local range denied the forwarded write"));
        }

        if (target.kind != EWriteTargetKind::PROVIDER)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::EErrorCode::INVALID_STATE, "A direct forwarded write has no forward target"));
        }

        const Api::Result<Api::EMemoryPermission> permissionResult = QueryProviderPermissions(*target.provider, target.providerAddress);
        if (!permissionResult)
            return Api::Result<void>::Failure(permissionResult.Failure());

        if (!Api::HasPermission(permissionResult.Value(), Api::EMemoryPermission::WRITE))
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::EErrorCode::MEMORY_DENIED, "The memory provider denied the forwarded write", target.providerAddress));
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::WriteProviderTargets(std::span<const std::byte> source, const std::vector<WriteTarget>& targets)
    {
        std::size_t byteIndex = 0;
        while (byteIndex < targets.size())
        {
            if (targets[byteIndex].kind != EWriteTargetKind::PROVIDER)
            {
                ++byteIndex;
                continue;
            }

            std::size_t byteCount = 1;
            while (byteIndex + byteCount < targets.size() &&
                IsContiguousProviderTarget(targets[byteIndex + byteCount - 1], targets[byteIndex + byteCount]))
            {
                ++byteCount;
            }

            const WriteTarget& target = targets[byteIndex];
            const Api::Result<void> writeResult = target.provider->WriteMemory(
                target.providerAddress,
                source.subspan(byteIndex, byteCount));
            if (!writeResult)
                return writeResult;

            UpdateCachedProviderMemory(*target.provider, target.providerAddress, source.subspan(byteIndex, byteCount));
            byteIndex += byteCount;
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::CommitLocalTargets(std::span<const std::byte> source, const std::vector<WriteTarget>& targets)
    {
        for (std::size_t byteIndex = 0; byteIndex < targets.size(); ++byteIndex)
        {
            const Api::Result<void> storeResult = StoreWriteTarget(targets[byteIndex], source[byteIndex]);
            if (!storeResult)
                return storeResult;
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::StoreBindingByte(RuntimeBinding& binding, std::uint64_t offset, std::byte value)
    {
        if (binding.definition.kind == Api::EMemoryBindingKind::REPLACEMENT)
        {
            if (offset >= binding.replacementBytes.size())
            {
                return Api::Result<void>::Failure(
                    Api::MakeError(Api::EErrorCode::MEMORY_WRITE_FAILED, "A replacement binding write is outside its replacement bytes"));
            }

            binding.replacementBytes[static_cast<std::size_t>(offset)] = value;
            return Api::Result<void>::Success();
        }

        binding.localBytes[offset] = value;
        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::StoreWriteTarget(const WriteTarget& target, std::byte value)
    {
        if (target.kind == EWriteTargetKind::PATCH)
        {
            target.patch->value = value;
            target.patch->m_changedAfterRestart = true;
        }
        else if (target.kind == EWriteTargetKind::LOCAL_RANGE)
            target.localRange->bytes[static_cast<std::size_t>(target.sourceOffset)] = value;
        else if (target.kind == EWriteTargetKind::BINDING_LOCAL)
        {
            const Api::Result<void> bindingResult = StoreBindingByte(*target.binding, target.sourceOffset, value);
            if (!bindingResult)
                return bindingResult;
        }

        if (target.patchAfterForward)
        {
            target.patchAfterForward->value = value;
            target.patchAfterForward->m_changedAfterRestart = true;
            if (target.kind == EWriteTargetKind::PROVIDER)
                target.patchAfterForward->m_originalValue = value;
        }

        return Api::Result<void>::Success();
    }

    Api::Result<std::byte> MemorySpace::ReadSourceByte(const ReadSource& source) const
    {
        if (source.kind == EReadSourceKind::PATCH)
            return Api::Result<std::byte>::Success(source.patch->value);

        if (source.kind == EReadSourceKind::LOCAL_RANGE)
        {
            return Api::Result<std::byte>::Success(
                source.localRange->bytes[static_cast<std::size_t>(source.sourceOffset)]);
        }

        if (source.kind == EReadSourceKind::REPLACEMENT)
        {
            return Api::Result<std::byte>::Success(
                source.binding->replacementBytes[static_cast<std::size_t>(source.sourceOffset)]);
        }

        if (source.kind == EReadSourceKind::BINDING_LOCAL)
        {
            const auto localByte = source.binding->localBytes.find(source.sourceOffset);
            if (localByte == source.binding->localBytes.end())
            {
                return Api::Result<std::byte>::Failure(
                    Api::MakeError(Api::EErrorCode::MEMORY_READ_FAILED, "A memory binding lost its local byte"));
            }

            return Api::Result<std::byte>::Success(localByte->second);
        }

        std::array<std::byte, 1> value = { };
        const Api::Result<void> readResult = ReadProviderMemory(*source.provider, source.providerAddress, value);
        if (!readResult)
            return Api::Result<std::byte>::Failure(readResult.Failure());

        return Api::Result<std::byte>::Success(value[0]);
    }

    bool MemorySpace::IsContiguousReadSource(const ReadSource& left, const ReadSource& right) const
    {
        if (left.kind != right.kind)
            return false;

        if (left.kind == EReadSourceKind::PATCH)
            return left.patch == right.patch;

        if (left.kind == EReadSourceKind::LOCAL_RANGE)
        {
            return left.localRange == right.localRange &&
                left.sourceOffset != (std::numeric_limits<std::uint64_t>::max)() &&
                right.sourceOffset == left.sourceOffset + 1;
        }

        if (left.kind == EReadSourceKind::REPLACEMENT || left.kind == EReadSourceKind::BINDING_LOCAL)
        {
            return left.binding == right.binding &&
                left.sourceOffset != (std::numeric_limits<std::uint64_t>::max)() &&
                right.sourceOffset == left.sourceOffset + 1;
        }

        return left.provider == right.provider &&
            left.providerAddress != (std::numeric_limits<std::uint64_t>::max)() &&
            right.providerAddress == left.providerAddress + 1;
    }

    bool MemorySpace::IsContiguousProviderTarget(const WriteTarget& left, const WriteTarget& right) const
    {
        return left.kind == EWriteTargetKind::PROVIDER &&
            right.kind == EWriteTargetKind::PROVIDER &&
            left.provider == right.provider &&
            left.providerAddress != (std::numeric_limits<std::uint64_t>::max)() &&
            right.providerAddress == left.providerAddress + 1;
    }

    MemorySpace::LocalRange* MemorySpace::FindLocalRange(std::uint64_t address)
    {
        for (LocalRange& localRange : m_localRanges)
        {
            if (localRange.range.Contains(address))
                return &localRange;
        }

        return nullptr;
    }

    const MemorySpace::LocalRange* MemorySpace::FindLocalRange(std::uint64_t address) const
    {
        for (const LocalRange& localRange : m_localRanges)
        {
            if (localRange.range.Contains(address))
                return &localRange;
        }

        return nullptr;
    }

    Api::EMemoryPermission MemorySpace::RequiredPermission(Api::EMemoryAccessType accessType)
    {
        if (accessType == Api::EMemoryAccessType::FETCH)
            return Api::EMemoryPermission::EXECUTE;

        if (accessType == Api::EMemoryAccessType::READ)
            return Api::EMemoryPermission::READ;

        return Api::EMemoryPermission::WRITE;
    }

    Api::EMemoryPermission MemorySpace::AddPermission(Api::EMemoryPermission permissions, Api::EMemoryPermission permission)
    {
        return permissions | permission;
    }

    Api::EMemoryPermission MemorySpace::RemovePermission(Api::EMemoryPermission permissions, Api::EMemoryPermission permission)
    {
        const std::uint8_t value = static_cast<std::uint8_t>(permissions);
        const std::uint8_t removedValue = static_cast<std::uint8_t>(permission);
        return static_cast<Api::EMemoryPermission>(value & ~removedValue);
    }
}
