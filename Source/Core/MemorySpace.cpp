#include "MemorySpace.h"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

namespace Emul8::Core
{
    MemorySpace::MemorySpace(std::shared_ptr<Spi::IMemoryProvider> baseProvider, std::shared_ptr<const Api::MemoryProfile> memoryProfile)
        : m_baseProvider(std::move(baseProvider))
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

    Api::Result<void> MemorySpace::AddLocalRange(Api::AddressRange range, Api::MemoryPermission permissions)
    {
        if (!range.IsValid())
            return Api::Result<void>::Failure(Api::MakeError(Api::ErrorCode::InvalidArgument, "Invocation-local range is invalid", range.address));

        if (permissions == Api::MemoryPermission::None)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::ErrorCode::InvalidArgument, "Invocation-local range requires a permission", range.address));
        }

        for (const LocalRange& localRange : m_localRanges)
        {
            if (localRange.range.Overlaps(range))
            {
                return Api::Result<void>::Failure(
                    Api::MakeError(Api::ErrorCode::InvalidArgument, "Invocation-local ranges overlap", range.address));
            }
        }

        auto localRange = LocalRange();
        localRange.range = range;
        localRange.permissions = permissions;
        localRange.bytes.resize(static_cast<std::size_t>(range.size));
        m_localRanges.push_back(std::move(localRange));
        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::CheckAccess(
        Api::GuestAddress address,
        std::uint64_t size,
        Api::MemoryAccessType accessType) const
    {
        const Api::Result<void> rangeResult = ValidateRange(address, size);
        if (!rangeResult)
            return rangeResult;

        const Api::MemoryPermission requiredPermission = RequiredPermission(accessType);
        for (std::uint64_t byteOffset = 0; byteOffset < size; ++byteOffset)
        {
            const Api::GuestAddress byteAddress = address + byteOffset;
            const Api::Result<Api::MemoryPermission> permissionResult = ResolvePermissions(byteAddress, 0, true, true);
            if (!permissionResult)
                return Api::Result<void>::Failure(permissionResult.Failure());

            if (!Api::HasPermission(permissionResult.Value(), requiredPermission))
            {
                return Api::Result<void>::Failure(
                    Api::MakeError(Api::ErrorCode::MemoryDenied, "The effective memory view denied the requested access", byteAddress));
            }
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::ReadMemory(Api::GuestAddress address, std::span<Api::Byte> destination) const
    {
        const Api::Result<void> rangeResult = ValidateRange(address, destination.size());
        if (!rangeResult)
            return rangeResult;

        const Api::Result<void> accessResult = CheckAccess(address, destination.size(), Api::MemoryAccessType::Read);
        if (!accessResult)
            return accessResult;

        std::size_t byteIndex = 0;
        while (byteIndex < destination.size())
        {
            const Api::GuestAddress byteAddress = address + byteIndex;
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

            if (source.kind == ReadSourceKind::Provider)
            {
                const Api::Result<void> readResult = source.provider->ReadMemory(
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
                    const Api::Result<Api::Byte> byteResult = ReadSourceByte(byteSource);
                    if (!byteResult)
                        return Api::Result<void>::Failure(byteResult.Failure());

                    destination[byteIndex + sourceByteIndex] = byteResult.Value();
                }
            }

            byteIndex += byteCount;
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::ReadBestEffort(Api::GuestAddress address, std::span<Api::Byte> destination) const
    {
        const Api::Result<void> rangeResult = ValidateRange(address, destination.size());
        if (!rangeResult)
            return rangeResult;

        std::fill(destination.begin(), destination.end(), Api::Byte());
        for (std::size_t byteIndex = 0; byteIndex < destination.size(); ++byteIndex)
        {
            const Api::GuestAddress byteAddress = address + byteIndex;
            const Api::Result<void> accessResult = CheckAccess(byteAddress, 1, Api::MemoryAccessType::Read);
            if (!accessResult)
                continue;

            const Api::Result<ReadSource> sourceResult = ResolveReadSource(byteAddress, 0, true);
            if (!sourceResult)
                continue;

            const Api::Result<Api::Byte> byteResult = ReadSourceByte(sourceResult.Value());
            if (byteResult)
                destination[byteIndex] = byteResult.Value();
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::WriteGuestMemory(Api::GuestAddress address, std::span<const Api::Byte> source)
    {
        const Api::Result<void> rangeResult = ValidateRange(address, source.size());
        if (!rangeResult)
            return rangeResult;

        const Api::Result<void> accessResult = CheckAccess(address, source.size(), Api::MemoryAccessType::Write);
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

    Api::Result<void> MemorySpace::WriteMemory(
        Api::GuestAddress address,
        std::span<const Api::Byte> source,
        Api::MirrorWriteMode writeMode)
    {
        const Api::Result<void> rangeResult = ValidateRange(address, source.size());
        if (!rangeResult)
            return rangeResult;

        if (writeMode == Api::MirrorWriteMode::Deny)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::ErrorCode::MemoryDenied, "The requested memory write was denied", address));
        }

        if (writeMode == Api::MirrorWriteMode::LocalOnly)
            return PatchMemory(address, source, Api::MirrorWriteMode::LocalOnly);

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
        Api::GuestAddress address,
        std::span<const Api::Byte> source,
        Api::MirrorWriteMode writeMode)
    {
        const Api::Result<void> rangeResult = ValidateRange(address, source.size());
        if (!rangeResult)
            return rangeResult;

        if (writeMode == Api::MirrorWriteMode::Deny)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::ErrorCode::MemoryDenied, "The requested memory patch was denied", address));
        }

        const Api::Result<void> readAccessResult = CheckAccess(address, source.size(), Api::MemoryAccessType::Read);
        if (!readAccessResult)
            return readAccessResult;

        if (writeMode == Api::MirrorWriteMode::Forward)
        {
            const Api::Result<void> forwardResult = WriteMemory(address, source, Api::MirrorWriteMode::Forward);
            if (!forwardResult)
                return forwardResult;
        }

        for (std::size_t byteIndex = 0; byteIndex < source.size(); ++byteIndex)
            m_patches[address + byteIndex] = PatchByte(source[byteIndex], writeMode);

        return Api::Result<void>::Success();
    }

    Api::Result<Api::MemoryRegion> MemorySpace::QueryRegion(Api::GuestAddress address) const
    {
        const Api::Result<Api::MemoryPermission> permissionResult = ResolvePermissions(address, 0, true, true);
        if (!permissionResult)
            return Api::Result<Api::MemoryRegion>::Failure(permissionResult.Failure());

        return Api::Result<Api::MemoryRegion>::Success(
            Api::MemoryRegion(Api::AddressRange(address, 1), permissionResult.Value()));
    }

    Api::Result<void> MemorySpace::ValidateRange(Api::GuestAddress address, std::uint64_t size) const
    {
        if (size == 0)
            return Api::Result<void>::Success();

        if (address > std::numeric_limits<Api::GuestAddress>::max() - (size - 1))
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::ErrorCode::InvalidArgument, "Memory range overflows guest address space", address));
        }

        return Api::Result<void>::Success();
    }

    Api::Result<Api::MemoryPermission> MemorySpace::ResolvePermissions(
        Api::GuestAddress address,
        std::size_t bindingIndex,
        bool includePatches,
        bool includeLocalRanges) const
    {
        if (includePatches && m_patches.contains(address))
            return ResolvePermissions(address, 0, false, true);

        if (includeLocalRanges)
        {
            if (const LocalRange* localRange = FindLocalRange(address))
                return Api::Result<Api::MemoryPermission>::Success(localRange->permissions);
        }

        for (std::size_t currentBindingIndex = bindingIndex; currentBindingIndex < m_bindings.size(); ++currentBindingIndex)
        {
            const RuntimeBinding& binding = m_bindings[currentBindingIndex];
            if (!binding.definition.targetRange.Contains(address))
                continue;

            const std::uint64_t offset = address - binding.definition.targetRange.address;
            Api::Result<Api::MemoryPermission> permissionResult = Api::Result<Api::MemoryPermission>::Failure(
                Api::MakeError(Api::ErrorCode::MemoryUnavailable, "The memory binding has no permission source", address));
            if (binding.definition.permissionOverride.has_value())
            {
                permissionResult = Api::Result<Api::MemoryPermission>::Success(*binding.definition.permissionOverride);
            }
            else if (binding.definition.kind == Api::MemoryBindingKind::Alias)
            {
                permissionResult = QueryProviderPermissions(*binding.definition.aliasProvider, binding.definition.aliasAddress + offset);
            }
            else
            {
                permissionResult = ResolvePermissions(address, currentBindingIndex + 1, false, false);
            }

            if (!permissionResult)
                return permissionResult;

            Api::MemoryPermission permissions = permissionResult.Value();
            if (binding.definition.writeMode == Api::MirrorWriteMode::LocalOnly)
                permissions = AddPermission(permissions, Api::MemoryPermission::Write);
            else if (binding.definition.writeMode == Api::MirrorWriteMode::Deny)
                permissions = RemovePermission(permissions, Api::MemoryPermission::Write);

            return Api::Result<Api::MemoryPermission>::Success(permissions);
        }

        return QueryProviderPermissions(*m_baseProvider, address);
    }

    Api::Result<Api::MemoryPermission> MemorySpace::QueryProviderPermissions(
        const Spi::IMemoryProvider& provider,
        Api::GuestAddress address) const
    {
        const Api::Result<Api::MemoryRegion> regionResult = provider.QueryRegion(address);
        if (!regionResult)
            return Api::Result<Api::MemoryPermission>::Failure(regionResult.Failure());

        const Api::MemoryRegion& region = regionResult.Value();
        if (!region.range.Contains(address))
        {
            return Api::Result<Api::MemoryPermission>::Failure(
                Api::MakeError(Api::ErrorCode::MemoryUnavailable, "A memory provider returned a region that excludes the queried address", address));
        }

        return Api::Result<Api::MemoryPermission>::Success(region.permissions);
    }

    Api::Result<MemorySpace::ReadSource> MemorySpace::ResolveReadSource(
        Api::GuestAddress address,
        std::size_t bindingIndex,
        bool includeHigherLayers) const
    {
        if (includeHigherLayers)
        {
            const auto patch = m_patches.find(address);
            if (patch != m_patches.end())
            {
                auto source = ReadSource();
                source.kind = ReadSourceKind::Patch;
                source.patch = &patch->second;
                return Api::Result<ReadSource>::Success(source);
            }

            if (const LocalRange* localRange = FindLocalRange(address))
            {
                auto source = ReadSource();
                source.kind = ReadSourceKind::LocalRange;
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
            if (binding.definition.kind == Api::MemoryBindingKind::Replacement)
            {
                auto source = ReadSource();
                source.kind = ReadSourceKind::Replacement;
                source.binding = &binding;
                source.sourceOffset = offset;
                return Api::Result<ReadSource>::Success(source);
            }

            if (const auto localByte = binding.localBytes.find(offset); localByte != binding.localBytes.end())
            {
                auto source = ReadSource();
                source.kind = ReadSourceKind::BindingLocal;
                source.binding = &binding;
                source.sourceOffset = offset;
                return Api::Result<ReadSource>::Success(source);
            }

            if (binding.definition.kind == Api::MemoryBindingKind::Alias)
            {
                auto source = ReadSource();
                source.kind = ReadSourceKind::Provider;
                source.provider = binding.definition.aliasProvider.get();
                source.providerAddress = binding.definition.aliasAddress + offset;
                return Api::Result<ReadSource>::Success(source);
            }

            return ResolveReadSource(address, currentBindingIndex + 1, false);
        }

        auto source = ReadSource();
        source.kind = ReadSourceKind::Provider;
        source.provider = m_baseProvider.get();
        source.providerAddress = address;
        return Api::Result<ReadSource>::Success(source);
    }

    Api::Result<MemorySpace::WriteTarget> MemorySpace::ResolveGuestWriteTarget(
        Api::GuestAddress address,
        std::size_t bindingIndex,
        bool includePatch,
        bool includeLocalRange)
    {
        if (includePatch)
        {
            const auto patch = m_patches.find(address);
            if (patch != m_patches.end())
            {
                if (patch->second.writeMode == Api::MirrorWriteMode::LocalOnly)
                {
                    auto target = WriteTarget();
                    target.kind = WriteTargetKind::Patch;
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
                target.kind = WriteTargetKind::LocalRange;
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

            if (binding.definition.writeMode == Api::MirrorWriteMode::Deny)
            {
                return Api::Result<WriteTarget>::Failure(
                    Api::MakeError(Api::ErrorCode::MemoryDenied, "A memory mirror denied a guest write", address));
            }

            const std::uint64_t offset = address - binding.definition.targetRange.address;
            if (binding.definition.writeMode == Api::MirrorWriteMode::LocalOnly)
            {
                auto target = WriteTarget();
                target.kind = WriteTargetKind::BindingLocal;
                target.binding = &binding;
                target.sourceOffset = offset;
                return Api::Result<WriteTarget>::Success(target);
            }

            if (binding.definition.kind == Api::MemoryBindingKind::Alias)
            {
                auto target = WriteTarget();
                target.kind = WriteTargetKind::Provider;
                target.provider = binding.definition.aliasProvider.get();
                target.providerAddress = binding.definition.aliasAddress + offset;
                return Api::Result<WriteTarget>::Success(target);
            }

            return ResolveGuestWriteTarget(address, currentBindingIndex + 1, false, false);
        }

        auto target = WriteTarget();
        target.kind = WriteTargetKind::Provider;
        target.provider = m_baseProvider.get();
        target.providerAddress = address;
        return Api::Result<WriteTarget>::Success(target);
    }

    Api::Result<MemorySpace::WriteTarget> MemorySpace::ResolveDirectForwardTarget(
        Api::GuestAddress address,
        std::size_t bindingIndex)
    {
        if (bindingIndex == 0)
        {
            if (LocalRange* localRange = FindLocalRange(address))
            {
                auto target = WriteTarget();
                target.kind = WriteTargetKind::LocalRange;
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

            if (binding.definition.writeMode == Api::MirrorWriteMode::Deny)
            {
                return Api::Result<WriteTarget>::Failure(
                    Api::MakeError(Api::ErrorCode::MemoryDenied, "A memory mirror denied a forwarded write", address));
            }

            const std::uint64_t offset = address - binding.definition.targetRange.address;
            if (binding.definition.kind == Api::MemoryBindingKind::Alias)
            {
                auto target = WriteTarget();
                target.kind = WriteTargetKind::Provider;
                target.provider = binding.definition.aliasProvider.get();
                target.providerAddress = binding.definition.aliasAddress + offset;
                return Api::Result<WriteTarget>::Success(target);
            }

            return ResolveDirectForwardTarget(address, currentBindingIndex + 1);
        }

        auto target = WriteTarget();
        target.kind = WriteTargetKind::Provider;
        target.provider = m_baseProvider.get();
        target.providerAddress = address;
        return Api::Result<WriteTarget>::Success(target);
    }

    Api::Result<void> MemorySpace::CheckForwardTargetAccess(const WriteTarget& target) const
    {
        if (target.kind == WriteTargetKind::LocalRange)
        {
            if (Api::HasPermission(target.localRange->permissions, Api::MemoryPermission::Write))
                return Api::Result<void>::Success();

            return Api::Result<void>::Failure(
                Api::MakeError(Api::ErrorCode::MemoryDenied, "The invocation-local range denied the forwarded write"));
        }

        if (target.kind != WriteTargetKind::Provider)
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::ErrorCode::InvalidState, "A direct forwarded write has no forward target"));
        }

        const Api::Result<Api::MemoryPermission> permissionResult = QueryProviderPermissions(*target.provider, target.providerAddress);
        if (!permissionResult)
            return Api::Result<void>::Failure(permissionResult.Failure());

        if (!Api::HasPermission(permissionResult.Value(), Api::MemoryPermission::Write))
        {
            return Api::Result<void>::Failure(
                Api::MakeError(Api::ErrorCode::MemoryDenied, "The memory provider denied the forwarded write", target.providerAddress));
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::WriteProviderTargets(
        std::span<const Api::Byte> source,
        const std::vector<WriteTarget>& targets)
    {
        std::size_t byteIndex = 0;
        while (byteIndex < targets.size())
        {
            if (targets[byteIndex].kind != WriteTargetKind::Provider)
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

            byteIndex += byteCount;
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::CommitLocalTargets(
        std::span<const Api::Byte> source,
        const std::vector<WriteTarget>& targets)
    {
        for (std::size_t byteIndex = 0; byteIndex < targets.size(); ++byteIndex)
        {
            const Api::Result<void> storeResult = StoreWriteTarget(targets[byteIndex], source[byteIndex]);
            if (!storeResult)
                return storeResult;
        }

        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::StoreBindingByte(RuntimeBinding& binding, std::uint64_t offset, Api::Byte value)
    {
        if (binding.definition.kind == Api::MemoryBindingKind::Replacement)
        {
            if (offset >= binding.replacementBytes.size())
            {
                return Api::Result<void>::Failure(
                    Api::MakeError(Api::ErrorCode::MemoryWriteFailed, "A replacement binding write is outside its replacement bytes"));
            }

            binding.replacementBytes[static_cast<std::size_t>(offset)] = value;
            return Api::Result<void>::Success();
        }

        binding.localBytes[offset] = value;
        return Api::Result<void>::Success();
    }

    Api::Result<void> MemorySpace::StoreWriteTarget(const WriteTarget& target, Api::Byte value)
    {
        if (target.kind == WriteTargetKind::Patch)
            target.patch->value = value;
        else if (target.kind == WriteTargetKind::LocalRange)
            target.localRange->bytes[static_cast<std::size_t>(target.sourceOffset)] = value;
        else if (target.kind == WriteTargetKind::BindingLocal)
        {
            const Api::Result<void> bindingResult = StoreBindingByte(*target.binding, target.sourceOffset, value);
            if (!bindingResult)
                return bindingResult;
        }

        if (target.patchAfterForward)
            target.patchAfterForward->value = value;

        return Api::Result<void>::Success();
    }

    Api::Result<Api::Byte> MemorySpace::ReadSourceByte(const ReadSource& source) const
    {
        if (source.kind == ReadSourceKind::Patch)
            return Api::Result<Api::Byte>::Success(source.patch->value);

        if (source.kind == ReadSourceKind::LocalRange)
        {
            return Api::Result<Api::Byte>::Success(
                source.localRange->bytes[static_cast<std::size_t>(source.sourceOffset)]);
        }

        if (source.kind == ReadSourceKind::Replacement)
        {
            return Api::Result<Api::Byte>::Success(
                source.binding->replacementBytes[static_cast<std::size_t>(source.sourceOffset)]);
        }

        if (source.kind == ReadSourceKind::BindingLocal)
        {
            const auto localByte = source.binding->localBytes.find(source.sourceOffset);
            if (localByte == source.binding->localBytes.end())
            {
                return Api::Result<Api::Byte>::Failure(
                    Api::MakeError(Api::ErrorCode::MemoryReadFailed, "A memory binding lost its local byte"));
            }

            return Api::Result<Api::Byte>::Success(localByte->second);
        }

        std::array<Api::Byte, 1> value = { };
        const Api::Result<void> readResult = source.provider->ReadMemory(source.providerAddress, value);
        if (!readResult)
            return Api::Result<Api::Byte>::Failure(readResult.Failure());

        return Api::Result<Api::Byte>::Success(value[0]);
    }

    bool MemorySpace::IsContiguousReadSource(const ReadSource& left, const ReadSource& right) const
    {
        if (left.kind != right.kind)
            return false;

        if (left.kind == ReadSourceKind::Patch)
            return left.patch == right.patch;

        if (left.kind == ReadSourceKind::LocalRange)
        {
            return left.localRange == right.localRange &&
                left.sourceOffset != std::numeric_limits<std::uint64_t>::max() &&
                right.sourceOffset == left.sourceOffset + 1;
        }

        if (left.kind == ReadSourceKind::Replacement || left.kind == ReadSourceKind::BindingLocal)
        {
            return left.binding == right.binding &&
                left.sourceOffset != std::numeric_limits<std::uint64_t>::max() &&
                right.sourceOffset == left.sourceOffset + 1;
        }

        return left.provider == right.provider &&
            left.providerAddress != std::numeric_limits<Api::GuestAddress>::max() &&
            right.providerAddress == left.providerAddress + 1;
    }

    bool MemorySpace::IsContiguousProviderTarget(const WriteTarget& left, const WriteTarget& right) const
    {
        return left.kind == WriteTargetKind::Provider &&
            right.kind == WriteTargetKind::Provider &&
            left.provider == right.provider &&
            left.providerAddress != std::numeric_limits<Api::GuestAddress>::max() &&
            right.providerAddress == left.providerAddress + 1;
    }

    MemorySpace::LocalRange* MemorySpace::FindLocalRange(Api::GuestAddress address)
    {
        for (LocalRange& localRange : m_localRanges)
        {
            if (localRange.range.Contains(address))
                return &localRange;
        }

        return nullptr;
    }

    const MemorySpace::LocalRange* MemorySpace::FindLocalRange(Api::GuestAddress address) const
    {
        for (const LocalRange& localRange : m_localRanges)
        {
            if (localRange.range.Contains(address))
                return &localRange;
        }

        return nullptr;
    }

    Api::MemoryPermission MemorySpace::RequiredPermission(Api::MemoryAccessType accessType)
    {
        if (accessType == Api::MemoryAccessType::Fetch)
            return Api::MemoryPermission::Execute;

        if (accessType == Api::MemoryAccessType::Read)
            return Api::MemoryPermission::Read;

        return Api::MemoryPermission::Write;
    }

    Api::MemoryPermission MemorySpace::AddPermission(Api::MemoryPermission permissions, Api::MemoryPermission permission)
    {
        return permissions | permission;
    }

    Api::MemoryPermission MemorySpace::RemovePermission(Api::MemoryPermission permissions, Api::MemoryPermission permission)
    {
        const std::uint8_t value = static_cast<std::uint8_t>(permissions);
        const std::uint8_t removedValue = static_cast<std::uint8_t>(permission);
        return static_cast<Api::MemoryPermission>(value & ~removedValue);
    }
}
