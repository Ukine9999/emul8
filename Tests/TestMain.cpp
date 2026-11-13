#include <Emul8/Api/Emul8.h>

#include "BufferMemoryProvider.h"
#include "HandledSystemCallProvider.h"
#include "RemoteFixtureProcess.h"
#include "ReturningExternalCallProvider.h"

#include <Windows.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <exception>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
    using Emul8Tests::BufferMemoryProvider;
    using Emul8Tests::HandledSystemCallProvider;
    using Emul8Tests::RemoteFixtureProcess;
    using Emul8Tests::ReturningExternalCallProvider;

    void Require(bool condition, const std::string& message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

    [[nodiscard]] std::vector<std::byte> MakeBytes(std::initializer_list<std::uint8_t> values)
    {
        std::vector<std::byte> bytes;
        bytes.reserve(values.size());
        for (const std::uint8_t value : values)
            bytes.push_back(static_cast<std::byte>(value));

        return bytes;
    }

    void StoreBytes(std::vector<std::byte>& destination, std::size_t offset, const std::vector<std::byte>& source)
    {
        std::copy(source.begin(), source.end(), destination.begin() + static_cast<std::ptrdiff_t>(offset));
    }

    void StoreSigned32(std::vector<std::byte>& destination, std::size_t offset, std::int32_t value)
    {
        std::array<std::byte, sizeof(value)> bytes = { };
        std::memcpy(bytes.data(), &value, sizeof(value));
        StoreBytes(destination, offset, std::vector<std::byte>(bytes.begin(), bytes.end()));
    }

    void StoreUnsigned64(std::vector<std::byte>& destination, std::size_t offset, std::uint64_t value)
    {
        std::array<std::byte, sizeof(value)> bytes = { };
        std::memcpy(bytes.data(), &value, sizeof(value));
        StoreBytes(destination, offset, std::vector<std::byte>(bytes.begin(), bytes.end()));
    }

    [[nodiscard]] Emul8::Api::InvocationMemoryLayout MakeMemoryLayout()
    {
        return Emul8::Api::InvocationMemoryLayout(
            Emul8::Api::AddressRange(0x0000000070000000, 0x0000000000010000),
            std::nullopt,
            0x0000000071000000);
    }

    [[nodiscard]] std::shared_ptr<BufferMemoryProvider> MakeProvider()
    {
        constexpr std::uint64_t codeAddress = 0x0000000000100000;
        constexpr std::uint64_t functionAAddress = codeAddress;
        constexpr std::uint64_t functionBAddress = codeAddress + 0x1000;
        constexpr std::uint64_t functionCAddress = codeAddress + 0x2000;
        constexpr std::uint64_t functionEAddress = codeAddress + 0x3100;
        constexpr std::uint64_t functionFAddress = codeAddress + 0x3200;
        constexpr std::uint64_t dataAddress = 0x0000000000200000;
        constexpr std::uint64_t wideDataAddress = 0x0000000000210000;

        std::vector<std::byte> code(0x4000);
        StoreBytes(code, 0x0000, MakeBytes({0x48, 0x83, 0xec, 0x28, 0xe8}));
        StoreSigned32(code, 0x0005, static_cast<std::int32_t>(functionBAddress - (functionAAddress + 9)));
        StoreBytes(code, 0x0009, MakeBytes({0x48, 0x83, 0xc4, 0x28, 0xc3}));
        StoreBytes(code, 0x1000, MakeBytes({0x48, 0x89, 0xc8, 0x48, 0x01, 0xd0, 0xc3}));
        StoreBytes(code, 0x2000, MakeBytes({0x48, 0x8b, 0x05}));
        StoreSigned32(code, 0x2003, static_cast<std::int32_t>(dataAddress - (functionCAddress + 7)));
        StoreBytes(code, 0x2007, MakeBytes({0xc3}));
        StoreBytes(code, 0x3000, MakeBytes({0x48, 0xc7, 0xc0, 0x01, 0x00, 0x00, 0x00, 0xc3}));
        StoreBytes(code, 0x3100, MakeBytes({0x48, 0x83, 0xec, 0x28, 0xe8}));
        StoreSigned32(code, 0x3105, static_cast<std::int32_t>(functionFAddress - (functionEAddress + 9)));
        StoreBytes(code, 0x3109, MakeBytes({0x48, 0x83, 0xc0, 0x01, 0x48, 0x83, 0xc4, 0x28, 0xc3}));
        StoreBytes(code, 0x3200, MakeBytes({0x48, 0xc7, 0xc0, 0x05, 0x00, 0x00, 0x00, 0xc3}));
        StoreBytes(code, 0x3300, MakeBytes({0x48, 0xc7, 0xc0, 0x4d, 0x00, 0x00, 0x00, 0xc3}));
        StoreBytes(code, 0x3400, MakeBytes({0x0f, 0x05, 0x48, 0x89, 0xc8, 0xc3}));
        StoreBytes(code, 0x3500, MakeBytes({0xf3, 0x0f, 0x7f, 0x01, 0xc3}));
        StoreBytes(code, 0x3600, MakeBytes({0x48, 0x89, 0x11, 0x48, 0x8b, 0x01, 0xc3}));
        StoreBytes(code, 0x3700, MakeBytes({0x48, 0x8b, 0x05}));
        StoreSigned32(code, 0x3703, static_cast<std::int32_t>(dataAddress - (codeAddress + 0x3700 + 7)));
        StoreBytes(code, 0x3707, MakeBytes({0x48, 0x8b, 0x1d}));
        StoreSigned32(code, 0x370a, static_cast<std::int32_t>(dataAddress - (codeAddress + 0x3707 + 7)));
        StoreBytes(code, 0x370e, MakeBytes({0x48, 0x89, 0xd8, 0xc3}));

        std::vector<std::byte> data(sizeof(std::uint64_t));
        StoreUnsigned64(data, 0, 7);

        std::shared_ptr<BufferMemoryProvider> provider = std::make_shared<BufferMemoryProvider>();
        provider->AddRegion(
            codeAddress,
            std::move(code),
            Emul8::Api::EMemoryPermission::READ | Emul8::Api::EMemoryPermission::WRITE | Emul8::Api::EMemoryPermission::EXECUTE);
        provider->AddRegion(
            dataAddress,
            std::move(data),
            Emul8::Api::EMemoryPermission::READ | Emul8::Api::EMemoryPermission::WRITE);
        provider->AddRegion(
            wideDataAddress,
            std::vector<std::byte>(16),
            Emul8::Api::EMemoryPermission::READ | Emul8::Api::EMemoryPermission::WRITE);
        return provider;
    }

    [[nodiscard]] Emul8::Api::ComponentProfile MakeProfile(const std::shared_ptr<BufferMemoryProvider>& provider)
    {
        Emul8::Api::Result<Emul8::Api::ComponentProfile> profileResult = Emul8::Api::ComponentProfile::Create(provider);
        Require(profileResult.IsSuccess(), "component profile creation failed");
        return std::move(profileResult).TakeValue();
    }

    [[nodiscard]] std::unique_ptr<Emul8::Api::ICpu> MakeCpu(const Emul8::Api::ComponentProfile& profile)
    {
        const auto configuration = Emul8::Api::CpuConfiguration(
            profile,
            MakeMemoryLayout(),
            Emul8::Api::ExecutionLimits(100000, 0));
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::ICpu>> cpuResult = Emul8::Api::CreateCpu(configuration);
        Require(cpuResult.IsSuccess(), "CPU creation failed");
        return std::move(cpuResult).TakeValue();
    }

    void TestNestedConcreteCall()
    {
        constexpr std::uint64_t functionAAddress = 0x0000000000100000;
        constexpr std::uint64_t functionBAddress = 0x0000000000101000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        const Emul8::Api::Result<std::uint64_t> callResult = Emul8::Api::InvokeWin64<std::uint64_t>(
            *cpu,
            functionAAddress,
            std::uint64_t(9),
            std::uint64_t(33));
        Require(callResult.IsSuccess(), "nested concrete call failed");
        Require(callResult.Value() == 42, "nested concrete call returned the wrong value");
        Require(provider->WasRead(functionBAddress), "nested callee bytes were not read through the provider");
    }

    void TestMemoryReplacement()
    {
        constexpr std::uint64_t functionCAddress = 0x0000000000102000;
        constexpr std::uint64_t dataAddress = 0x0000000000200000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();

        Emul8::Api::MemoryProfileBuilder builder;
        const Emul8::Api::Result<void> bindingResult = builder.AddReplacement(10, dataAddress, MakeBytes({0x63, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}));
        Require(bindingResult.IsSuccess(), "replacement binding creation failed");

        Emul8::Api::Result<Emul8::Api::MemoryProfile> memoryProfileResult = builder.Build();
        Require(memoryProfileResult.IsSuccess(), "memory profile build failed");
        std::shared_ptr<const Emul8::Api::MemoryProfile> memoryProfile = std::make_shared<Emul8::Api::MemoryProfile>(std::move(memoryProfileResult).TakeValue());

        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithMemoryProfile(std::move(memoryProfile));
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);
        const Emul8::Api::Result<std::uint64_t> callResult = Emul8::Api::InvokeWin64<std::uint64_t>(*cpu, functionCAddress);
        Require(callResult.IsSuccess(), "replacement-backed read failed");
        Require(callResult.Value() == 99, "replacement-backed read did not override provider bytes");
    }

    void TestPatchPauseAndResume()
    {
        constexpr std::uint64_t functionDAddress = 0x0000000000103000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();
        const std::shared_ptr<bool> alreadyPaused = std::make_shared<bool>(false);

        const std::shared_ptr<const Emul8::Api::IExecutionCondition> condition = std::make_shared<Emul8::Api::CallbackCondition>(
            [alreadyPaused](const Emul8::Api::ExecutionSnapshot&, const Emul8::Api::IExecutionMemoryView&)
            {
                return Emul8::Api::Result<bool>::Success(!*alreadyPaused);
            });
        const std::shared_ptr<const Emul8::Api::IExecutionAction> markAction = std::make_shared<Emul8::Api::CallbackExecutionAction>(
            [alreadyPaused](Emul8::Api::IExecutionControl&, const Emul8::Api::ExecutionSnapshot&)
            {
                *alreadyPaused = true;
                return Emul8::Api::Result<void>::Success();
            });
        const std::shared_ptr<const Emul8::Api::IExecutionAction> patchAction = std::make_shared<Emul8::Api::PatchMemoryAction>(
            functionDAddress,
            MakeBytes({0x48, 0xc7, 0xc0, 0x2a, 0x00, 0x00, 0x00}));
        const std::shared_ptr<const Emul8::Api::IExecutionAction> pauseAction = std::make_shared<Emul8::Api::PauseExecutionAction>();

        Emul8::Api::Result<Emul8::Api::ExecutionRule> ruleResult = Emul8::Api::ExecutionRule::Create(
            Emul8::Api::EExecutionEvent::BEFORE_INSTRUCTION,
            {condition},
            {markAction, patchAction, pauseAction});
        Require(ruleResult.IsSuccess(), "execution rule creation failed");

        const std::shared_ptr<const Emul8::Api::ExecutionRuleSet> ruleSet = std::make_shared<Emul8::Api::ExecutionRuleSet>(
            std::vector<Emul8::Api::ExecutionRule>{std::move(ruleResult).TakeValue()});
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithExecutionRuleSet(ruleSet);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        auto request = Emul8::Api::InvocationRequest();
        request.targetAddress = functionDAddress;
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> invocationResult = cpu->BeginInvocation(request);
        Require(invocationResult.IsSuccess(), "debug invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> invocation = std::move(invocationResult).TakeValue();

        const Emul8::Api::InvocationResult pauseResult = invocation->Run();
        Require(pauseResult.state == Emul8::Api::EInvocationState::PAUSED, "conditional patch did not pause the invocation");
        Require(pauseResult.cpuState.rip == functionDAddress, "paused invocation did not preserve the patched instruction address");

        const Emul8::Api::InvocationResult returnResult = invocation->Resume();
        Require(returnResult.stopReason == Emul8::Api::EInvocationStopReason::RETURNED, "resumed invocation did not return");
        Require(returnResult.cpuState.rax == 42, "patched current instruction did not execute after resume");
    }

    void TestTypedConditions()
    {
        constexpr std::uint64_t functionDAddress = 0x0000000000103000;
        constexpr std::uint64_t dataAddress = 0x0000000000200000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();

        const std::shared_ptr<const Emul8::Api::IExecutionCondition> addressCondition =
            std::make_shared<Emul8::Api::InstructionAddressCondition>(functionDAddress);
        const std::shared_ptr<const Emul8::Api::IExecutionCondition> registerCondition =
            std::make_shared<Emul8::Api::RegisterEqualsCondition>(Emul8::Api::EX64Register::RAX, 1);
        const std::shared_ptr<const Emul8::Api::IExecutionCondition> memoryCondition =
            std::make_shared<Emul8::Api::MemoryPatternCondition>(dataAddress, MakeBytes({7, 0, 0, 0, 0, 0, 0, 0}));
        const std::shared_ptr<const Emul8::Api::IExecutionAction> registerAction =
            std::make_shared<Emul8::Api::SetRegisterAction>(Emul8::Api::EX64Register::RAX, 42);
        const std::shared_ptr<const Emul8::Api::IExecutionAction> patchAction =
            std::make_shared<Emul8::Api::PatchMemoryAction>(functionDAddress, MakeBytes({0x48, 0xc7, 0xc0, 0x2a, 0x00, 0x00, 0x00}));

        Emul8::Api::Result<Emul8::Api::ExecutionRule> ruleResult = Emul8::Api::ExecutionRule::Create(
            Emul8::Api::EExecutionEvent::BEFORE_INSTRUCTION,
            {addressCondition, registerCondition, memoryCondition},
            {registerAction, patchAction});
        Require(ruleResult.IsSuccess(), "typed condition rule creation failed");

        const std::shared_ptr<const Emul8::Api::ExecutionRuleSet> ruleSet = std::make_shared<Emul8::Api::ExecutionRuleSet>(
            std::vector<Emul8::Api::ExecutionRule>{std::move(ruleResult).TakeValue()});
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithExecutionRuleSet(ruleSet);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        auto request = Emul8::Api::InvocationRequest();
        request.targetAddress = functionDAddress;
        auto initialCpuState = Emul8::Api::X64CpuState();
        initialCpuState.rax = 1;
        request.initialCpuState = initialCpuState;
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> invocationResult = cpu->BeginInvocation(request);
        Require(invocationResult.IsSuccess(), "typed condition invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> invocation = std::move(invocationResult).TakeValue();
        const Emul8::Api::InvocationResult result = invocation->Run();
        Require(result.stopReason == Emul8::Api::EInvocationStopReason::RETURNED, "typed condition invocation did not return");
        Require(result.cpuState.rax == 42, "typed conditions did not select the patch action");
    }

    void TestRedirectedCallContinuation()
    {
        constexpr std::uint64_t functionEAddress = 0x0000000000103100;
        constexpr std::uint64_t functionFAddress = 0x0000000000103200;
        constexpr std::uint64_t functionGAddress = 0x0000000000103300;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();
        const std::shared_ptr<const Emul8::Api::IExecutionCondition> targetCondition =
            std::make_shared<Emul8::Api::CallTargetCondition>(functionFAddress);
        const std::shared_ptr<const Emul8::Api::IExecutionAction> redirectAction =
            std::make_shared<Emul8::Api::RedirectCallAction>(functionGAddress);
        const std::shared_ptr<const Emul8::Api::IExecutionAction> replacementAction =
            std::make_shared<Emul8::Api::ReplaceCallAction>(redirectAction);

        Emul8::Api::Result<Emul8::Api::ExecutionRule> ruleResult = Emul8::Api::ExecutionRule::Create(
            Emul8::Api::EExecutionEvent::BEFORE_CALL,
            {targetCondition},
            {replacementAction});
        Require(ruleResult.IsSuccess(), "redirect rule creation failed");
        const std::shared_ptr<const Emul8::Api::ExecutionRuleSet> ruleSet = std::make_shared<Emul8::Api::ExecutionRuleSet>(
            std::vector<Emul8::Api::ExecutionRule>{std::move(ruleResult).TakeValue()});
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithExecutionRuleSet(ruleSet);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        auto request = Emul8::Api::InvocationRequest();
        request.targetAddress = functionEAddress;
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> invocationResult = cpu->BeginInvocation(request);
        Require(invocationResult.IsSuccess(), "redirect invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> invocation = std::move(invocationResult).TakeValue();
        const Emul8::Api::InvocationResult result = invocation->Run();
        Require(result.stopReason == Emul8::Api::EInvocationStopReason::RETURNED, "redirected call did not return");
        Require(result.cpuState.rax == 78, "redirected call did not execute the caller continuation");
    }

    void TestExternalCallProvider()
    {
        constexpr std::uint64_t functionEAddress = 0x0000000000103100;
        constexpr std::uint64_t functionFAddress = 0x0000000000103200;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();
        const std::shared_ptr<ReturningExternalCallProvider> externalCallProvider = std::make_shared<ReturningExternalCallProvider>(functionFAddress);
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithExternalCallProvider(externalCallProvider);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        const Emul8::Api::Result<std::uint64_t> result = Emul8::Api::InvokeWin64<std::uint64_t>(*cpu, functionEAddress);
        Require(result.IsSuccess(), "external call provider invocation failed");
        Require(result.Value() == 92, "external call provider did not replace the imported call result");
        Require(externalCallProvider->WasCalled(), "external call provider was not dispatched");
    }

    void TestWindowsEnvironmentProviders()
    {
        const Emul8::Adapters::Windows::CurrentProcessWindowsEnvironmentProvider currentProvider;
        const Emul8::Api::Result<std::optional<std::uint64_t>> currentPebResult = currentProvider.GetProcessEnvironmentBlockAddress();
        const Emul8::Api::Result<std::optional<std::uint64_t>> currentTebResult = currentProvider.GetThreadEnvironmentBlockAddress();
        Require(currentPebResult.IsSuccess() && currentPebResult.Value().has_value(), "current PEB provider returned no address");
        Require(currentTebResult.IsSuccess() && currentTebResult.Value().has_value(), "current TEB provider returned no address");

        const Emul8::Adapters::Windows::RemoteProcessWindowsEnvironmentProvider remoteProvider(0x12345000, 0x12346000);
        const Emul8::Api::Result<std::optional<std::uint64_t>> remotePebResult = remoteProvider.GetProcessEnvironmentBlockAddress();
        const Emul8::Api::Result<std::optional<std::uint64_t>> remoteTebResult = remoteProvider.GetThreadEnvironmentBlockAddress();
        Require(remotePebResult.IsSuccess() && remotePebResult.Value() == std::optional<std::uint64_t>(0x12345000), "remote PEB address was not preserved");
        Require(remoteTebResult.IsSuccess() && remoteTebResult.Value() == std::optional<std::uint64_t>(0x12346000), "remote TEB address was not preserved");
    }

    void TestWindowsImportCatalog()
    {
        const std::shared_ptr<Emul8::Adapters::Windows::CurrentProcessMemoryProvider> memoryProvider =
            std::make_shared<Emul8::Adapters::Windows::CurrentProcessMemoryProvider>();
        const std::uint64_t moduleBaseAddress = reinterpret_cast<std::uint64_t>(GetModuleHandleW(nullptr));
        Require(moduleBaseAddress != 0, "test module base lookup failed");

        const Emul8::Adapters::Windows::WindowsImportCatalog catalog(*memoryProvider, moduleBaseAddress);
        const Emul8::Api::Result<std::vector<Emul8::Adapters::Windows::ImportInfo>> importsResult = catalog.Enumerate();
        Require(importsResult.IsSuccess(), "import catalog enumeration failed");
        Require(!importsResult.Value().empty(), "import catalog returned no imports for the test executable");

        const Emul8::Adapters::Windows::ImportInfo& firstImport = importsResult.Value().front();
        const Emul8::Api::Result<std::optional<Emul8::Adapters::Windows::ImportInfo>> importAddressResult =
            catalog.FindByImportAddress(firstImport.importAddress);
        Require(importAddressResult.IsSuccess() && importAddressResult.Value().has_value(), "import address lookup failed");
        Require(importAddressResult.Value()->importAddress == firstImport.importAddress, "import address lookup returned the wrong entry");

        const Emul8::Api::Result<std::vector<Emul8::Adapters::Windows::ImportInfo>> resolvedAddressResult =
            catalog.FindByResolvedAddress(firstImport.resolvedAddress);
        Require(resolvedAddressResult.IsSuccess(), "resolved import address lookup failed");
        bool resolvedEntryFound = false;
        for (const Emul8::Adapters::Windows::ImportInfo& importInfo : resolvedAddressResult.Value())
        {
            if (importInfo.importAddress == firstImport.importAddress)
                resolvedEntryFound = true;
        }
        Require(resolvedEntryFound, "resolved import address lookup omitted the selected entry");
    }

    void TestWindowsModuleCatalog()
    {
        constexpr std::uint64_t wireBaseAddress = 0x0000000000500000;
        constexpr std::uint64_t ldrAddress = wireBaseAddress + 0x1000;
        constexpr std::uint64_t listHeadAddress = ldrAddress + 0x20;
        constexpr std::uint64_t entryAddress = wireBaseAddress + 0x2000;
        constexpr std::uint64_t linkAddress = entryAddress + 0x10;
        constexpr std::uint64_t baseNameAddress = wireBaseAddress + 0x3000;
        constexpr std::uint64_t fullPathAddress = wireBaseAddress + 0x3100;

        std::vector<std::byte> memory(0x4000);
        StoreUnsigned64(memory, 0x18, ldrAddress);
        StoreUnsigned64(memory, 0x1020, linkAddress);
        StoreUnsigned64(memory, 0x1028, linkAddress);
        StoreUnsigned64(memory, 0x2000 + 0x10, listHeadAddress);
        StoreUnsigned64(memory, 0x2000 + 0x18, listHeadAddress);
        StoreUnsigned64(memory, 0x2000 + 0x30, 0x0000000140000000);
        StoreUnsigned64(memory, 0x2000 + 0x48 + 0x8, fullPathAddress);
        StoreUnsigned64(memory, 0x2000 + 0x58 + 0x8, baseNameAddress);
        const std::wstring baseName = L"fixture.dll";
        const std::wstring fullPath = L"C:\\fixture\\fixture.dll";
        StoreBytes(memory, 0x3000, std::vector<std::byte>(reinterpret_cast<const std::byte*>(baseName.data()), reinterpret_cast<const std::byte*>(baseName.data()) + baseName.size() * sizeof(wchar_t)));
        StoreBytes(memory, 0x3100, std::vector<std::byte>(reinterpret_cast<const std::byte*>(fullPath.data()), reinterpret_cast<const std::byte*>(fullPath.data()) + fullPath.size() * sizeof(wchar_t)));
        std::uint16_t baseNameLength = static_cast<std::uint16_t>(baseName.size() * sizeof(wchar_t));
        std::uint16_t fullPathLength = static_cast<std::uint16_t>(fullPath.size() * sizeof(wchar_t));
        std::memcpy(memory.data() + 0x2000 + 0x48, &fullPathLength, sizeof(fullPathLength));
        std::memcpy(memory.data() + 0x2000 + 0x4a, &fullPathLength, sizeof(fullPathLength));
        std::memcpy(memory.data() + 0x2000 + 0x58, &baseNameLength, sizeof(baseNameLength));
        std::memcpy(memory.data() + 0x2000 + 0x5a, &baseNameLength, sizeof(baseNameLength));

        const std::shared_ptr<BufferMemoryProvider> provider = std::make_shared<BufferMemoryProvider>();
        provider->AddRegion(wireBaseAddress, std::move(memory), Emul8::Api::EMemoryPermission::READ | Emul8::Api::EMemoryPermission::WRITE);
        const Emul8::Adapters::Windows::WindowsModuleCatalog catalog(*provider, wireBaseAddress);
        const Emul8::Api::Result<std::optional<Emul8::Adapters::Windows::ModuleInfo>> moduleResult = catalog.FindByName(L"FIXTURE.DLL");
        Require(moduleResult.IsSuccess() && moduleResult.Value().has_value(), "module catalog did not find the explicit fixture module");
        Require(moduleResult.Value()->baseAddress == 0x0000000140000000, "module catalog returned the wrong module base");
        Require(moduleResult.Value()->fullPath == fullPath, "module catalog returned the wrong module path");
    }

    void TestMemoryProfileValidation()
    {
        Emul8::Api::MemoryProfileBuilder builder;
        Require(builder.AddSparseOverlay(7, Emul8::Api::AddressRange(0x500000, 0x20)).IsSuccess(), "first overlap binding creation failed");
        Require(builder.AddCopyOnWrite(7, Emul8::Api::AddressRange(0x500010, 0x20)).IsSuccess(), "second overlap binding creation failed");
        const Emul8::Api::Result<Emul8::Api::MemoryProfile> profileResult = builder.Build();
        Require(!profileResult.IsSuccess(), "equal-priority overlap was accepted");
        Require(profileResult.Failure().code == Emul8::Api::EErrorCode::INVALID_ARGUMENT, "overlap returned the wrong error");

        Emul8::Api::MemoryProfileBuilder invalidAliasBuilder;
        Require(!invalidAliasBuilder.AddAlias(1, Emul8::Api::AddressRange(0x600000, 0x10), nullptr, 0).IsSuccess(), "null alias provider was accepted");

        const Emul8::Adapters::Windows::RemoteProcessMemoryProvider invalidRemoteProvider(nullptr);
        std::array<std::byte, 1> byte = { };
        const Emul8::Api::Result<void> invalidRemoteReadResult = invalidRemoteProvider.ReadMemory(0x1000, byte);
        Require(!invalidRemoteReadResult.IsSuccess(), "invalid remote process handle was accepted");
        Require(invalidRemoteReadResult.Failure().code == Emul8::Api::EErrorCode::MISSING_COMPONENT, "invalid remote handle returned the wrong error");
    }

    void TestRemoteProcessExecution()
    {
        constexpr std::uint64_t markerValue = 0x1122334455667788ull;
        RemoteFixtureProcess fixture;
        const std::shared_ptr<Emul8::Adapters::Windows::RemoteProcessMemoryProvider> provider =
            std::make_shared<Emul8::Adapters::Windows::RemoteProcessMemoryProvider>(fixture.GetProcessHandle());

        LPVOID remoteBuffer = VirtualAllocEx(fixture.GetProcessHandle(), nullptr, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        Require(remoteBuffer != nullptr, "remote fixture buffer allocation failed");

        std::array<std::byte, sizeof(std::uint64_t)> markerAddressBytes = { };
        const std::uint64_t remoteBufferAddress = reinterpret_cast<std::uint64_t>(remoteBuffer);
        std::memcpy(markerAddressBytes.data(), &remoteBufferAddress, sizeof(remoteBufferAddress));
        Require(provider->WriteMemory(fixture.GetMarkerAddress(), markerAddressBytes).IsSuccess(), "remote control address write failed");

        Emul8::Api::Result<Emul8::Api::ComponentProfile> profileResult = Emul8::Api::ComponentProfile::Create(provider);
        Require(profileResult.IsSuccess(), "remote component profile creation failed");
        const Emul8::Api::ComponentProfile profile = std::move(profileResult).TakeValue();
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        const Emul8::Api::Result<std::uint64_t> result = Emul8::Api::InvokeWin64<std::uint64_t>(
            *cpu,
            fixture.GetFunctionAddress(),
            remoteBuffer);
        Require(result.IsSuccess(), "remote process invocation failed");
        Require(result.Value() == markerValue, "remote process invocation returned the wrong marker");

        std::array<std::byte, sizeof(std::uint64_t)> remoteBytes = { };
        Require(provider->ReadMemory(remoteBufferAddress, remoteBytes).IsSuccess(), "remote marker read failed");
        std::uint64_t observedValue = 0;
        std::memcpy(&observedValue, remoteBytes.data(), sizeof(observedValue));
        Require(observedValue == markerValue, "remote provider did not observe the guest write");
        Require(fixture.WaitForVerification(), "remote fixture did not observe its memory marker");
        Require(fixture.ReadOutput().find("verified") != std::string::npos, "remote fixture verification output was missing");
    }

    void TestPausedContextEdit()
    {
        constexpr std::uint64_t functionDAddress = 0x0000000000103000;
        constexpr std::uint64_t returnSentinelAddress = 0x0000000071000000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();
        const std::shared_ptr<const Emul8::Api::IExecutionCondition> condition =
            std::make_shared<Emul8::Api::InstructionAddressCondition>(functionDAddress);
        const std::shared_ptr<const Emul8::Api::IExecutionAction> pauseAction =
            std::make_shared<Emul8::Api::PauseExecutionAction>();
        Emul8::Api::Result<Emul8::Api::ExecutionRule> ruleResult = Emul8::Api::ExecutionRule::Create(
            Emul8::Api::EExecutionEvent::BEFORE_INSTRUCTION,
            {condition},
            {pauseAction});
        Require(ruleResult.IsSuccess(), "context edit rule creation failed");
        const std::shared_ptr<const Emul8::Api::ExecutionRuleSet> ruleSet = std::make_shared<Emul8::Api::ExecutionRuleSet>(
            std::vector<Emul8::Api::ExecutionRule>{std::move(ruleResult).TakeValue()});
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithExecutionRuleSet(ruleSet);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        auto request = Emul8::Api::InvocationRequest();
        request.targetAddress = functionDAddress;
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> invocationResult = cpu->BeginInvocation(request);
        Require(invocationResult.IsSuccess(), "context edit invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> invocation = std::move(invocationResult).TakeValue();
        const Emul8::Api::InvocationResult pauseResult = invocation->Run();
        Require(pauseResult.state == Emul8::Api::EInvocationState::PAUSED, "context edit invocation did not pause");
        Require(invocation->SetRegister(Emul8::Api::EX64Register::RAX, 123).IsSuccess(), "paused RAX edit failed");
        Require(invocation->SetRegister(Emul8::Api::EX64Register::RIP, returnSentinelAddress).IsSuccess(), "paused RIP edit failed");
        const Emul8::Api::InvocationResult result = invocation->Resume();
        Require(result.stopReason == Emul8::Api::EInvocationStopReason::RETURNED, "edited paused context did not return");
        Require(result.cpuState.rax == 123, "edited paused register was not preserved");
    }

    void TestSyscallContext()
    {
        constexpr std::uint64_t syscallFunctionAddress = 0x0000000000103400;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();
        const std::shared_ptr<HandledSystemCallProvider> systemCallProvider = std::make_shared<HandledSystemCallProvider>();
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithSystemCallProvider(systemCallProvider);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        auto request = Emul8::Api::InvocationRequest();
        request.targetAddress = syscallFunctionAddress;
        auto initialCpuState = Emul8::Api::X64CpuState();
        initialCpuState.rax = 7;
        initialCpuState.rflags = 0x246;
        request.initialCpuState = initialCpuState;
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> invocationResult = cpu->BeginInvocation(request);
        Require(invocationResult.IsSuccess(), "syscall invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> invocation = std::move(invocationResult).TakeValue();
        const Emul8::Api::InvocationResult result = invocation->Run();
        Require(result.stopReason == Emul8::Api::EInvocationStopReason::RETURNED, "handled syscall did not return");
        Require(result.cpuState.rax == syscallFunctionAddress + 2, "syscall return RIP was not placed in RCX");
        Require(result.cpuState.r11 == initialCpuState.rflags, "syscall did not preserve pre-syscall flags in R11");
        Require(systemCallProvider->GetServiceNumber() == 7, "syscall provider received the wrong service number");
    }

    void TestWideStore()
    {
        constexpr std::uint64_t wideStoreFunctionAddress = 0x0000000000103500;
        constexpr std::uint64_t wideDataAddress = 0x0000000000210000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();

        auto request = Emul8::Api::InvocationRequest();
        request.targetAddress = wideStoreFunctionAddress;
        request.callFrame.registerAssignments.push_back({Emul8::Api::EX64Register::RCX, wideDataAddress});
        auto vectorAssignment = Emul8::Api::VectorRegisterAssignment();
        vectorAssignment.registerId = Emul8::Api::EX64VectorRegister::XMM0;
        for (std::size_t byteIndex = 0; byteIndex < vectorAssignment.value.bytes.size(); ++byteIndex)
            vectorAssignment.value.bytes[byteIndex] = static_cast<std::byte>(byteIndex + 1);
        request.callFrame.vectorRegisterAssignments.push_back(vectorAssignment);

        const Emul8::Api::ComponentProfile profile = MakeProfile(provider);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> invocationResult = cpu->BeginInvocation(request);
        Require(invocationResult.IsSuccess(), "wide store invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> invocation = std::move(invocationResult).TakeValue();
        const Emul8::Api::InvocationResult result = invocation->Run();
        Require(result.stopReason == Emul8::Api::EInvocationStopReason::RETURNED, "wide store did not return");

        std::array<std::byte, 16> actualBytes = { };
        Require(provider->ReadMemory(wideDataAddress, actualBytes).IsSuccess(), "wide store result could not be read");
        for (std::size_t byteIndex = 0; byteIndex < actualBytes.size(); ++byteIndex)
            Require(actualBytes[byteIndex] == static_cast<std::byte>(byteIndex + 1), "wide store lost bytes");
    }

    void TestCopyOnWriteIsolation()
    {
        constexpr std::uint64_t copyOnWriteFunctionAddress = 0x0000000000103600;
        constexpr std::uint64_t functionCAddress = 0x0000000000102000;
        constexpr std::uint64_t dataAddress = 0x0000000000200000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();

        Emul8::Api::MemoryProfileBuilder builder;
        Require(builder.AddCopyOnWrite(10, Emul8::Api::AddressRange(dataAddress, sizeof(std::uint64_t))).IsSuccess(), "copy-on-write binding creation failed");
        Emul8::Api::Result<Emul8::Api::MemoryProfile> memoryProfileResult = builder.Build();
        Require(memoryProfileResult.IsSuccess(), "copy-on-write profile build failed");
        const std::shared_ptr<const Emul8::Api::MemoryProfile> memoryProfile =
            std::make_shared<Emul8::Api::MemoryProfile>(std::move(memoryProfileResult).TakeValue());
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithMemoryProfile(memoryProfile);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        auto writeRequest = Emul8::Api::InvocationRequest();
        writeRequest.targetAddress = copyOnWriteFunctionAddress;
        writeRequest.callFrame.registerAssignments.push_back({Emul8::Api::EX64Register::RCX, dataAddress});
        writeRequest.callFrame.registerAssignments.push_back({Emul8::Api::EX64Register::RDX, 123});
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> writeInvocationResult = cpu->BeginInvocation(writeRequest);
        Require(writeInvocationResult.IsSuccess(), "copy-on-write write invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> writeInvocation = std::move(writeInvocationResult).TakeValue();
        const Emul8::Api::InvocationResult writeResult = writeInvocation->Run();
        Require(writeResult.stopReason == Emul8::Api::EInvocationStopReason::RETURNED, "copy-on-write write did not return");
        Require(writeResult.cpuState.rax == 123, "copy-on-write write did not affect the current invocation");

        std::array<std::byte, sizeof(std::uint64_t)> providerBytes = { };
        Require(provider->ReadMemory(dataAddress, providerBytes).IsSuccess(), "copy-on-write provider read failed");
        std::uint64_t providerValue = 0;
        std::memcpy(&providerValue, providerBytes.data(), sizeof(providerValue));
        Require(providerValue == 7, "copy-on-write mutated the base provider");

        const Emul8::Api::Result<std::uint64_t> secondResult = Emul8::Api::InvokeWin64<std::uint64_t>(*cpu, functionCAddress);
        Require(secondResult.IsSuccess(), "copy-on-write second invocation failed");
        Require(secondResult.Value() == 7, "copy-on-write state leaked into a second invocation");
    }

    void TestForwardWriteFreshnessAndFailure()
    {
        constexpr std::uint64_t dataAddress = 0x0000000000200000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);
        auto request = Emul8::Api::InvocationRequest();
        request.targetAddress = 0x0000000000102000;
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> invocationResult = cpu->BeginInvocation(request);
        Require(invocationResult.IsSuccess(), "forward write invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> invocation = std::move(invocationResult).TakeValue();

        std::array<std::byte, sizeof(std::uint64_t)> firstBytes = { };
        const std::uint64_t firstValue = 11;
        std::memcpy(firstBytes.data(), &firstValue, sizeof(firstValue));
        Require(invocation->WriteMemory(dataAddress, firstBytes, Emul8::Api::EMirrorWriteMode::FORWARD).IsSuccess(), "forward write failed");

        const std::uint64_t secondValue = 13;
        std::memcpy(firstBytes.data(), &secondValue, sizeof(secondValue));
        Require(provider->WriteMemory(dataAddress, firstBytes).IsSuccess(), "external refresh write failed");
        std::array<std::byte, sizeof(std::uint64_t)> actualBytes = { };
        Require(invocation->ReadMemory(dataAddress, actualBytes).IsSuccess(), "fresh forward read failed");
        std::uint64_t actualValue = 0;
        std::memcpy(&actualValue, actualBytes.data(), sizeof(actualValue));
        Require(actualValue == 13, "forward write left a stale local patch");

        provider->FailNextWrite();
        const std::uint64_t failedValue = 17;
        std::memcpy(firstBytes.data(), &failedValue, sizeof(failedValue));
        Require(!invocation->WriteMemory(dataAddress, firstBytes, Emul8::Api::EMirrorWriteMode::FORWARD).IsSuccess(), "failed forward write was accepted");
        Require(invocation->ReadMemory(dataAddress, actualBytes).IsSuccess(), "post-failure read failed");
        std::memcpy(&actualValue, actualBytes.data(), sizeof(actualValue));
        Require(actualValue == 13, "failed forward write changed the effective memory");
    }

    void TestGuestReadRefreshesProvider()
    {
        constexpr std::uint64_t dynamicReadFunctionAddress = 0x0000000000103700;
        constexpr std::uint64_t dataAddress = 0x0000000000200000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();
        const std::shared_ptr<bool> changed = std::make_shared<bool>(false);
        const std::shared_ptr<const Emul8::Api::IExecutionCondition> condition =
            std::make_shared<Emul8::Api::MemoryPatternCondition>(dataAddress, MakeBytes({7, 0, 0, 0, 0, 0, 0, 0}));
        const std::shared_ptr<const Emul8::Api::IExecutionAction> updateAction =
            std::make_shared<Emul8::Api::CallbackExecutionAction>(
                [provider, changed](Emul8::Api::IExecutionControl&, const Emul8::Api::ExecutionSnapshot&)
                {
                    std::array<std::byte, sizeof(std::uint64_t)> bytes = { };
                    const std::uint64_t value = 23;
                    std::memcpy(bytes.data(), &value, sizeof(value));
                    *changed = true;
                    return provider->WriteMemory(dataAddress, bytes);
                });
        Emul8::Api::Result<Emul8::Api::ExecutionRule> ruleResult = Emul8::Api::ExecutionRule::Create(
            Emul8::Api::EExecutionEvent::BEFORE_MEMORY_READ,
            {condition},
            {updateAction});
        Require(ruleResult.IsSuccess(), "guest refresh rule creation failed");
        const std::shared_ptr<const Emul8::Api::ExecutionRuleSet> ruleSet = std::make_shared<Emul8::Api::ExecutionRuleSet>(
            std::vector<Emul8::Api::ExecutionRule>{std::move(ruleResult).TakeValue()});
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithExecutionRuleSet(ruleSet);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);
        const Emul8::Api::Result<std::uint64_t> result = Emul8::Api::InvokeWin64<std::uint64_t>(*cpu, dynamicReadFunctionAddress);
        Require(result.IsSuccess(), "guest provider refresh invocation failed");
        Require(result.Value() == 23, "guest read used stale mapped data");
        Require(*changed, "guest refresh action did not run");
    }

    void TestRestartProviderData()
    {
        constexpr std::uint64_t functionAddress = 0x0000000000102000;
        constexpr std::uint64_t dataAddress = 0x0000000000200000;
        const auto provider = MakeProvider();
        const auto cpu = MakeCpu(MakeProfile(provider));
        auto request = Emul8::Api::InvocationRequest();
        request.targetAddress = functionAddress;
        auto freshResult = cpu->BeginInvocation(request);
        Require(freshResult.IsSuccess(), "fresh invocation creation failed");
        auto fresh = std::move(freshResult).TakeValue();
        request.retainProviderData = true;
        auto retainedResult = cpu->BeginInvocation(request);
        Require(retainedResult.IsSuccess(), "retained invocation creation failed");
        auto retained = std::move(retainedResult).TakeValue();

        Require(!retained->Restart().IsSuccess(), "restart accepted an invocation that had never run");
        for (auto* invocation : {fresh.get(), retained.get()})
        {
            const auto result = invocation->Run();
            Require(result.stopReason == Emul8::Api::EInvocationStopReason::RETURNED && result.cpuState.rax == 7,
                "first execution did not return the original provider value");
        }

        const auto updatedBytes = MakeBytes({23, 0, 0, 0, 0, 0, 0, 0});
        Require(provider->WriteMemory(dataAddress, updatedBytes).IsSuccess(), "provider update failed");
        Require(fresh->Restart().IsSuccess(), "fresh restart failed");
        Require(retained->Restart().IsSuccess(), "retained restart failed");
        const auto freshRun = fresh->Run();
        const auto retainedRun = retained->Run();
        Require(freshRun.stopReason == Emul8::Api::EInvocationStopReason::RETURNED && freshRun.cpuState.rax == 23,
            "default restart reused stale data");
        Require(retainedRun.stopReason == Emul8::Api::EInvocationStopReason::RETURNED && retainedRun.cpuState.rax == 7,
            "retained restart lost original provider data");

        Require(retained->FlushData().IsSuccess(), "provider data flush failed");
        Require(retained->Restart().IsSuccess(), "restart after flush failed");
        const auto flushedRun = retained->Run();
        Require(flushedRun.stopReason == Emul8::Api::EInvocationStopReason::RETURNED && flushedRun.cpuState.rax == 23,
            "flush did not refresh provider data");
    }

    void TestWin64BooleanReturn()
    {
        constexpr std::uint64_t functionAddress = 0x0000000000400000;
        const auto provider = MakeProvider();
        provider->AddRegion(functionAddress, MakeBytes({0xb8, 0x00, 0x01, 0x00, 0x00, 0xc3, 0xb8, 0x01, 0x01, 0x00, 0x00, 0xc3}),
            Emul8::Api::EMemoryPermission::READ | Emul8::Api::EMemoryPermission::EXECUTE);
        const auto cpu = MakeCpu(MakeProfile(provider));
        const auto falseResult = Emul8::Api::InvokeWin64<bool>(*cpu, functionAddress);
        const auto trueResult = Emul8::Api::InvokeWin64<bool>(*cpu, functionAddress + 6);
        Require(falseResult.IsSuccess() && !falseResult.Value(), "upper RAX bits turned a false AL into true");
        Require(trueResult.IsSuccess() && trueResult.Value(), "nonzero AL did not return true");
    }

    void TestDeniedAccessAndNonExecutableFetch()
    {
        constexpr std::uint64_t dataAddress = 0x0000000000200000;
        constexpr std::uint64_t nonExecutableAddress = 0x0000000000400000;
        const std::shared_ptr<BufferMemoryProvider> provider = MakeProvider();
        provider->AddRegion(nonExecutableAddress, MakeBytes({0x48, 0xc7, 0xc0, 0x01, 0x00, 0x00, 0x00, 0xc3}), Emul8::Api::EMemoryPermission::READ);

        Emul8::Api::MemoryProfileBuilder builder;
        Require(builder.AddSparseOverlay(10, Emul8::Api::AddressRange(dataAddress, sizeof(std::uint64_t)), { }, Emul8::Api::EMirrorWriteMode::DENY).IsSuccess(), "denied binding creation failed");
        Emul8::Api::Result<Emul8::Api::MemoryProfile> memoryProfileResult = builder.Build();
        Require(memoryProfileResult.IsSuccess(), "denied profile build failed");
        const std::shared_ptr<const Emul8::Api::MemoryProfile> memoryProfile =
            std::make_shared<Emul8::Api::MemoryProfile>(std::move(memoryProfileResult).TakeValue());
        const Emul8::Api::ComponentProfile profile = MakeProfile(provider).WithMemoryProfile(memoryProfile);
        std::unique_ptr<Emul8::Api::ICpu> cpu = MakeCpu(profile);

        auto writeRequest = Emul8::Api::InvocationRequest();
        writeRequest.targetAddress = 0x0000000000102000;
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> writeInvocationResult = cpu->BeginInvocation(writeRequest);
        Require(writeInvocationResult.IsSuccess(), "denied write invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> writeInvocation = std::move(writeInvocationResult).TakeValue();
        std::array<std::byte, sizeof(std::uint64_t)> bytes = { };
        const std::uint64_t value = 19;
        std::memcpy(bytes.data(), &value, sizeof(value));
        Require(!writeInvocation->WriteMemory(dataAddress, bytes, Emul8::Api::EMirrorWriteMode::FORWARD).IsSuccess(), "denied memory write was accepted");

        auto fetchRequest = Emul8::Api::InvocationRequest();
        fetchRequest.targetAddress = nonExecutableAddress;
        Emul8::Api::Result<std::unique_ptr<Emul8::Api::IInvocation>> fetchInvocationResult = cpu->BeginInvocation(fetchRequest);
        Require(fetchInvocationResult.IsSuccess(), "non-executable invocation creation failed");
        std::unique_ptr<Emul8::Api::IInvocation> fetchInvocation = std::move(fetchInvocationResult).TakeValue();
        const Emul8::Api::InvocationResult fetchResult = fetchInvocation->Run();
        Require(fetchResult.state == Emul8::Api::EInvocationState::FAULTED, "non-executable fetch was accepted");
        Require(fetchResult.error.has_value(), "non-executable fetch did not report an error");
        Require(fetchResult.error->code == Emul8::Api::EErrorCode::MEMORY_DENIED, "non-executable fetch reported the wrong error");
    }
}

int main()
{
    const auto tests = std::array<std::pair<const char*, std::function<void()>>, 20>{
        std::pair{"nested concrete call", TestNestedConcreteCall},
        std::pair{"memory replacement", TestMemoryReplacement},
        std::pair{"patch pause resume", TestPatchPauseAndResume},
        std::pair{"typed conditions", TestTypedConditions},
        std::pair{"redirected call continuation", TestRedirectedCallContinuation},
        std::pair{"external call provider", TestExternalCallProvider},
        std::pair{"windows environment providers", TestWindowsEnvironmentProviders},
        std::pair{"windows import catalog", TestWindowsImportCatalog},
        std::pair{"windows module catalog", TestWindowsModuleCatalog},
        std::pair{"memory profile validation", TestMemoryProfileValidation},
        std::pair{"paused context edit", TestPausedContextEdit},
        std::pair{"syscall context", TestSyscallContext},
        std::pair{"wide store", TestWideStore},
        std::pair{"copy on write isolation", TestCopyOnWriteIsolation},
        std::pair{"forward write freshness", TestForwardWriteFreshnessAndFailure},
        std::pair{"guest provider refresh", TestGuestReadRefreshesProvider},
        std::pair{"denied access and non executable fetch", TestDeniedAccessAndNonExecutableFetch},
        std::pair{"restart provider data", TestRestartProviderData},
        std::pair{"Win64 boolean return", TestWin64BooleanReturn},
        std::pair{"remote process execution", TestRemoteProcessExecution} };

    for (const auto& [name, test] : tests)
    {
        try
        {
            test();
        }
        catch (const std::exception& exception)
        {
            std::cerr << name << ": " << exception.what() << '\n';
            return 1;
        }
    }

    return 0;
}
