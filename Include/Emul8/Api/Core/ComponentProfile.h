#pragma once

#include <memory>

#include <Emul8/Api/Execution/ExecutionRule.h>
#include <Emul8/Api/Memory/MemoryProfile.h>
#include <Emul8/Spi/IExternalCallProvider.h>
#include <Emul8/Spi/IMemoryProvider.h>
#include <Emul8/Spi/ISystemCallProvider.h>
#include <Emul8/Spi/IWindowsEnvironmentProvider.h>

namespace Emul8::Api
{
    class ComponentProfile final
    {
    public:
        [[nodiscard]] static Result<ComponentProfile> Create(std::shared_ptr<Spi::IMemoryProvider> memoryProvider);

        [[nodiscard]] Result<ComponentProfile> WithMemoryProvider(std::shared_ptr<Spi::IMemoryProvider> memoryProvider) const;
        [[nodiscard]] ComponentProfile WithWindowsEnvironmentProvider(std::shared_ptr<Spi::IWindowsEnvironmentProvider> environmentProvider) const;
        [[nodiscard]] ComponentProfile WithExternalCallProvider(std::shared_ptr<Spi::IExternalCallProvider> externalCallProvider) const;
        [[nodiscard]] ComponentProfile WithSystemCallProvider(std::shared_ptr<Spi::ISystemCallProvider> systemCallProvider) const;
        [[nodiscard]] ComponentProfile WithMemoryProfile(std::shared_ptr<const MemoryProfile> memoryProfile) const;
        [[nodiscard]] ComponentProfile WithExecutionRuleSet(std::shared_ptr<const ExecutionRuleSet> executionRuleSet) const;

        [[nodiscard]] const std::shared_ptr<Spi::IMemoryProvider>& GetMemoryProvider() const;
        [[nodiscard]] const std::shared_ptr<Spi::IWindowsEnvironmentProvider>& GetWindowsEnvironmentProvider() const;
        [[nodiscard]] const std::shared_ptr<Spi::IExternalCallProvider>& GetExternalCallProvider() const;
        [[nodiscard]] const std::shared_ptr<Spi::ISystemCallProvider>& GetSystemCallProvider() const;
        [[nodiscard]] const std::shared_ptr<const MemoryProfile>& GetMemoryProfile() const;
        [[nodiscard]] const std::shared_ptr<const ExecutionRuleSet>& GetExecutionRuleSet() const;

    private:
        explicit ComponentProfile(std::shared_ptr<Spi::IMemoryProvider> memoryProvider);

        std::shared_ptr<Spi::IMemoryProvider> m_memoryProvider;
        std::shared_ptr<Spi::IWindowsEnvironmentProvider> m_environmentProvider;
        std::shared_ptr<Spi::IExternalCallProvider> m_externalCallProvider;
        std::shared_ptr<Spi::ISystemCallProvider> m_systemCallProvider;
        std::shared_ptr<const MemoryProfile> m_memoryProfile;
        std::shared_ptr<const ExecutionRuleSet> m_executionRuleSet;
    };
}
