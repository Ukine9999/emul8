#include <Emul8/Adapters/Windows/RemoteProcessWindowsEnvironmentProvider.h>

namespace Emul8::Adapters::Windows
{
    RemoteProcessWindowsEnvironmentProvider::RemoteProcessWindowsEnvironmentProvider(std::optional<std::uint64_t> processEnvironmentBlockAddress, std::optional<std::uint64_t> threadEnvironmentBlockAddress)
        : m_processEnvironmentBlockAddress(processEnvironmentBlockAddress)
        , m_threadEnvironmentBlockAddress(threadEnvironmentBlockAddress)
    {
    }

    Api::Result<std::optional<std::uint64_t>> RemoteProcessWindowsEnvironmentProvider::GetProcessEnvironmentBlockAddress() const
    {
        return Api::Result<std::optional<std::uint64_t>>::Success(m_processEnvironmentBlockAddress);
    }

    Api::Result<std::optional<std::uint64_t>> RemoteProcessWindowsEnvironmentProvider::GetThreadEnvironmentBlockAddress() const
    {
        return Api::Result<std::optional<std::uint64_t>>::Success(m_threadEnvironmentBlockAddress);
    }
}
