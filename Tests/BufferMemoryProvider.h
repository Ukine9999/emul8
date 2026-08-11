#pragma once

#include <memory>
#include <ranges>
#include <vector>

#include <Emul8/Api/Emul8.h>

namespace Emul8Tests
{
    class BufferMemoryProvider final : public Emul8::Spi::IMemoryProvider
    {
    private:
        struct Region final
        {
            Emul8::Api::AddressRange range = { };
            Emul8::Api::MemoryPermission permissions = { Emul8::Api::MemoryPermission::None };
            std::vector<Emul8::Api::Byte> bytes = { };
        };

    public:
        void AddRegion(
            Emul8::Api::GuestAddress address,
            std::vector<Emul8::Api::Byte> bytes,
            Emul8::Api::MemoryPermission permissions)
        {
            m_regions.push_back(Region(
                Emul8::Api::AddressRange(address, static_cast<std::uint64_t>(bytes.size())),
                permissions,
                std::move(bytes)));
        }

        Emul8::Api::Result<Emul8::Api::MemoryRegion> QueryRegion(Emul8::Api::GuestAddress address) const override
        {
            const Region* region = FindRegion(address);
            if (!region)
            {
                return Emul8::Api::Result<Emul8::Api::MemoryRegion>::Failure(
                    Emul8::Api::MakeError(Emul8::Api::ErrorCode::MemoryUnavailable, "The test provider has no region", address));
            }

            return Emul8::Api::Result<Emul8::Api::MemoryRegion>::Success(
                Emul8::Api::MemoryRegion(region->range, region->permissions));
        }

        Emul8::Api::Result<void> ReadMemory(
            Emul8::Api::GuestAddress address,
            std::span<Emul8::Api::Byte> destination) const override
        {
            for (std::size_t byteIndex = 0; byteIndex < destination.size(); ++byteIndex)
            {
                const Region* region = FindRegion(address + byteIndex);
                if (!region || !Emul8::Api::HasPermission(region->permissions, Emul8::Api::MemoryPermission::Read))
                {
                    return Emul8::Api::Result<void>::Failure(
                        Emul8::Api::MakeError(Emul8::Api::ErrorCode::MemoryReadFailed, "The test provider cannot read this byte", address + byteIndex));
                }

                destination[byteIndex] = region->bytes[static_cast<std::size_t>(address + byteIndex - region->range.address)];
                m_readAddresses.push_back(address + byteIndex);
            }

            return Emul8::Api::Result<void>::Success();
        }

        Emul8::Api::Result<void> WriteMemory(
            Emul8::Api::GuestAddress address,
            std::span<const Emul8::Api::Byte> source) override
        {
            if (m_failNextWrite)
            {
                m_failNextWrite = false;
                return Emul8::Api::Result<void>::Failure(
                    Emul8::Api::MakeError(Emul8::Api::ErrorCode::MemoryWriteFailed, "The test provider rejected the write", address));
            }

            for (std::size_t byteIndex = 0; byteIndex < source.size(); ++byteIndex)
            {
                Region* region = FindMutableRegion(address + byteIndex);
                if (!region || !Emul8::Api::HasPermission(region->permissions, Emul8::Api::MemoryPermission::Write))
                {
                    return Emul8::Api::Result<void>::Failure(
                        Emul8::Api::MakeError(Emul8::Api::ErrorCode::MemoryWriteFailed, "The test provider cannot write this byte", address + byteIndex));
                }

                region->bytes[static_cast<std::size_t>(address + byteIndex - region->range.address)] = source[byteIndex];
            }

            return Emul8::Api::Result<void>::Success();
        }

        void FailNextWrite()
        {
            m_failNextWrite = true;
        }

        [[nodiscard]] bool WasRead(Emul8::Api::GuestAddress address) const
        {
            return std::ranges::find(m_readAddresses, address) != m_readAddresses.end();
        }

    private:
        [[nodiscard]] const Region* FindRegion(Emul8::Api::GuestAddress address) const
        {
            const auto region = std::ranges::find_if(m_regions, [address](const Region& candidate)
            {
                return candidate.range.Contains(address);
            });
            return region == m_regions.end() ? nullptr : &*region;
        }

        [[nodiscard]] Region* FindMutableRegion(Emul8::Api::GuestAddress address)
        {
            const auto region = std::ranges::find_if(m_regions, [address](const Region& candidate)
            {
                return candidate.range.Contains(address);
            });
            return region == m_regions.end() ? nullptr : &*region;
        }

        std::vector<Region> m_regions = { };
        mutable std::vector<Emul8::Api::GuestAddress> m_readAddresses = { };
        bool m_failNextWrite = false;
    };
}
