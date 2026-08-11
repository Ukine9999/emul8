#include <Emul8/Adapters/Windows/CurrentProcessWindowsEnvironmentProvider.h>

#include <intrin.h>

namespace Emul8::Adapters::Windows
{
    namespace
    {
        [[nodiscard]] std::uint64_t GetCurrentTebAddress()
        {
            return static_cast<std::uint64_t>(__readgsqword(0x30));
        }

        [[nodiscard]] std::uint64_t GetCurrentPebAddress()
        {
            const std::uint64_t tebAddress = GetCurrentTebAddress();
            return *reinterpret_cast<const std::uint64_t*>(static_cast<std::uintptr_t>(tebAddress + 0x60));
        }
    }

    Api::Result<std::optional<std::uint64_t>> CurrentProcessWindowsEnvironmentProvider::GetProcessEnvironmentBlockAddress() const
    {
        return Api::Result<std::optional<std::uint64_t>>::Success(GetCurrentPebAddress());
    }

    Api::Result<std::optional<std::uint64_t>> CurrentProcessWindowsEnvironmentProvider::GetThreadEnvironmentBlockAddress() const
    {
        return Api::Result<std::optional<std::uint64_t>>::Success(GetCurrentTebAddress());
    }
}
