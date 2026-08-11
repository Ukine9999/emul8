#pragma once

#include <cstddef>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <Emul8/Api/Core/AddressRange.h>
#include <Emul8/Api/Memory/MemoryBindingKind.h>
#include <Emul8/Api/Memory/MemoryPermission.h>
#include <Emul8/Api/Memory/MirrorWriteMode.h>
#include <Emul8/Api/Memory/SparseMemoryByte.h>
#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Api
{
    struct MemoryProfileBinding final
    {
        EMemoryBindingKind kind = { EMemoryBindingKind::REPLACEMENT };
        AddressRange targetRange = { };
        std::uint32_t priority = 0;
        EMirrorWriteMode writeMode = { EMirrorWriteMode::LOCAL_ONLY };
        std::optional<EMemoryPermission> permissionOverride = { };
        std::vector<std::byte> replacementBytes = { };
        std::vector<SparseMemoryByte> sparseBytes = { };
        std::shared_ptr<Spi::IMemoryProvider> aliasProvider = { };
        std::uint64_t aliasAddress = 0;
    };
}
