#pragma once

#include <array>
#include <concepts>
#include <cstring>
#include <memory>
#include <span>
#include <type_traits>

#include <Emul8/Api/Export.h>
#include <Emul8/Api/Result.h>
#include <Emul8/Api/Types.h>

namespace Emul8::Spi
{
    class EMUL8_API IMemoryProvider
    {
    public:
        virtual ~IMemoryProvider() = default;

        [[nodiscard]] virtual Api::Result<Api::MemoryRegion> QueryRegion(Api::GuestAddress address) const = 0;
        [[nodiscard]] virtual Api::Result<void> ReadMemory(Api::GuestAddress address, std::span<Api::Byte> destination) const = 0;
        [[nodiscard]] virtual Api::Result<void> WriteMemory(Api::GuestAddress address, std::span<const Api::Byte> source) = 0;
    };

    template <typename TValue>
        requires std::is_trivially_copyable_v<TValue>
    [[nodiscard]] Api::Result<TValue> ReadObject(const IMemoryProvider& memoryProvider, Api::GuestAddress address)
    {
        std::array<Api::Byte, sizeof(TValue)> bytes = { };
        const Api::Result<void> readResult = memoryProvider.ReadMemory(address, bytes);
        if (!readResult)
            return Api::Result<TValue>::Failure(readResult.Failure());

        TValue value = { };
        std::memcpy(&value, bytes.data(), sizeof(TValue));
        return Api::Result<TValue>::Success(value);
    }

    template <typename TValue>
        requires std::is_trivially_copyable_v<TValue>
    [[nodiscard]] Api::Result<void> WriteObject(IMemoryProvider& memoryProvider, Api::GuestAddress address, const TValue& value)
    {
        std::array<Api::Byte, sizeof(TValue)> bytes = { };
        std::memcpy(bytes.data(), &value, sizeof(TValue));
        return memoryProvider.WriteMemory(address, bytes);
    }
}
