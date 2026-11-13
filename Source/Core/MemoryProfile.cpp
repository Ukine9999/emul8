#include <Emul8/Api/Memory/MemoryProfile.h>

#include <algorithm>
#include <limits>
#include <unordered_set>
#include <utility>

namespace Emul8::Api
{
    const std::vector<MemoryProfileBinding>& MemoryProfile::GetBindings() const
    {
        return m_bindings;
    }

    MemoryProfile::MemoryProfile(std::vector<MemoryProfileBinding> bindings)
        : m_bindings(std::move(bindings))
    {
    }

    Result<void> MemoryProfileBuilder::AddReplacement(
        std::uint32_t priority,
        std::uint64_t address,
        std::vector<std::byte> bytes,
        EMirrorWriteMode writeMode,
        std::optional<EMemoryPermission> permissionOverride)
    {
        if (bytes.empty())
            return Result<void>::Failure(MakeError(EErrorCode::INVALID_ARGUMENT, "A replacement range requires bytes", address));

        auto targetRange = AddressRange(address, static_cast<std::uint64_t>(bytes.size()));
        if (!targetRange.IsValid())
            return Result<void>::Failure(MakeError(EErrorCode::INVALID_ARGUMENT, "Replacement range overflows guest address space", address));

        auto binding = MemoryProfileBinding();
        binding.kind = EMemoryBindingKind::REPLACEMENT;
        binding.targetRange = targetRange;
        binding.priority = priority;
        binding.writeMode = writeMode;
        binding.permissionOverride = permissionOverride;
        binding.replacementBytes = std::move(bytes);
        m_bindings.push_back(std::move(binding));
        return Result<void>::Success();
    }

    Result<void> MemoryProfileBuilder::AddSparseOverlay(
        std::uint32_t priority,
        AddressRange targetRange,
        std::vector<SparseMemoryByte> bytes,
        EMirrorWriteMode writeMode,
        std::optional<EMemoryPermission> permissionOverride)
    {
        if (!targetRange.IsValid())
            return Result<void>::Failure(MakeError(EErrorCode::INVALID_ARGUMENT, "Sparse overlay range is invalid", targetRange.address));

        std::unordered_set<std::uint64_t> offsets;
        for (const SparseMemoryByte& byte : bytes)
        {
            if (byte.offset >= targetRange.size)
                return Result<void>::Failure(MakeError(EErrorCode::INVALID_ARGUMENT, "Sparse overlay byte is outside its range", targetRange.address));

            if (!offsets.insert(byte.offset).second)
                return Result<void>::Failure(MakeError(EErrorCode::INVALID_ARGUMENT, "Sparse overlay contains a duplicate byte offset", targetRange.address));
        }

        auto binding = MemoryProfileBinding();
        binding.kind = EMemoryBindingKind::SPARSE_OVERLAY;
        binding.targetRange = targetRange;
        binding.priority = priority;
        binding.writeMode = writeMode;
        binding.permissionOverride = permissionOverride;
        binding.sparseBytes = std::move(bytes);
        m_bindings.push_back(std::move(binding));
        return Result<void>::Success();
    }

    Result<void> MemoryProfileBuilder::AddCopyOnWrite(
        std::uint32_t priority,
        AddressRange targetRange,
        EMirrorWriteMode writeMode,
        std::optional<EMemoryPermission> permissionOverride)
    {
        if (!targetRange.IsValid())
            return Result<void>::Failure(MakeError(EErrorCode::INVALID_ARGUMENT, "Copy-on-write range is invalid", targetRange.address));

        auto binding = MemoryProfileBinding();
        binding.kind = EMemoryBindingKind::COPY_ON_WRITE;
        binding.targetRange = targetRange;
        binding.priority = priority;
        binding.writeMode = writeMode;
        binding.permissionOverride = permissionOverride;
        m_bindings.push_back(std::move(binding));
        return Result<void>::Success();
    }

    Result<void> MemoryProfileBuilder::AddAlias(
        std::uint32_t priority,
        AddressRange targetRange,
        std::shared_ptr<Spi::IMemoryProvider> provider,
        std::uint64_t sourceAddress,
        EMirrorWriteMode writeMode,
        std::optional<EMemoryPermission> permissionOverride)
    {
        if (!targetRange.IsValid())
            return Result<void>::Failure(MakeError(EErrorCode::INVALID_ARGUMENT, "Alias range is invalid", targetRange.address));

        if (!provider)
            return Result<void>::Failure(MakeError(EErrorCode::MISSING_COMPONENT, "An alias range requires a memory provider", targetRange.address));

        if (sourceAddress > (std::numeric_limits<std::uint64_t>::max)() - (targetRange.size - 1))
            return Result<void>::Failure(MakeError(EErrorCode::INVALID_ARGUMENT, "Alias source range overflows guest address space", sourceAddress));

        auto binding = MemoryProfileBinding();
        binding.kind = EMemoryBindingKind::ALIAS;
        binding.targetRange = targetRange;
        binding.priority = priority;
        binding.writeMode = writeMode;
        binding.permissionOverride = permissionOverride;
        binding.aliasProvider = std::move(provider);
        binding.aliasAddress = sourceAddress;
        m_bindings.push_back(std::move(binding));
        return Result<void>::Success();
    }

    Result<MemoryProfile> MemoryProfileBuilder::Build() const
    {
        std::vector<MemoryProfileBinding> bindings = m_bindings;
        for (std::size_t bindingIndex = 0; bindingIndex < bindings.size(); ++bindingIndex)
        {
            for (std::size_t otherBindingIndex = bindingIndex + 1; otherBindingIndex < bindings.size(); ++otherBindingIndex)
            {
                const MemoryProfileBinding& binding = bindings[bindingIndex];
                const MemoryProfileBinding& otherBinding = bindings[otherBindingIndex];
                if (binding.priority == otherBinding.priority && binding.targetRange.Overlaps(otherBinding.targetRange))
                {
                    return Result<MemoryProfile>::Failure(
                        MakeError(EErrorCode::INVALID_ARGUMENT, "Equal-priority memory bindings overlap", binding.targetRange.address));
                }
            }
        }

        std::stable_sort(bindings.begin(), bindings.end(), [](const MemoryProfileBinding& left, const MemoryProfileBinding& right)
        {
            return left.priority > right.priority;
        });

        return Result<MemoryProfile>::Success(MemoryProfile(std::move(bindings)));
    }
}
