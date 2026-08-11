#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

#include <Emul8/Api/Memory/MemoryProfile.h>

namespace Emul8::Core
{
    class MemorySpace final
    {
    public:
        MemorySpace(std::shared_ptr<Spi::IMemoryProvider> baseProvider, std::shared_ptr<const Api::MemoryProfile> memoryProfile);

        [[nodiscard]] Api::Result<void> AddLocalRange(Api::AddressRange range, Api::EMemoryPermission permissions);
        [[nodiscard]] Api::Result<void> CheckAccess(std::uint64_t address, std::uint64_t size, Api::EMemoryAccessType accessType) const;
        [[nodiscard]] Api::Result<void> ReadMemory(std::uint64_t address, std::span<std::byte> destination) const;
        [[nodiscard]] Api::Result<void> ReadBestEffort(std::uint64_t address, std::span<std::byte> destination) const;
        [[nodiscard]] Api::Result<void> WriteGuestMemory(std::uint64_t address, std::span<const std::byte> source);
        [[nodiscard]] Api::Result<void> WriteMemory(std::uint64_t address, std::span<const std::byte> source, Api::EMirrorWriteMode writeMode);
        [[nodiscard]] Api::Result<void> PatchMemory(std::uint64_t address, std::span<const std::byte> source, Api::EMirrorWriteMode writeMode);
        [[nodiscard]] Api::Result<Api::MemoryRegion> QueryRegion(std::uint64_t address) const;

    private:
        struct PatchByte final
        {
            std::byte value = { };
            Api::EMirrorWriteMode writeMode = { Api::EMirrorWriteMode::LOCAL_ONLY };
        };

        struct LocalRange final
        {
            Api::AddressRange range = { };
            Api::EMemoryPermission permissions = { Api::EMemoryPermission::NONE };
            std::vector<std::byte> bytes = { };
        };

        struct RuntimeBinding final
        {
            Api::MemoryProfileBinding definition = { };
            std::vector<std::byte> replacementBytes = { };
            std::unordered_map<std::uint64_t, std::byte> localBytes = { };
        };

        enum class EReadSourceKind : std::uint8_t
        {
            PATCH,
            LOCAL_RANGE,
            REPLACEMENT,
            BINDING_LOCAL,
            PROVIDER
        };

        struct ReadSource final
        {
            EReadSourceKind kind = { EReadSourceKind::PROVIDER };
            const PatchByte* patch = nullptr;
            const LocalRange* localRange = nullptr;
            const RuntimeBinding* binding = nullptr;
            const Spi::IMemoryProvider* provider = nullptr;
            std::uint64_t sourceOffset = 0;
            std::uint64_t providerAddress = 0;
        };

        enum class EWriteTargetKind : std::uint8_t
        {
            PATCH,
            LOCAL_RANGE,
            BINDING_LOCAL,
            PROVIDER
        };

        struct WriteTarget final
        {
            EWriteTargetKind kind = { EWriteTargetKind::PROVIDER };
            PatchByte* patch = nullptr;
            PatchByte* patchAfterForward = nullptr;
            LocalRange* localRange = nullptr;
            RuntimeBinding* binding = nullptr;
            Spi::IMemoryProvider* provider = nullptr;
            std::uint64_t sourceOffset = 0;
            std::uint64_t providerAddress = 0;
        };

        [[nodiscard]] Api::Result<void> ValidateRange(std::uint64_t address, std::uint64_t size) const;
        [[nodiscard]] Api::Result<Api::EMemoryPermission> ResolvePermissions(
            std::uint64_t address,
            std::size_t bindingIndex,
            bool includePatches,
            bool includeLocalRanges) const;
        [[nodiscard]] Api::Result<Api::EMemoryPermission> QueryProviderPermissions(const Spi::IMemoryProvider& provider, std::uint64_t address) const;
        [[nodiscard]] Api::Result<ReadSource> ResolveReadSource(std::uint64_t address, std::size_t bindingIndex, bool includeHigherLayers) const;
        [[nodiscard]] Api::Result<WriteTarget> ResolveGuestWriteTarget(
            std::uint64_t address,
            std::size_t bindingIndex,
            bool includePatch,
            bool includeLocalRange);
        [[nodiscard]] Api::Result<WriteTarget> ResolveDirectForwardTarget(std::uint64_t address, std::size_t bindingIndex);
        [[nodiscard]] Api::Result<void> CheckForwardTargetAccess(const WriteTarget& target) const;
        [[nodiscard]] Api::Result<void> WriteProviderTargets(std::span<const std::byte> source, const std::vector<WriteTarget>& targets);
        [[nodiscard]] Api::Result<void> CommitLocalTargets(std::span<const std::byte> source, const std::vector<WriteTarget>& targets);
        [[nodiscard]] Api::Result<void> StoreBindingByte(RuntimeBinding& binding, std::uint64_t offset, std::byte value);
        [[nodiscard]] Api::Result<void> StoreWriteTarget(const WriteTarget& target, std::byte value);
        [[nodiscard]] Api::Result<std::byte> ReadSourceByte(const ReadSource& source) const;
        [[nodiscard]] bool IsContiguousReadSource(const ReadSource& left, const ReadSource& right) const;
        [[nodiscard]] bool IsContiguousProviderTarget(const WriteTarget& left, const WriteTarget& right) const;
        [[nodiscard]] LocalRange* FindLocalRange(std::uint64_t address);
        [[nodiscard]] const LocalRange* FindLocalRange(std::uint64_t address) const;
        [[nodiscard]] static Api::EMemoryPermission RequiredPermission(Api::EMemoryAccessType accessType);
        [[nodiscard]] static Api::EMemoryPermission AddPermission(Api::EMemoryPermission permissions, Api::EMemoryPermission permission);
        [[nodiscard]] static Api::EMemoryPermission RemovePermission(Api::EMemoryPermission permissions, Api::EMemoryPermission permission);

        std::shared_ptr<Spi::IMemoryProvider> m_baseProvider = { };
        std::vector<RuntimeBinding> m_bindings = { };
        std::vector<LocalRange> m_localRanges = { };
        std::unordered_map<std::uint64_t, PatchByte> m_patches = { };
    };
}
