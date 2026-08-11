#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <Emul8/Api/AddressRange.h>
#include <Emul8/Api/Byte.h>
#include <Emul8/Api/Export.h>
#include <Emul8/Api/GuestAddress.h>
#include <Emul8/Api/MemoryProfile.h>
#include <Emul8/Api/MemoryProfileBinding.h>
#include <Emul8/Api/MemoryPermission.h>
#include <Emul8/Api/MirrorWriteMode.h>
#include <Emul8/Api/Result.h>
#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Api
{
    class EMUL8_API MemoryProfileBuilder final
    {
    public:
        [[nodiscard]] Result<void> AddReplacement(
            std::uint32_t priority,
            GuestAddress address,
            std::vector<Byte> bytes,
            MirrorWriteMode writeMode = MirrorWriteMode::LocalOnly,
            std::optional<MemoryPermission> permissionOverride = std::nullopt);

        [[nodiscard]] Result<void> AddSparseOverlay(
            std::uint32_t priority,
            AddressRange targetRange,
            std::vector<SparseMemoryByte> bytes = { },
            MirrorWriteMode writeMode = MirrorWriteMode::LocalOnly,
            std::optional<MemoryPermission> permissionOverride = std::nullopt);

        [[nodiscard]] Result<void> AddCopyOnWrite(
            std::uint32_t priority,
            AddressRange targetRange,
            MirrorWriteMode writeMode = MirrorWriteMode::LocalOnly,
            std::optional<MemoryPermission> permissionOverride = std::nullopt);

        [[nodiscard]] Result<void> AddAlias(
            std::uint32_t priority,
            AddressRange targetRange,
            std::shared_ptr<Spi::IMemoryProvider> provider,
            GuestAddress sourceAddress,
            MirrorWriteMode writeMode = MirrorWriteMode::Forward,
            std::optional<MemoryPermission> permissionOverride = std::nullopt);

        [[nodiscard]] Result<MemoryProfile> Build() const;

    private:
        std::vector<MemoryProfileBinding> m_bindings = { };
    };
}
