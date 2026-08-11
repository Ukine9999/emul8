#pragma once

#include <cstdint>
#include <limits>

#include <Emul8/Api/GuestAddress.h>

namespace Emul8::Api
{
    struct AddressRange final
    {
        GuestAddress address = 0;
        std::uint64_t size = 0;

        [[nodiscard]] constexpr bool IsValid() const
        {
            return size != 0 && address <= std::numeric_limits<GuestAddress>::max() - (size - 1);
        }

        [[nodiscard]] constexpr bool Contains(GuestAddress candidateAddress, std::uint64_t candidateSize = 1) const
        {
            if (!IsValid() || candidateSize == 0)
                return false;

            if (candidateAddress > std::numeric_limits<GuestAddress>::max() - (candidateSize - 1))
                return false;

            const GuestAddress endAddress = address + size - 1;
            const GuestAddress candidateEndAddress = candidateAddress + candidateSize - 1;
            return candidateAddress >= address && candidateEndAddress <= endAddress;
        }

        [[nodiscard]] constexpr bool Overlaps(const AddressRange& other) const
        {
            if (!IsValid() || !other.IsValid())
                return false;

            const GuestAddress endAddress = address + size - 1;
            const GuestAddress otherEndAddress = other.address + other.size - 1;
            return address <= otherEndAddress && other.address <= endAddress;
        }
    };

    [[nodiscard]] constexpr GuestAddress AlignDown(GuestAddress address, std::uint64_t alignment)
    {
        return address & ~(alignment - 1);
    }

    [[nodiscard]] constexpr GuestAddress AlignUp(GuestAddress address, std::uint64_t alignment)
    {
        return (address + alignment - 1) & ~(alignment - 1);
    }
}
