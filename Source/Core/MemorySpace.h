#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

#include <Emul8/Api/MemoryProfile.h>

namespace Emul8::Core
{
    class MemorySpace final
    {
    public:
        MemorySpace(std::shared_ptr<Spi::IMemoryProvider> baseProvider, std::shared_ptr<const Api::MemoryProfile> memoryProfile);

        [[nodiscard]] Api::Result<void> AddLocalRange(Api::AddressRange range, Api::MemoryPermission permissions);
        [[nodiscard]] Api::Result<void> CheckAccess(Api::GuestAddress address, std::uint64_t size, Api::MemoryAccessType accessType) const;
        [[nodiscard]] Api::Result<void> ReadMemory(Api::GuestAddress address, std::span<Api::Byte> destination) const;
        [[nodiscard]] Api::Result<void> ReadBestEffort(Api::GuestAddress address, std::span<Api::Byte> destination) const;
        [[nodiscard]] Api::Result<void> WriteGuestMemory(Api::GuestAddress address, std::span<const Api::Byte> source);
        [[nodiscard]] Api::Result<void> WriteMemory(Api::GuestAddress address, std::span<const Api::Byte> source, Api::MirrorWriteMode writeMode);
        [[nodiscard]] Api::Result<void> PatchMemory(Api::GuestAddress address, std::span<const Api::Byte> source, Api::MirrorWriteMode writeMode);
        [[nodiscard]] Api::Result<Api::MemoryRegion> QueryRegion(Api::GuestAddress address) const;

    private:
        struct PatchByte final
        {
            Api::Byte value = { };
            Api::MirrorWriteMode writeMode = { Api::MirrorWriteMode::LocalOnly };
        };

        struct LocalRange final
        {
            Api::AddressRange range = { };
            Api::MemoryPermission permissions = { Api::MemoryPermission::None };
            std::vector<Api::Byte> bytes = { };
        };

        struct RuntimeBinding final
        {
            Api::MemoryProfileBinding definition = { };
            std::vector<Api::Byte> replacementBytes = { };
            std::unordered_map<std::uint64_t, Api::Byte> localBytes = { };
        };

        enum class ReadSourceKind : std::uint8_t
        {
            Patch,
            LocalRange,
            Replacement,
            BindingLocal,
            Provider
        };

        struct ReadSource final
        {
            ReadSourceKind kind = { ReadSourceKind::Provider };
            const PatchByte* patch = nullptr;
            const LocalRange* localRange = nullptr;
            const RuntimeBinding* binding = nullptr;
            const Spi::IMemoryProvider* provider = nullptr;
            std::uint64_t sourceOffset = 0;
            Api::GuestAddress providerAddress = 0;
        };

        enum class WriteTargetKind : std::uint8_t
        {
            Patch,
            LocalRange,
            BindingLocal,
            Provider
        };

        struct WriteTarget final
        {
            WriteTargetKind kind = { WriteTargetKind::Provider };
            PatchByte* patch = nullptr;
            PatchByte* patchAfterForward = nullptr;
            LocalRange* localRange = nullptr;
            RuntimeBinding* binding = nullptr;
            Spi::IMemoryProvider* provider = nullptr;
            std::uint64_t sourceOffset = 0;
            Api::GuestAddress providerAddress = 0;
        };

        [[nodiscard]] Api::Result<void> ValidateRange(Api::GuestAddress address, std::uint64_t size) const;
        [[nodiscard]] Api::Result<Api::MemoryPermission> ResolvePermissions(
            Api::GuestAddress address,
            std::size_t bindingIndex,
            bool includePatches,
            bool includeLocalRanges) const;
        [[nodiscard]] Api::Result<Api::MemoryPermission> QueryProviderPermissions(const Spi::IMemoryProvider& provider, Api::GuestAddress address) const;
        [[nodiscard]] Api::Result<ReadSource> ResolveReadSource(
            Api::GuestAddress address,
            std::size_t bindingIndex,
            bool includeHigherLayers) const;
        [[nodiscard]] Api::Result<WriteTarget> ResolveGuestWriteTarget(
            Api::GuestAddress address,
            std::size_t bindingIndex,
            bool includePatch,
            bool includeLocalRange);
        [[nodiscard]] Api::Result<WriteTarget> ResolveDirectForwardTarget(Api::GuestAddress address, std::size_t bindingIndex);
        [[nodiscard]] Api::Result<void> CheckForwardTargetAccess(const WriteTarget& target) const;
        [[nodiscard]] Api::Result<void> WriteProviderTargets(
            std::span<const Api::Byte> source,
            const std::vector<WriteTarget>& targets);
        [[nodiscard]] Api::Result<void> CommitLocalTargets(
            std::span<const Api::Byte> source,
            const std::vector<WriteTarget>& targets);
        [[nodiscard]] Api::Result<void> StoreBindingByte(RuntimeBinding& binding, std::uint64_t offset, Api::Byte value);
        [[nodiscard]] Api::Result<void> StoreWriteTarget(const WriteTarget& target, Api::Byte value);
        [[nodiscard]] Api::Result<Api::Byte> ReadSourceByte(const ReadSource& source) const;
        [[nodiscard]] bool IsContiguousReadSource(const ReadSource& left, const ReadSource& right) const;
        [[nodiscard]] bool IsContiguousProviderTarget(const WriteTarget& left, const WriteTarget& right) const;
        [[nodiscard]] LocalRange* FindLocalRange(Api::GuestAddress address);
        [[nodiscard]] const LocalRange* FindLocalRange(Api::GuestAddress address) const;
        [[nodiscard]] static Api::MemoryPermission RequiredPermission(Api::MemoryAccessType accessType);
        [[nodiscard]] static Api::MemoryPermission AddPermission(Api::MemoryPermission permissions, Api::MemoryPermission permission);
        [[nodiscard]] static Api::MemoryPermission RemovePermission(Api::MemoryPermission permissions, Api::MemoryPermission permission);

        std::shared_ptr<Spi::IMemoryProvider> m_baseProvider = { };
        std::vector<RuntimeBinding> m_bindings = { };
        std::vector<LocalRange> m_localRanges = { };
        std::unordered_map<Api::GuestAddress, PatchByte> m_patches = { };
    };
}
