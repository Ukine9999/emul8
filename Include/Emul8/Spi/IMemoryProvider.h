#pragma once

#include <cstdint>

#include <cstddef>

#include <array>
#include <concepts>
#include <cstring>
#include <memory>
#include <span>
#include <type_traits>

#include <Emul8/Api/Core/Result.h>
#include <Emul8/Api/Types.h>

namespace Emul8::Spi
{
    class IMemoryProvider
    {
    public:
        virtual ~IMemoryProvider() = default;

        [[nodiscard]] virtual Api::Result<Api::MemoryRegion> QueryRegion(std::uint64_t address) const = 0;
        [[nodiscard]] virtual Api::Result<void> ReadMemory(std::uint64_t address, std::span<std::byte> destination) const = 0;
        [[nodiscard]] virtual Api::Result<void> WriteMemory(std::uint64_t address, std::span<const std::byte> source) = 0;
    };

    template <typename TValue>
        requires std::is_trivially_copyable_v<TValue>
    [[nodiscard]] Api::Result<TValue> ReadObject(const IMemoryProvider& memoryProvider, std::uint64_t address)
    {
        std::array<std::byte, sizeof(TValue)> bytes = { };
        const Api::Result<void> readResult = memoryProvider.ReadMemory(address, bytes);
        if (!readResult)
            return Api::Result<TValue>::Failure(readResult.Failure());

        TValue value = { };
        std::memcpy(&value, bytes.data(), sizeof(TValue));
        return Api::Result<TValue>::Success(value);
    }

    template <typename TValue>
        requires std::is_trivially_copyable_v<TValue>
    [[nodiscard]] Api::Result<void> WriteObject(IMemoryProvider& memoryProvider, std::uint64_t address, const TValue& value)
    {
        std::array<std::byte, sizeof(TValue)> bytes = { };
        std::memcpy(bytes.data(), &value, sizeof(TValue));
        return memoryProvider.WriteMemory(address, bytes);
    }
}
