#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <Emul8/Api/AddressRange.h>
#include <Emul8/Api/Byte.h>
#include <Emul8/Api/GuestAddress.h>
#include <Emul8/Api/MemoryBindingKind.h>
#include <Emul8/Api/MemoryPermission.h>
#include <Emul8/Api/MirrorWriteMode.h>
#include <Emul8/Api/SparseMemoryByte.h>
#include <Emul8/Spi/IMemoryProvider.h>

namespace Emul8::Api
{
    struct MemoryProfileBinding final
    {
        MemoryBindingKind kind = { MemoryBindingKind::Replacement };
        AddressRange targetRange = { };
        std::uint32_t priority = 0;
        MirrorWriteMode writeMode = { MirrorWriteMode::LocalOnly };
        std::optional<MemoryPermission> permissionOverride = { };
        std::vector<Byte> replacementBytes = { };
        std::vector<SparseMemoryByte> sparseBytes = { };
        std::shared_ptr<Spi::IMemoryProvider> aliasProvider = { };
        GuestAddress aliasAddress = 0;
    };
}
