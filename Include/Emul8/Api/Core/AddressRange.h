#pragma once

#include <cstdint>
#include <limits>

namespace Emul8::Api
{
    struct AddressRange final
    {
        std::uint64_t address = 0;
        std::uint64_t size = 0;

        [[nodiscard]] constexpr bool IsValid() const
        {
            return size != 0 && address <= (std::numeric_limits<std::uint64_t>::max)() - (size - 1);
        }

        [[nodiscard]] constexpr bool Contains(std::uint64_t candidateAddress, std::uint64_t candidateSize = 1) const
        {
            if (!IsValid() || candidateSize == 0)
                return false;

            if (candidateAddress > (std::numeric_limits<std::uint64_t>::max)() - (candidateSize - 1))
                return false;

            const std::uint64_t endAddress = address + size - 1;
            const std::uint64_t candidateEndAddress = candidateAddress + candidateSize - 1;
            return candidateAddress >= address && candidateEndAddress <= endAddress;
        }

        [[nodiscard]] constexpr bool Overlaps(const AddressRange& other) const
        {
            if (!IsValid() || !other.IsValid())
                return false;

            const std::uint64_t endAddress = address + size - 1;
            const std::uint64_t otherEndAddress = other.address + other.size - 1;
            return address <= otherEndAddress && other.address <= endAddress;
        }
    };

    [[nodiscard]] constexpr std::uint64_t AlignDown(std::uint64_t address, std::uint64_t alignment)
    {
        return address & ~(alignment - 1);
    }

    [[nodiscard]] constexpr std::uint64_t AlignUp(std::uint64_t address, std::uint64_t alignment)
    {
        return (address + alignment - 1) & ~(alignment - 1);
    }
}
