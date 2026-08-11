#include <Emul8/Adapters/Windows/RemoteProcessWindowsEnvironmentProvider.h>

namespace Emul8::Adapters::Windows
{
    RemoteProcessWindowsEnvironmentProvider::RemoteProcessWindowsEnvironmentProvider(
        std::optional<Api::GuestAddress> processEnvironmentBlockAddress,
        std::optional<Api::GuestAddress> threadEnvironmentBlockAddress)
        : m_processEnvironmentBlockAddress(processEnvironmentBlockAddress)
        , m_threadEnvironmentBlockAddress(threadEnvironmentBlockAddress)
    {
    }

    Api::Result<std::optional<Api::GuestAddress>> RemoteProcessWindowsEnvironmentProvider::GetProcessEnvironmentBlockAddress() const
    {
        return Api::Result<std::optional<Api::GuestAddress>>::Success(m_processEnvironmentBlockAddress);
    }

    Api::Result<std::optional<Api::GuestAddress>> RemoteProcessWindowsEnvironmentProvider::GetThreadEnvironmentBlockAddress() const
    {
        return Api::Result<std::optional<Api::GuestAddress>>::Success(m_threadEnvironmentBlockAddress);
    }
}
