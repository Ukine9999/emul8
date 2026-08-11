#include <Emul8/Adapters/Windows/CurrentProcessWindowsEnvironmentProvider.h>

#include <intrin.h>

namespace Emul8::Adapters::Windows
{
    namespace
    {
        [[nodiscard]] Api::GuestAddress GetCurrentTebAddress()
        {
            return static_cast<Api::GuestAddress>(__readgsqword(0x30));
        }

        [[nodiscard]] Api::GuestAddress GetCurrentPebAddress()
        {
            const Api::GuestAddress tebAddress = GetCurrentTebAddress();
            return *reinterpret_cast<const Api::GuestAddress*>(static_cast<std::uintptr_t>(tebAddress + 0x60));
        }
    }

    Api::Result<std::optional<Api::GuestAddress>> CurrentProcessWindowsEnvironmentProvider::GetProcessEnvironmentBlockAddress() const
    {
        return Api::Result<std::optional<Api::GuestAddress>>::Success(GetCurrentPebAddress());
    }

    Api::Result<std::optional<Api::GuestAddress>> CurrentProcessWindowsEnvironmentProvider::GetThreadEnvironmentBlockAddress() const
    {
        return Api::Result<std::optional<Api::GuestAddress>>::Success(GetCurrentTebAddress());
    }
}
