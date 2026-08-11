#include <Emul8/Api/Core/ComponentProfile.h>

#include <utility>

namespace Emul8::Api
{
    ComponentProfile::ComponentProfile(std::shared_ptr<Spi::IMemoryProvider> memoryProvider)
        : m_memoryProvider(std::move(memoryProvider)),
          m_memoryProfile(std::make_shared<MemoryProfile>()),
          m_executionRuleSet(std::make_shared<ExecutionRuleSet>())
    {
    }

    Result<ComponentProfile> ComponentProfile::Create(std::shared_ptr<Spi::IMemoryProvider> memoryProvider)
    {
        if (!memoryProvider)
            return Result<ComponentProfile>::Failure(MakeError(EErrorCode::MISSING_COMPONENT, "A memory provider is required"));

        return Result<ComponentProfile>::Success(ComponentProfile(std::move(memoryProvider)));
    }

    Result<ComponentProfile> ComponentProfile::WithMemoryProvider(std::shared_ptr<Spi::IMemoryProvider> memoryProvider) const
    {
        if (!memoryProvider)
            return Result<ComponentProfile>::Failure(MakeError(EErrorCode::MISSING_COMPONENT, "A memory provider is required"));

        ComponentProfile profile = *this;
        profile.m_memoryProvider = std::move(memoryProvider);
        return Result<ComponentProfile>::Success(std::move(profile));
    }

    ComponentProfile ComponentProfile::WithWindowsEnvironmentProvider(std::shared_ptr<Spi::IWindowsEnvironmentProvider> environmentProvider) const
    {
        ComponentProfile profile = *this;
        profile.m_environmentProvider = std::move(environmentProvider);
        return profile;
    }

    ComponentProfile ComponentProfile::WithExternalCallProvider(std::shared_ptr<Spi::IExternalCallProvider> externalCallProvider) const
    {
        ComponentProfile profile = *this;
        profile.m_externalCallProvider = std::move(externalCallProvider);
        return profile;
    }

    ComponentProfile ComponentProfile::WithSystemCallProvider(std::shared_ptr<Spi::ISystemCallProvider> systemCallProvider) const
    {
        ComponentProfile profile = *this;
        profile.m_systemCallProvider = std::move(systemCallProvider);
        return profile;
    }

    ComponentProfile ComponentProfile::WithMemoryProfile(std::shared_ptr<const MemoryProfile> memoryProfile) const
    {
        ComponentProfile profile = *this;
        profile.m_memoryProfile = memoryProfile ? std::move(memoryProfile) : std::make_shared<MemoryProfile>();
        return profile;
    }

    ComponentProfile ComponentProfile::WithExecutionRuleSet(std::shared_ptr<const ExecutionRuleSet> executionRuleSet) const
    {
        ComponentProfile profile = *this;
        profile.m_executionRuleSet = executionRuleSet ? std::move(executionRuleSet) : std::make_shared<ExecutionRuleSet>();
        return profile;
    }

    const std::shared_ptr<Spi::IMemoryProvider>& ComponentProfile::GetMemoryProvider() const
    {
        return m_memoryProvider;
    }

    const std::shared_ptr<Spi::IWindowsEnvironmentProvider>& ComponentProfile::GetWindowsEnvironmentProvider() const
    {
        return m_environmentProvider;
    }

    const std::shared_ptr<Spi::IExternalCallProvider>& ComponentProfile::GetExternalCallProvider() const
    {
        return m_externalCallProvider;
    }

    const std::shared_ptr<Spi::ISystemCallProvider>& ComponentProfile::GetSystemCallProvider() const
    {
        return m_systemCallProvider;
    }

    const std::shared_ptr<const MemoryProfile>& ComponentProfile::GetMemoryProfile() const
    {
        return m_memoryProfile;
    }

    const std::shared_ptr<const ExecutionRuleSet>& ComponentProfile::GetExecutionRuleSet() const
    {
        return m_executionRuleSet;
    }
}
