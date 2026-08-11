#pragma once

#include <cstdint>

#include <cstddef>

#include <memory>
#include <optional>
#include <vector>

#include <Emul8/Api/Core/AddressRange.h>
#include <Emul8/Api/Memory/MemoryProfile.h>
#include <Emul8/Api/Memory/MemoryProfileBinding.h>
#include <Emul8/Api/Memory/MemoryPermission.h>
#include <Emul8/Api/Memory/MirrorWriteMode.h>
#include <Emul8/Api/Core/Result.h>
#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Api
{
    class MemoryProfileBuilder final
    {
    public:
        [[nodiscard]] Result<void> AddReplacement(
            std::uint32_t priority,
            std::uint64_t address,
            std::vector<std::byte> bytes,
            EMirrorWriteMode writeMode = EMirrorWriteMode::LOCAL_ONLY,
            std::optional<EMemoryPermission> permissionOverride = std::nullopt);

        [[nodiscard]] Result<void> AddSparseOverlay(
            std::uint32_t priority,
            AddressRange targetRange,
            std::vector<SparseMemoryByte> bytes = { },
            EMirrorWriteMode writeMode = EMirrorWriteMode::LOCAL_ONLY,
            std::optional<EMemoryPermission> permissionOverride = std::nullopt);

        [[nodiscard]] Result<void> AddCopyOnWrite(
            std::uint32_t priority,
            AddressRange targetRange,
            EMirrorWriteMode writeMode = EMirrorWriteMode::LOCAL_ONLY,
            std::optional<EMemoryPermission> permissionOverride = std::nullopt);

        [[nodiscard]] Result<void> AddAlias(
            std::uint32_t priority,
            AddressRange targetRange,
            std::shared_ptr<Spi::IMemoryProvider> provider,
            std::uint64_t sourceAddress,
            EMirrorWriteMode writeMode = EMirrorWriteMode::FORWARD,
            std::optional<EMemoryPermission> permissionOverride = std::nullopt);

        [[nodiscard]] Result<MemoryProfile> Build() const;

    private:
        std::vector<MemoryProfileBinding> m_bindings = { };
    };
}
