#include "UnicornCpu.h"

#include "../../Core/MemorySpace.h"

#include <Emul8/Spi/IExecutionObserver.h>
#include <Zydis/Zydis.h>
#include <unicorn/unicorn.h>
#include <unicorn/x86.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <exception>
#include <limits>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace Emul8::Adapters::Unicorn
{
    namespace
    {
        [[nodiscard]] int ToUnicornRegister(Api::EX64Register registerId)
        {
            switch (registerId)
            {
            case Api::EX64Register::RAX:
                return UC_X86_REG_RAX;
            case Api::EX64Register::RBX:
                return UC_X86_REG_RBX;
            case Api::EX64Register::RCX:
                return UC_X86_REG_RCX;
            case Api::EX64Register::RDX:
                return UC_X86_REG_RDX;
            case Api::EX64Register::RSI:
                return UC_X86_REG_RSI;
            case Api::EX64Register::RDI:
                return UC_X86_REG_RDI;
            case Api::EX64Register::RBP:
                return UC_X86_REG_RBP;
            case Api::EX64Register::RSP:
                return UC_X86_REG_RSP;
            case Api::EX64Register::R8:
                return UC_X86_REG_R8;
            case Api::EX64Register::R9:
                return UC_X86_REG_R9;
            case Api::EX64Register::R10:
                return UC_X86_REG_R10;
            case Api::EX64Register::R11:
                return UC_X86_REG_R11;
            case Api::EX64Register::R12:
                return UC_X86_REG_R12;
            case Api::EX64Register::R13:
                return UC_X86_REG_R13;
            case Api::EX64Register::R14:
                return UC_X86_REG_R14;
            case Api::EX64Register::R15:
                return UC_X86_REG_R15;
            case Api::EX64Register::RIP:
                return UC_X86_REG_RIP;
            case Api::EX64Register::RFLAGS:
                return UC_X86_REG_EFLAGS;
            case Api::EX64Register::FS_BASE:
                return UC_X86_REG_FS_BASE;
            case Api::EX64Register::GS_BASE:
                return UC_X86_REG_GS_BASE;
            }

            return UC_X86_REG_RAX;
        }

        [[nodiscard]] int ToUnicornVectorRegister(Api::EX64VectorRegister registerId)
        {
            switch (registerId)
            {
            case Api::EX64VectorRegister::XMM0:
                return UC_X86_REG_XMM0;
            case Api::EX64VectorRegister::XMM1:
                return UC_X86_REG_XMM1;
            case Api::EX64VectorRegister::XMM2:
                return UC_X86_REG_XMM2;
            case Api::EX64VectorRegister::XMM3:
                return UC_X86_REG_XMM3;
            case Api::EX64VectorRegister::XMM4:
                return UC_X86_REG_XMM4;
            case Api::EX64VectorRegister::XMM5:
                return UC_X86_REG_XMM5;
            case Api::EX64VectorRegister::XMM6:
                return UC_X86_REG_XMM6;
            case Api::EX64VectorRegister::XMM7:
                return UC_X86_REG_XMM7;
            case Api::EX64VectorRegister::XMM8:
                return UC_X86_REG_XMM8;
            case Api::EX64VectorRegister::XMM9:
                return UC_X86_REG_XMM9;
            case Api::EX64VectorRegister::XMM10:
                return UC_X86_REG_XMM10;
            case Api::EX64VectorRegister::XMM11:
                return UC_X86_REG_XMM11;
            case Api::EX64VectorRegister::XMM12:
                return UC_X86_REG_XMM12;
            case Api::EX64VectorRegister::XMM13:
                return UC_X86_REG_XMM13;
            case Api::EX64VectorRegister::XMM14:
                return UC_X86_REG_XMM14;
            case Api::EX64VectorRegister::XMM15:
                return UC_X86_REG_XMM15;
            }

            return UC_X86_REG_XMM0;
        }

        [[nodiscard]] Api::Error MakeUnicornError(uc_err error, std::uint64_t address = 0)
        {
            return Api::MakeError(
                Api::EErrorCode::EXECUTION_FAULT,
                uc_strerror(error),
                address == 0 ? std::nullopt : std::optional<std::uint64_t>(address));
        }

        class UnicornInvocation final : public Api::IInvocation, public Api::IExecutionControl
        {
        public:
            static Api::Result<std::unique_ptr<Api::IInvocation>> Create(
                const Api::ComponentProfile& componentProfile,
                const Api::InvocationMemoryLayout& memoryLayout,
                const Api::ExecutionLimits& executionLimits,
                const Api::InvocationRequest& request)
            {
                std::unique_ptr<UnicornInvocation> invocation(
                    new UnicornInvocation(componentProfile, memoryLayout, executionLimits, request));
                const Api::Result<void> initializeResult = invocation->Initialize();
                if (!initializeResult)
                    return Api::Result<std::unique_ptr<Api::IInvocation>>::Failure(initializeResult.Failure());

                return Api::Result<std::unique_ptr<Api::IInvocation>>::Success(std::move(invocation));
            }

            ~UnicornInvocation() override
            {
                if (m_engine)
                    uc_close(m_engine);
            }

            Api::InvocationResult Run() override
            {
                if (m_state != Api::EInvocationState::READY)
                    return BuildResult();

                m_state = Api::EInvocationState::RUNNING;
                m_runningSince = std::chrono::steady_clock::now();
                m_hasRunningSince = true;
                return Execute();
            }

            Api::InvocationResult Resume() override
            {
                if (m_state != Api::EInvocationState::PAUSED)
                    return BuildResult();

                m_state = Api::EInvocationState::RUNNING;
                m_runningSince = std::chrono::steady_clock::now();
                m_hasRunningSince = true;
                return Execute();
            }

            Api::Result<void> Restart() override
            {
                if (m_state != Api::EInvocationState::RETURNED &&
                    m_state != Api::EInvocationState::STOPPED &&
                    m_state != Api::EInvocationState::FAULTED)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_STATE, "Only a completed invocation can restart"));
                }

                const auto completed = m_state == Api::EInvocationState::RETURNED;
                m_state = Api::EInvocationState::FAULTED;
                m_stopReason = Api::EInvocationStopReason::FAULTED;
                m_error.reset();
                const auto failure = [this](const Api::Error& error)
                {
                    SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, error);
                    return Api::Result<void>::Failure(error);
                };
                for (auto page = m_pages.begin(); page != m_pages.end();)
                {
                    if (page->second.executable ||
                        (completed && m_request.retainProviderData && !page->second.m_transientWrites &&
                        !m_dirtyDataPages.contains(page->first) && !m_memorySpace.IsInvocationLocalPage(page->first)))
                    {
                        ++page;
                        continue;
                    }

                    const auto pageAddress = page->first;
                    const auto unmapResult = uc_mem_unmap(m_engine, pageAddress, Api::MemoryPageSize);
                    if (unmapResult != UC_ERR_OK)
                        return failure(MakeUnicornError(unmapResult, pageAddress));

                    page = m_pages.erase(page);
                }
                m_memorySpace.Reset();
                if (m_request.executionObserver)
                    m_request.executionObserver->ExternalStateChange();

                m_observedBlockSize = 0;
                m_observedInstruction = false;
                m_pendingMemoryWrites.clear();
                m_currentCpuState = { };
                m_activeEvent.reset();
                m_controlRequest = Api::EInvocationControlRequest::NONE;
                m_redirectAddress.reset();
                m_currentInstructionPointer = 0;
                m_currentInstructionSize = 0;
                m_executedInstructions = 0;
                m_restartRequested = false;
                m_hasRunningSince = false;
                m_runningSince = { };
                m_accumulatedRunningTime = { };

                const auto haltInstruction = std::array<std::byte, 1>{static_cast<std::byte>(0xf4)};
                const auto sentinelWriteResult = m_memorySpace.WriteGuestMemory(m_memoryLayout.returnSentinelAddress, haltInstruction);
                if (!sentinelWriteResult)
                    return failure(sentinelWriteResult.Failure());

                const auto frameResult = BuildCallFrame();
                if (!frameResult)
                    return failure(frameResult.Failure());

                for (auto& [pageAddress, page] : m_pages)
                {
                    if (page.executable && (page.m_transientWrites || m_memorySpace.IsInvocationLocalPage(pageAddress, false)))
                    {
                        const auto refreshResult = RefreshPage(pageAddress);
                        if (!refreshResult)
                            return failure(refreshResult.Failure());

                        page.m_transientWrites = false;
                    }
                }
                m_dirtyDataPages.clear();
                const auto sentinelResult = EnsureExecutablePage(m_memoryLayout.returnSentinelAddress, 1);
                if (!sentinelResult)
                    return failure(sentinelResult.Failure());

                m_state = Api::EInvocationState::READY;
                m_stopReason = Api::EInvocationStopReason::NONE;
                return Api::Result<void>::Success();
            }

            Api::InvocationResult GetResult() const override
            {
                return BuildResult();
            }

            Api::Result<void> ReadMemory(std::uint64_t address, std::span<std::byte> destination) const override
            {
                return m_memorySpace.ReadMemory(address, destination);
            }

            Api::Result<void> WriteMemory(std::uint64_t address, std::span<const std::byte> source, Api::EMirrorWriteMode writeMode) override
            {
                const Api::Result<void> writeResult = m_memorySpace.WriteMemory(address, source, writeMode);
                if (!writeResult)
                    return writeResult;

                if (m_request.executionObserver && !source.empty())
                    m_request.executionObserver->ExternalStateChange();

                MarkRetainedDataDirty(address, source.size());
                return RefreshDataAfterMemoryChange(address, source.size());
            }

            Api::Result<void> PatchMemory(std::uint64_t address, std::span<const std::byte> source, Api::EMirrorWriteMode writeMode) override
            {
                const Api::Result<void> patchResult = m_memorySpace.PatchMemory(address, source, writeMode, true);
                if (!patchResult)
                    return patchResult;

                if (m_request.executionObserver && !source.empty())
                    m_request.executionObserver->ExternalStateChange();

                MarkRetainedDataDirty(address, source.size(), true);
                const Api::Result<void> refreshResult = RefreshAfterMemoryChange(address, source.size());
                if (!refreshResult)
                    return refreshResult;

                if (m_state == Api::EInvocationState::RUNNING && OverlapsCurrentInstruction(address, source.size()))
                {
                    m_restartRequested = true;
                    uc_emu_stop(m_engine);
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> InvalidateCode(std::uint64_t address, std::uint64_t size) override
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                m_memorySpace.InvalidateCode(address, size);
                if (m_request.executionObserver)
                    m_request.executionObserver->ExternalStateChange();

                const std::uint64_t firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const std::uint64_t lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (std::uint64_t pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    const auto page = m_pages.find(pageAddress);
                    if (page != m_pages.end())
                    {
                        const Api::Result<void> cacheResult = InvalidateTranslationPage(pageAddress);
                        if (!cacheResult)
                            return cacheResult;

                        const auto unmapResult = uc_mem_unmap(m_engine, pageAddress, Api::MemoryPageSize);
                        if (unmapResult != UC_ERR_OK)
                            return Api::Result<void>::Failure(MakeUnicornError(unmapResult, pageAddress));

                        m_pages.erase(page);
                        if (m_state == Api::EInvocationState::RUNNING && m_currentInstructionPointer >= pageAddress &&
                            m_currentInstructionPointer - pageAddress < Api::MemoryPageSize)
                        {
                            m_restartRequested = true;
                            uc_emu_stop(m_engine);
                        }
                    }

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> FlushData() override
            {
                if (m_state == Api::EInvocationState::RUNNING)
                    return Api::Result<void>::Failure(Api::MakeError(Api::EErrorCode::INVALID_STATE, "Cannot flush data during execution"));

                for (auto page = m_pages.begin(); page != m_pages.end();)
                {
                    if (page->second.executable || m_memorySpace.IsInvocationLocalPage(page->first))
                    {
                        ++page;
                        continue;
                    }

                    const auto unmapResult = uc_mem_unmap(m_engine, page->first, Api::MemoryPageSize);
                    if (unmapResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(unmapResult, page->first));

                    page = m_pages.erase(page);
                }
                m_memorySpace.FlushProviderData();
                if (m_request.executionObserver)
                    m_request.executionObserver->ExternalStateChange();

                return Api::Result<void>::Success();
            }

            Api::X64CpuState GetCpuState() const override
            {
                return m_currentCpuState;
            }

            Api::Result<void> SetCpuState(const Api::X64CpuState& cpuState) override
            {
                if (m_state != Api::EInvocationState::READY &&
                    m_state != Api::EInvocationState::PAUSED &&
                    m_state != Api::EInvocationState::RUNNING)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_STATE, "The CPU state cannot be changed after invocation termination"));
                }

                const Api::Result<void> writeResult = WriteCpuState(cpuState);
                if (!writeResult)
                    return writeResult;

                m_currentCpuState = cpuState;
                if (m_request.executionObserver)
                    m_request.executionObserver->ExternalStateChange();

                return Api::Result<void>::Success();
            }

            Api::Result<void> SetRegister(Api::EX64Register registerId, std::uint64_t value) override
            {
                if (m_state != Api::EInvocationState::READY &&
                    m_state != Api::EInvocationState::PAUSED &&
                    m_state != Api::EInvocationState::RUNNING)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_STATE, "A register cannot be changed after invocation termination"));
                }

                const uc_err writeResult = uc_reg_write(m_engine, ToUnicornRegister(registerId), &value);
                if (writeResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(writeResult, m_currentInstructionPointer));

                m_currentCpuState.SetRegister(registerId, value);
                if (m_request.executionObserver && registerId != Api::EX64Register::RIP)
                    m_request.executionObserver->ExternalStateChange();

                return Api::Result<void>::Success();
            }

            Api::EInvocationControlRequest GetPendingControlRequest() const override
            {
                return m_controlRequest;
            }

            Api::Result<void> RequestPause() override
            {
                if (m_state != Api::EInvocationState::RUNNING)
                    return Api::Result<void>::Failure(Api::MakeError(Api::EErrorCode::INVALID_STATE, "PAUSE requires a running invocation"));

                m_controlRequest = Api::EInvocationControlRequest::PAUSE;
                return Api::Result<void>::Success();
            }

            Api::Result<void> RequestStop() override
            {
                if (m_state != Api::EInvocationState::RUNNING)
                    return Api::Result<void>::Failure(Api::MakeError(Api::EErrorCode::INVALID_STATE, "STOP requires a running invocation"));

                m_controlRequest = Api::EInvocationControlRequest::STOP;
                return Api::Result<void>::Success();
            }

            Api::Result<void> SkipCurrentInstruction() override
            {
                if (IsMemoryEvent())
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_STATE, "Memory events cannot skip a partially executing instruction", m_currentInstructionPointer));
                }

                if (m_currentInstructionSize == 0)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_STATE, "There is no current instruction to skip"));
                }

                m_controlRequest = Api::EInvocationControlRequest::SKIP_INSTRUCTION;
                return Api::Result<void>::Success();
            }

            Api::Result<void> RedirectCurrentInstruction(std::uint64_t address) override
            {
                if (IsMemoryEvent())
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_STATE, "Memory events cannot redirect a partially executing instruction", m_currentInstructionPointer));
                }

                m_redirectAddress = address;
                m_controlRequest = m_activeEvent == Api::EExecutionEvent::BEFORE_CALL
                    ? Api::EInvocationControlRequest::REDIRECT_CALL
                    : Api::EInvocationControlRequest::REDIRECT_INSTRUCTION;
                return Api::Result<void>::Success();
            }

            Api::Result<void> RedirectCurrentCall(std::uint64_t address) override
            {
                if (m_activeEvent != Api::EExecutionEvent::BEFORE_CALL)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_STATE, "A call redirect requires a call event", m_currentInstructionPointer));
                }

                m_redirectAddress = address;
                m_controlRequest = Api::EInvocationControlRequest::REDIRECT_CALL;
                return Api::Result<void>::Success();
            }

        private:
            struct DecodedInstruction final
            {
                std::array<std::byte, 15> bytes = { };
                ZydisDecodedInstruction instruction = { };
                std::array<ZydisDecodedOperand, ZYDIS_MAX_OPERAND_COUNT> operands = { };
            };

            struct PageState final
            {
                bool executable = false;
                bool m_transientWrites = false;
            };

            struct PendingMemoryWrite final
            {
                std::uint64_t address = 0;
                std::uint32_t size = 0;
            };

            UnicornInvocation(
                Api::ComponentProfile componentProfile,
                Api::InvocationMemoryLayout memoryLayout,
                Api::ExecutionLimits executionLimits,
                Api::InvocationRequest request)
                : m_componentProfile(std::move(componentProfile)),
                  m_memoryLayout(std::move(memoryLayout)),
                  m_executionLimits(executionLimits),
                  m_request(std::move(request)),
                  m_memorySpace(m_componentProfile.GetMemoryProvider(), m_componentProfile.GetMemoryProfile(), m_request.retainProviderData)
            {
                const auto& memoryProfile = m_componentProfile.GetMemoryProfile();
                if (!memoryProfile || !m_componentProfile.GetExecutionRuleSet()->GetRules().empty() ||
                    m_componentProfile.GetExternalCallProvider() || m_componentProfile.GetSystemCallProvider() || m_request.executionObserver)
                    return;

                const auto& bindings = memoryProfile->GetBindings();
                const auto completePermissions = Api::EMemoryPermission::READ | Api::EMemoryPermission::WRITE | Api::EMemoryPermission::EXECUTE;
                const auto flatMemory = std::find_if(bindings.begin(), bindings.end(), [completePermissions](const auto& binding)
                {
                    return binding.kind == Api::EMemoryBindingKind::COPY_ON_WRITE && binding.permissionOverride == completePermissions &&
                        binding.targetRange.address == 0 && binding.targetRange.size == (std::numeric_limits<std::uint64_t>::max)();
                });
                m_fastExecution = flatMemory != bindings.end() && std::all_of(bindings.begin(), bindings.end(), [completePermissions](const auto& binding)
                {
                    return binding.kind != Api::EMemoryBindingKind::ALIAS && binding.permissionOverride == completePermissions;
                });
            }

            Api::Result<void> Initialize()
            {
                const Api::Result<void> layoutResult = ValidateMemoryLayout();
                if (!layoutResult)
                    return layoutResult;

                const uc_err openResult = uc_open(UC_ARCH_X86, UC_MODE_64, &m_engine);
                if (openResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(openResult));

                const Api::Result<void> hookResult = InstallHooks();
                if (!hookResult)
                    return hookResult;

                const Api::Result<void> localRangeResult = AddInvocationLocalRanges();
                if (!localRangeResult)
                    return localRangeResult;

                const Api::Result<void> frameResult = BuildCallFrame();
                if (!frameResult)
                    return frameResult;

                const Api::Result<void> sentinelResult = EnsureExecutablePage(m_memoryLayout.returnSentinelAddress, 1);
                if (!sentinelResult)
                    return sentinelResult;

                return Api::Result<void>::Success();
            }

            Api::Result<void> ValidateMemoryLayout() const
            {
                if (!m_memoryLayout.stackRange.IsValid() || m_memoryLayout.stackRange.size < 0x40)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "The invocation stack range is invalid", m_memoryLayout.stackRange.address));
                }

                if (m_memoryLayout.returnSentinelAddress == 0)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "A nonzero return sentinel address is required"));
                }

                const auto sentinelRange = Api::AddressRange(
                    Api::AlignDown(m_memoryLayout.returnSentinelAddress, Api::MemoryPageSize),
                    Api::MemoryPageSize);
                if (!sentinelRange.IsValid() || sentinelRange.Overlaps(m_memoryLayout.stackRange))
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "The return sentinel page overlaps the stack", m_memoryLayout.returnSentinelAddress));
                }

                if (m_memoryLayout.scratchRange.has_value())
                {
                    if (!m_memoryLayout.scratchRange->IsValid())
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "The scratch range is invalid", m_memoryLayout.scratchRange->address));
                    }

                    if (m_memoryLayout.scratchRange->Overlaps(m_memoryLayout.stackRange) || m_memoryLayout.scratchRange->Overlaps(sentinelRange))
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "The scratch range overlaps another invocation-local range", m_memoryLayout.scratchRange->address));
                    }
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> InstallHooks()
            {
                auto hook = uc_hook();
                auto hookResult = UC_ERR_OK;
                if (!m_fastExecution)
                {
                    hookResult = uc_hook_add(
                        m_engine,
                        &hook,
                        UC_HOOK_CODE,
                        reinterpret_cast<void*>(CodeHook),
                        this,
                        1,
                        0);
                    if (hookResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(hookResult));
                }

                hookResult = uc_hook_add(
                    m_engine,
                    &hook,
                    m_fastExecution ? UC_HOOK_MEM_WRITE : UC_HOOK_MEM_FETCH | UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE,
                    reinterpret_cast<void*>(MemoryHook),
                    this,
                    1,
                    0);
                if (hookResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(hookResult));

                hookResult = uc_hook_add(
                    m_engine,
                    &hook,
                    UC_HOOK_MEM_FETCH_UNMAPPED | UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED |
                        UC_HOOK_MEM_FETCH_PROT | UC_HOOK_MEM_READ_PROT | UC_HOOK_MEM_WRITE_PROT,
                    reinterpret_cast<void*>(InvalidMemoryHook),
                    this,
                    1,
                    0);
                if (hookResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(hookResult));

                if (m_request.executionObserver)
                {
                    hookResult = uc_hook_add(m_engine, &hook, UC_HOOK_BLOCK, reinterpret_cast<void*>(BlockHook), this, 1, 0);
                    if (hookResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(hookResult));

                    hookResult = uc_hook_add(m_engine, &hook, UC_HOOK_MEM_READ_AFTER, reinterpret_cast<void*>(MemoryHook), this, 1, 0);
                    if (hookResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(hookResult));
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> AddInvocationLocalRanges()
            {
                Api::Result<void> rangeResult = m_memorySpace.AddLocalRange(
                    m_memoryLayout.stackRange,
                    Api::EMemoryPermission::READ | Api::EMemoryPermission::WRITE);
                if (!rangeResult)
                    return rangeResult;

                if (m_memoryLayout.scratchRange.has_value())
                {
                    rangeResult = m_memorySpace.AddLocalRange(
                        *m_memoryLayout.scratchRange,
                        Api::EMemoryPermission::READ | Api::EMemoryPermission::WRITE);
                    if (!rangeResult)
                        return rangeResult;
                }

                const auto sentinelRange = Api::AddressRange(
                    Api::AlignDown(m_memoryLayout.returnSentinelAddress, Api::MemoryPageSize),
                    Api::MemoryPageSize);
                rangeResult = m_memorySpace.AddLocalRange(
                    sentinelRange,
                    Api::EMemoryPermission::READ | Api::EMemoryPermission::WRITE | Api::EMemoryPermission::EXECUTE);
                if (!rangeResult)
                    return rangeResult;

                const auto haltInstruction = std::array<std::byte, 1>{ static_cast<std::byte>(0xf4) };
                return m_memorySpace.WriteGuestMemory(m_memoryLayout.returnSentinelAddress, haltInstruction);
            }

            Api::Result<void> BuildCallFrame()
            {
                auto cpuState = Api::X64CpuState();
                if (m_request.initialCpuState.has_value())
                    cpuState = *m_request.initialCpuState;
                else
                    cpuState.rflags = 0x202;

                if (const std::shared_ptr<Spi::IWindowsEnvironmentProvider>& environmentProvider = m_componentProfile.GetWindowsEnvironmentProvider())
                {
                    const Api::Result<std::optional<std::uint64_t>> tebResult = environmentProvider->GetThreadEnvironmentBlockAddress();
                    if (!tebResult)
                        return Api::Result<void>::Failure(tebResult.Failure());

                    if (tebResult.Value().has_value() && cpuState.gsBase == 0)
                        cpuState.gsBase = *tebResult.Value();
                }

                const std::uint64_t alignedStackTop = Api::AlignDown(
                    m_memoryLayout.stackRange.address + m_memoryLayout.stackRange.size,
                    16);
                if (alignedStackTop < m_memoryLayout.stackRange.address + sizeof(std::uint64_t))
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "The stack range cannot hold a return address", m_memoryLayout.stackRange.address));
                }

                std::uint64_t requiredFrameSize = 0x28;
                for (const Api::StackWrite& stackWrite : m_request.callFrame.stackWrites)
                {
                    if (stackWrite.bytes.empty())
                        continue;

                    if (stackWrite.offset > (std::numeric_limits<std::uint64_t>::max)() - stackWrite.bytes.size())
                        return Api::Result<void>::Failure(Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "A stack argument extent overflows"));

                    requiredFrameSize = (std::max)(requiredFrameSize, stackWrite.offset + stackWrite.bytes.size());
                }

                const std::uint64_t availableStackSize = alignedStackTop - m_memoryLayout.stackRange.address;
                if (requiredFrameSize > availableStackSize || requiredFrameSize > (std::numeric_limits<std::uint64_t>::max)() - 7)
                    return Api::Result<void>::Failure(Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "The invocation stack cannot hold the call frame"));

                const std::uint64_t alignedArgumentSize = Api::AlignUp(requiredFrameSize - sizeof(std::uint64_t), 16);
                if (alignedArgumentSize > availableStackSize - sizeof(std::uint64_t))
                    return Api::Result<void>::Failure(Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "The invocation stack cannot hold the aligned call frame"));

                const std::uint64_t stackPointer = alignedStackTop - alignedArgumentSize - sizeof(std::uint64_t);
                if (!m_memoryLayout.stackRange.Contains(stackPointer, sizeof(std::uint64_t)))
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "The initial stack pointer is outside the stack range", stackPointer));
                }

                std::array<std::byte, sizeof(std::uint64_t)> returnAddressBytes = { };
                std::memcpy(returnAddressBytes.data(), &m_memoryLayout.returnSentinelAddress, returnAddressBytes.size());
                Api::Result<void> writeResult = m_memorySpace.WriteGuestMemory(stackPointer, returnAddressBytes);
                if (!writeResult)
                    return writeResult;

                for (const Api::StackWrite& stackWrite : m_request.callFrame.stackWrites)
                {
                    if (stackWrite.bytes.empty())
                        continue;

                    if (stackWrite.offset > (std::numeric_limits<std::uint64_t>::max)() - stackPointer)
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "A stack argument address overflows", stackPointer));
                    }

                    const std::uint64_t stackAddress = stackPointer + stackWrite.offset;
                    if (!m_memoryLayout.stackRange.Contains(stackAddress, stackWrite.bytes.size()))
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "A stack argument is outside the invocation stack", stackAddress));
                    }

                    writeResult = m_memorySpace.WriteGuestMemory(stackAddress, stackWrite.bytes);
                    if (!writeResult)
                        return writeResult;
                }

                for (const Api::RegisterAssignment& assignment : m_request.callFrame.registerAssignments)
                {
                    if (assignment.registerId == Api::EX64Register::RSP || assignment.registerId == Api::EX64Register::RIP)
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "A raw call frame cannot assign RSP or RIP"));
                    }

                    cpuState.SetRegister(assignment.registerId, assignment.value);
                }

                for (const Api::VectorRegisterAssignment& assignment : m_request.callFrame.vectorRegisterAssignments)
                    cpuState.SetVectorRegister(assignment.registerId, assignment.value);

                cpuState.rsp = stackPointer;
                cpuState.rip = m_request.targetAddress;
                m_currentCpuState = cpuState;
                return WriteCpuState(cpuState);
            }

            Api::InvocationResult Execute()
            {
                if (m_fastExecution)
                    return ExecuteFast();

                while (m_state == Api::EInvocationState::RUNNING)
                {
                    if (HasTimedOut())
                    {
                        SetTerminalState(Api::EInvocationState::STOPPED, Api::EInvocationStopReason::TIME_BUDGET_EXCEEDED, std::nullopt);
                        break;
                    }

                    const Api::Result<void> stateResult = SynchronizeCpuState();
                    if (!stateResult)
                        break;

                    const std::size_t instructionCount = RemainingInstructionCount();
                    const std::uint64_t timeout = RemainingTimeoutMicroseconds();
                    m_restartRequested = false;
                    const uc_err executionResult = uc_emu_start(m_engine, m_currentCpuState.rip, 0, timeout, instructionCount);
                    if (m_request.executionObserver && m_observedInstruction)
                    {
                        std::uint64_t nextAddress = 0;
                        const bool instructionLimitReached = executionResult == UC_ERR_OK &&
                            m_state == Api::EInvocationState::RUNNING && !m_restartRequested && instructionCount != 0 &&
                            m_executionLimits.maximumInstructions != 0 && m_executedInstructions >= m_executionLimits.maximumInstructions &&
                            uc_reg_read(m_engine, UC_X86_REG_RIP, &nextAddress) == UC_ERR_OK &&
                            nextAddress != m_currentInstructionPointer;
                        if (instructionLimitReached)
                            m_request.executionObserver->ConfirmMemoryWrite();

                        m_request.executionObserver->EndInstruction(nextAddress, instructionLimitReached);
                        m_observedInstruction = false;
                    }

                    m_observedBlockSize = 0;

                    const Api::Result<void> pendingWriteResult = FlushPendingMemoryWrites();
                    if (!pendingWriteResult)
                        break;

                    const Api::Result<void> synchronizeResult = SynchronizeCpuState();
                    if (!synchronizeResult)
                        break;

                    if (m_state != Api::EInvocationState::RUNNING)
                        break;

                    if (m_restartRequested)
                        continue;

                    std::size_t unicornTimedOut = 0;
                    const uc_err timeoutQueryResult = uc_query(m_engine, UC_QUERY_TIMEOUT, &unicornTimedOut);
                    if (timeoutQueryResult != UC_ERR_OK)
                    {
                        SetTerminalState(
                            Api::EInvocationState::FAULTED,
                            Api::EInvocationStopReason::FAULTED,
                            MakeUnicornError(timeoutQueryResult, m_currentCpuState.rip));
                        break;
                    }

                    if (unicornTimedOut != 0 || HasTimedOut())
                    {
                        SetTerminalState(Api::EInvocationState::STOPPED, Api::EInvocationStopReason::TIME_BUDGET_EXCEEDED, std::nullopt);
                        break;
                    }

                    if (executionResult != UC_ERR_OK)
                    {
                        SetTerminalState(
                            Api::EInvocationState::FAULTED,
                            Api::EInvocationStopReason::FAULTED,
                            MakeUnicornError(executionResult, m_currentCpuState.rip));
                        break;
                    }

                    if (m_executionLimits.maximumInstructions != 0 && m_executedInstructions >= m_executionLimits.maximumInstructions)
                    {
                        SetTerminalState(Api::EInvocationState::STOPPED, Api::EInvocationStopReason::INSTRUCTION_BUDGET_EXCEEDED, std::nullopt);
                        break;
                    }

                    SetTerminalState(
                        Api::EInvocationState::FAULTED,
                        Api::EInvocationStopReason::FAULTED,
                        Api::MakeError(Api::EErrorCode::EXECUTION_FAULT, "Unicorn stopped without a terminal execution event", m_currentCpuState.rip));
                }

                return BuildResult();
            }

            Api::InvocationResult ExecuteFast()
            {
                const std::size_t instructionCount = RemainingInstructionCount();
                const std::uint64_t timeout = RemainingTimeoutMicroseconds();
                const uc_err executionResult = uc_emu_start(
                    m_engine, m_currentCpuState.rip, m_memoryLayout.returnSentinelAddress, timeout, instructionCount);

                const Api::Result<void> pendingWriteResult = FlushPendingMemoryWrites();
                if (!pendingWriteResult)
                    return BuildResult();

                const Api::Result<void> synchronizeResult = SynchronizeCpuState();
                if (!synchronizeResult)
                    return BuildResult();

                if (executionResult != UC_ERR_OK)
                {
                    if (m_state != Api::EInvocationState::RUNNING)
                        return BuildResult();

                    SetTerminalState(
                        Api::EInvocationState::FAULTED,
                        Api::EInvocationStopReason::FAULTED,
                        MakeUnicornError(executionResult, m_currentCpuState.rip));
                    return BuildResult();
                }

                std::size_t unicornTimedOut = 0;
                const uc_err timeoutQueryResult = uc_query(m_engine, UC_QUERY_TIMEOUT, &unicornTimedOut);
                if (timeoutQueryResult != UC_ERR_OK)
                {
                    SetTerminalState(
                        Api::EInvocationState::FAULTED,
                        Api::EInvocationStopReason::FAULTED,
                        MakeUnicornError(timeoutQueryResult, m_currentCpuState.rip));
                    return BuildResult();
                }

                if (unicornTimedOut != 0 || HasTimedOut())
                {
                    SetTerminalState(Api::EInvocationState::STOPPED, Api::EInvocationStopReason::TIME_BUDGET_EXCEEDED, std::nullopt);
                    return BuildResult();
                }

                if (m_currentCpuState.rip == m_memoryLayout.returnSentinelAddress)
                    SetTerminalState(Api::EInvocationState::RETURNED, Api::EInvocationStopReason::RETURNED, std::nullopt);
                else
                    SetTerminalState(Api::EInvocationState::STOPPED, Api::EInvocationStopReason::INSTRUCTION_BUDGET_EXCEEDED, std::nullopt);

                return BuildResult();
            }

            [[nodiscard]] Api::InvocationResult BuildResult() const
            {
                return Api::InvocationResult(m_state, m_stopReason, m_currentCpuState, m_error, m_executedInstructions);
            }

            [[nodiscard]] bool HasTimedOut() const
            {
                if (m_executionLimits.timeoutMicroseconds == 0)
                    return false;

                return RunningElapsedMicroseconds() >= m_executionLimits.timeoutMicroseconds;
            }

            [[nodiscard]] std::uint64_t RemainingTimeoutMicroseconds() const
            {
                if (m_executionLimits.timeoutMicroseconds == 0)
                    return 0;

                const std::uint64_t elapsedMicroseconds = RunningElapsedMicroseconds();
                if (elapsedMicroseconds == 0)
                    return m_executionLimits.timeoutMicroseconds;

                if (elapsedMicroseconds >= m_executionLimits.timeoutMicroseconds)
                    return 1;

                return m_executionLimits.timeoutMicroseconds - elapsedMicroseconds;
            }

            [[nodiscard]] std::uint64_t RunningElapsedMicroseconds() const
            {
                std::chrono::microseconds elapsed = m_accumulatedRunningTime;
                if (m_hasRunningSince)
                    elapsed += std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - m_runningSince);

                if (elapsed.count() <= 0)
                    return 0;

                return static_cast<std::uint64_t>(elapsed.count());
            }

            [[nodiscard]] std::size_t RemainingInstructionCount() const
            {
                if (m_executionLimits.maximumInstructions == 0)
                    return 0;

                const std::uint64_t remainingInstructions = m_executionLimits.maximumInstructions > m_executedInstructions
                    ? m_executionLimits.maximumInstructions - m_executedInstructions
                    : 1;
                return static_cast<std::size_t>(std::min<std::uint64_t>(
                    remainingInstructions,
                    static_cast<std::uint64_t>((std::numeric_limits<std::size_t>::max)())));
            }

            Api::Result<void> SynchronizeCpuState()
            {
                auto cpuState = Api::X64CpuState();
                const Api::Result<void> readResult = ReadCpuState(cpuState);
                if (!readResult)
                {
                    SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, readResult.Failure());
                    return readResult;
                }

                m_currentCpuState = cpuState;
                return Api::Result<void>::Success();
            }

            Api::Result<void> ReadCpuState(Api::X64CpuState& cpuState) const
            {
                const auto generalRegisters = std::array<std::pair<Api::EX64Register, std::uint64_t*>, 20>{
                    std::pair{Api::EX64Register::RAX, &cpuState.rax},
                    std::pair{Api::EX64Register::RBX, &cpuState.rbx},
                    std::pair{Api::EX64Register::RCX, &cpuState.rcx},
                    std::pair{Api::EX64Register::RDX, &cpuState.rdx},
                    std::pair{Api::EX64Register::RSI, &cpuState.rsi},
                    std::pair{Api::EX64Register::RDI, &cpuState.rdi},
                    std::pair{Api::EX64Register::RBP, &cpuState.rbp},
                    std::pair{Api::EX64Register::RSP, &cpuState.rsp},
                    std::pair{Api::EX64Register::R8, &cpuState.r8},
                    std::pair{Api::EX64Register::R9, &cpuState.r9},
                    std::pair{Api::EX64Register::R10, &cpuState.r10},
                    std::pair{Api::EX64Register::R11, &cpuState.r11},
                    std::pair{Api::EX64Register::R12, &cpuState.r12},
                    std::pair{Api::EX64Register::R13, &cpuState.r13},
                    std::pair{Api::EX64Register::R14, &cpuState.r14},
                    std::pair{Api::EX64Register::R15, &cpuState.r15},
                    std::pair{Api::EX64Register::RIP, &cpuState.rip},
                    std::pair{Api::EX64Register::RFLAGS, &cpuState.rflags},
                    std::pair{Api::EX64Register::FS_BASE, &cpuState.fsBase},
                    std::pair{Api::EX64Register::GS_BASE, &cpuState.gsBase} };

                for (const auto& [registerId, value] : generalRegisters)
                {
                    const uc_err readResult = uc_reg_read(m_engine, ToUnicornRegister(registerId), value);
                    if (readResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(readResult, m_currentInstructionPointer));
                }

                for (std::size_t registerIndex = 0; registerIndex < cpuState.xmm.size(); ++registerIndex)
                {
                    const uc_err readResult = uc_reg_read(
                        m_engine,
                        ToUnicornVectorRegister(static_cast<Api::EX64VectorRegister>(registerIndex)),
                        cpuState.xmm[registerIndex].bytes.data());
                    if (readResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(readResult, m_currentInstructionPointer));
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> WriteCpuState(const Api::X64CpuState& cpuState) const
            {
                const auto generalRegisters = std::array<std::pair<Api::EX64Register, const std::uint64_t*>, 20>{
                    std::pair{Api::EX64Register::RAX, &cpuState.rax},
                    std::pair{Api::EX64Register::RBX, &cpuState.rbx},
                    std::pair{Api::EX64Register::RCX, &cpuState.rcx},
                    std::pair{Api::EX64Register::RDX, &cpuState.rdx},
                    std::pair{Api::EX64Register::RSI, &cpuState.rsi},
                    std::pair{Api::EX64Register::RDI, &cpuState.rdi},
                    std::pair{Api::EX64Register::RBP, &cpuState.rbp},
                    std::pair{Api::EX64Register::RSP, &cpuState.rsp},
                    std::pair{Api::EX64Register::R8, &cpuState.r8},
                    std::pair{Api::EX64Register::R9, &cpuState.r9},
                    std::pair{Api::EX64Register::R10, &cpuState.r10},
                    std::pair{Api::EX64Register::R11, &cpuState.r11},
                    std::pair{Api::EX64Register::R12, &cpuState.r12},
                    std::pair{Api::EX64Register::R13, &cpuState.r13},
                    std::pair{Api::EX64Register::R14, &cpuState.r14},
                    std::pair{Api::EX64Register::R15, &cpuState.r15},
                    std::pair{Api::EX64Register::RIP, &cpuState.rip},
                    std::pair{Api::EX64Register::RFLAGS, &cpuState.rflags},
                    std::pair{Api::EX64Register::FS_BASE, &cpuState.fsBase},
                    std::pair{Api::EX64Register::GS_BASE, &cpuState.gsBase} };

                for (const auto& [registerId, value] : generalRegisters)
                {
                    const uc_err writeResult = uc_reg_write(m_engine, ToUnicornRegister(registerId), value);
                    if (writeResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(writeResult, m_currentInstructionPointer));
                }

                for (std::size_t registerIndex = 0; registerIndex < cpuState.xmm.size(); ++registerIndex)
                {
                    const uc_err writeResult = uc_reg_write(
                        m_engine,
                        ToUnicornVectorRegister(static_cast<Api::EX64VectorRegister>(registerIndex)),
                        cpuState.xmm[registerIndex].bytes.data());
                    if (writeResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(writeResult, m_currentInstructionPointer));
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> EnsureMapped(std::uint64_t address)
            {
                const std::uint64_t pageAddress = Api::AlignDown(address, Api::MemoryPageSize);
                if (m_pages.contains(pageAddress))
                    return Api::Result<void>::Success();

                m_pages.try_emplace(pageAddress);
                const uc_err mapResult = uc_mem_map(m_engine, pageAddress, Api::MemoryPageSize, UC_PROT_ALL);
                if (mapResult != UC_ERR_OK)
                {
                    m_pages.erase(pageAddress);
                    return Api::Result<void>::Failure(MakeUnicornError(mapResult, pageAddress));
                }

                std::array<std::byte, Api::MemoryPageSize> bytes = { };
                const Api::Result<void> readResult = m_fastExecution
                    ? m_memorySpace.ReadStrictPage(pageAddress, bytes)
                    : m_memorySpace.ReadBestEffort(pageAddress, bytes);
                if (!readResult)
                    return readResult;

                const uc_err writeResult = uc_mem_write(m_engine, pageAddress, bytes.data(), bytes.size());
                if (writeResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(writeResult, pageAddress));

                return Api::Result<void>::Success();
            }

            Api::Result<void> EnsureMappedRange(std::uint64_t address, std::uint64_t size)
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                const std::uint64_t firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const std::uint64_t lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (std::uint64_t pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    const Api::Result<void> mapResult = EnsureMapped(pageAddress);
                    if (!mapResult)
                        return mapResult;

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> EnsureExecutablePage(std::uint64_t address, std::uint32_t accessSize)
            {
                const Api::Result<void> accessResult = m_memorySpace.CheckAccess(
                    address,
                    accessSize,
                    Api::EMemoryAccessType::FETCH);
                if (!accessResult)
                    return accessResult;

                const Api::Result<void> mapResult = EnsureMappedRange(address, accessSize);
                if (!mapResult)
                    return mapResult;

                const std::uint64_t firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const std::uint64_t lastPage = Api::AlignDown(address + accessSize - 1, Api::MemoryPageSize);
                bool requiresRefresh = false;
                for (std::uint64_t pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    if (!m_pages.at(pageAddress).executable)
                        requiresRefresh = true;

                    if (pageAddress == lastPage)
                        break;
                }

                if (!requiresRefresh)
                    return Api::Result<void>::Success();

                std::vector<std::byte> instructionBytes(accessSize);
                const Api::Result<void> readableResult = m_memorySpace.ReadMemory(address, instructionBytes);
                if (!readableResult)
                    return readableResult;

                for (std::uint64_t pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    PageState& page = m_pages.at(pageAddress);
                    if (!page.executable)
                    {
                        const Api::Result<void> refreshResult = RefreshPage(pageAddress);
                        if (!refreshResult)
                            return refreshResult;

                        page.m_transientWrites = m_memorySpace.RetainExecutablePatches(pageAddress, Api::MemoryPageSize) || page.m_transientWrites;
                        page.executable = true;
                    }

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> RefreshAfterMemoryChange(std::uint64_t address, std::uint64_t size)
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                const std::uint64_t firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const std::uint64_t lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (std::uint64_t pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    if (m_pages.contains(pageAddress))
                    {
                        const Api::Result<void> refreshResult = RefreshPage(pageAddress);
                        if (!refreshResult)
                            return refreshResult;

                        if (m_pages.at(pageAddress).executable)
                            m_pages.at(pageAddress).m_transientWrites = m_memorySpace.RetainExecutablePatches(pageAddress, Api::MemoryPageSize) || m_pages.at(pageAddress).m_transientWrites;
                    }

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> RefreshDataAfterMemoryChange(std::uint64_t address, std::uint64_t size)
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                const std::uint64_t firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const std::uint64_t lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (std::uint64_t pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    const auto page = m_pages.find(pageAddress);
                    if (page != m_pages.end() && !page->second.executable)
                    {
                        const Api::Result<void> refreshResult = RefreshPage(pageAddress);
                        if (!refreshResult)
                            return refreshResult;
                    }
                    else if (page != m_pages.end())
                    {
                        const auto start = (std::max)(address, pageAddress);
                        const auto count = (std::min)(size - (start - address), Api::MemoryPageSize - (start - pageAddress));
                        auto bytes = std::array<std::byte, Api::MemoryPageSize>();
                        const auto readResult = m_memorySpace.ReadMemory(start, std::span<std::byte>(bytes).first(static_cast<std::size_t>(count)));
                        if (!readResult)
                            return readResult;

                        const auto writeResult = uc_mem_write(m_engine, start, bytes.data(), static_cast<std::size_t>(count));
                        if (writeResult != UC_ERR_OK)
                            return Api::Result<void>::Failure(MakeUnicornError(writeResult, start));
                    }

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> InvalidateMappedPages(std::uint64_t address, std::uint64_t size)
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                const std::uint64_t firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const std::uint64_t lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (std::uint64_t pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    if (m_pages.contains(pageAddress))
                    {
                        const Api::Result<void> cacheResult = InvalidateTranslationPage(pageAddress);
                        if (!cacheResult)
                            return cacheResult;
                    }

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> RefreshPage(std::uint64_t pageAddress)
            {
                std::array<std::byte, Api::MemoryPageSize> bytes = { };
                const Api::Result<void> readResult = m_fastExecution
                    ? m_memorySpace.ReadStrictPage(pageAddress, bytes)
                    : m_memorySpace.ReadBestEffort(pageAddress, bytes);
                if (!readResult)
                    return readResult;

                const uc_err writeResult = uc_mem_write(m_engine, pageAddress, bytes.data(), bytes.size());
                if (writeResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(writeResult, pageAddress));

                const Api::Result<void> cacheResult = InvalidateTranslationPage(pageAddress);
                if (!cacheResult)
                    return cacheResult;

                return Api::Result<void>::Success();
            }

            Api::Result<void> InvalidateTranslationPage(std::uint64_t pageAddress)
            {
                const std::uint64_t maximumAddress = (std::numeric_limits<std::uint64_t>::max)();
                if (pageAddress > maximumAddress - (Api::MemoryPageSize - 1))
                {
                    const uc_err cacheResult = uc_ctl_flush_tb(m_engine);
                    if (cacheResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(cacheResult, pageAddress));

                    return Api::Result<void>::Success();
                }

                const uc_err cacheResult = uc_ctl_remove_cache(m_engine, pageAddress, pageAddress + Api::MemoryPageSize);
                if (cacheResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(cacheResult, pageAddress));

                return Api::Result<void>::Success();
            }

            Api::Result<void> ValidateAddressRange(std::uint64_t address, std::uint64_t size) const
            {
                if (size == 0)
                    return Api::Result<void>::Success();

                if (address > (std::numeric_limits<std::uint64_t>::max)() - (size - 1))
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "Guest address range overflows", address));
                }

                return Api::Result<void>::Success();
            }

            void MarkMappedTransientWrite(std::uint64_t address, std::uint64_t size)
            {
                if (size == 0)
                    return;

                const auto firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const auto lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (auto pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    const auto page = m_pages.find(pageAddress);
                    if (page != m_pages.end())
                        page->second.m_transientWrites = true;

                    if (pageAddress == lastPage)
                        break;
                }
            }

            void MarkRetainedDataDirty(std::uint64_t address, std::uint64_t size, bool codePublication = false)
            {
                if (!codePublication)
                    MarkMappedTransientWrite(address, size);

                if (!m_request.retainProviderData || size == 0 || m_memorySpace.IsInvocationLocalData(address, size))
                    return;

                const auto firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const auto lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (auto pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    m_dirtyDataPages.insert(pageAddress);
                    if (pageAddress == lastPage)
                        break;
                }
            }

            Api::Result<void> FlushPendingMemoryWrites()
            {
                for (const PendingMemoryWrite& pendingWrite : m_pendingMemoryWrites)
                {
                    std::vector<std::byte> bytes(pendingWrite.size);
                    const uc_err readResult = uc_mem_read(
                        m_engine,
                        pendingWrite.address,
                        bytes.data(),
                        bytes.size());
                    if (readResult != UC_ERR_OK)
                    {
                        const Api::Error error = MakeUnicornError(readResult, pendingWrite.address);
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, error);
                        return Api::Result<void>::Failure(error);
                    }

                    const Api::Result<void> writeResult = m_memorySpace.WriteGuestMemory(pendingWrite.address, bytes);
                    if (!writeResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, writeResult.Failure());
                        return writeResult;
                    }

                    const Api::Result<void> invalidateResult = InvalidateMappedPages(pendingWrite.address, pendingWrite.size);
                    if (!invalidateResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, invalidateResult.Failure());
                        return invalidateResult;
                    }
                }

                m_pendingMemoryWrites.clear();
                return Api::Result<void>::Success();
            }

            void ObserveRedirectedCall(const DecodedInstruction& instruction)
            {
                if (!m_request.executionObserver)
                    return;

                if (m_observedBlockSize != 0 && m_observedBlockAddress == m_currentInstructionPointer)
                    m_request.executionObserver->EnterBlock(m_observedBlockAddress, m_observedBlockSize);

                m_observedBlockSize = 0;
                m_request.executionObserver->BeginInstruction(m_currentInstructionPointer,
                    std::span(instruction.bytes).first(m_currentInstructionSize), Spi::EObservedFlow::REDIRECTED_CALL);
                m_request.executionObserver->ExternalStateChange();
                m_request.executionObserver->EndInstruction(*m_redirectAddress, true);
            }

            void HandleCode(std::uint64_t address, std::uint32_t size)
            {
                if (m_request.executionObserver && m_observedInstruction)
                {
                    m_request.executionObserver->ConfirmMemoryWrite();
                    m_request.executionObserver->EndInstruction(address, true);
                    m_observedInstruction = false;
                }

                m_currentInstructionPointer = address;
                m_currentInstructionSize = size;
                m_controlRequest = Api::EInvocationControlRequest::NONE;
                m_redirectAddress.reset();

                const Api::Result<void> pendingWriteResult = FlushPendingMemoryWrites();
                if (!pendingWriteResult)
                    return;

                if (address == m_memoryLayout.returnSentinelAddress)
                {
                    SetTerminalState(Api::EInvocationState::RETURNED, Api::EInvocationStopReason::RETURNED, std::nullopt);
                    uc_emu_stop(m_engine);
                    return;
                }

                const Api::Result<void> accessResult = m_memorySpace.CheckAccess(
                    address,
                    size,
                    Api::EMemoryAccessType::FETCH);
                if (!accessResult)
                {
                    SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, accessResult.Failure());
                    uc_emu_stop(m_engine);
                    return;
                }

                ++m_executedInstructions;
                if (m_executionLimits.maximumInstructions != 0 && m_executedInstructions > m_executionLimits.maximumInstructions)
                {
                    SetTerminalState(Api::EInvocationState::STOPPED, Api::EInvocationStopReason::INSTRUCTION_BUDGET_EXCEEDED, std::nullopt);
                    uc_emu_stop(m_engine);
                    return;
                }

                const Api::Result<void> stateResult = SynchronizeCpuState();
                if (!stateResult)
                    return;

                const Api::Result<DecodedInstruction> decodeResult = DecodeInstruction(address, size);
                if (!decodeResult)
                {
                    SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, decodeResult.Failure());
                    uc_emu_stop(m_engine);
                    return;
                }

                auto snapshot = Api::ExecutionSnapshot();
                snapshot.event = Api::EExecutionEvent::BEFORE_INSTRUCTION;
                snapshot.cpuState = m_currentCpuState;
                snapshot.instructionPointer = address;
                snapshot.instructionSize = size;

                m_activeEvent = Api::EExecutionEvent::BEFORE_INSTRUCTION;
                if (!DispatchRules(snapshot) || ApplyControlRequest())
                    return;

                const DecodedInstruction& decodedInstruction = decodeResult.Value();
                if (decodedInstruction.instruction.mnemonic == ZYDIS_MNEMONIC_CALL)
                {
                    const Api::Result<std::optional<std::uint64_t>> targetResult = ResolveCallTarget(address, decodedInstruction);
                    if (!targetResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, targetResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    snapshot.event = Api::EExecutionEvent::BEFORE_CALL;
                    snapshot.callTarget = targetResult.Value();
                    m_activeEvent = Api::EExecutionEvent::BEFORE_CALL;
                    if (!DispatchRules(snapshot))
                        return;

                    const bool redirected = m_controlRequest == Api::EInvocationControlRequest::REDIRECT_CALL;
                    if (ApplyControlRequest())
                    {
                        if (redirected && m_restartRequested && m_redirectAddress && m_state == Api::EInvocationState::RUNNING)
                            ObserveRedirectedCall(decodedInstruction);

                        return;
                    }

                    if (snapshot.callTarget.has_value())
                    {
                        const std::shared_ptr<Spi::IExternalCallProvider>& externalCallProvider = m_componentProfile.GetExternalCallProvider();
                        if (externalCallProvider)
                        {
                            const Api::Result<Spi::ExternalCallResponse> responseResult = externalCallProvider->HandleCall(*snapshot.callTarget, *this, snapshot);
                            if (!responseResult)
                            {
                                SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, responseResult.Failure());
                                uc_emu_stop(m_engine);
                                return;
                            }

                            if (responseResult.Value().disposition == Spi::EExternalCallDisposition::RETURN_TO_CALLER)
                                m_controlRequest = Api::EInvocationControlRequest::SKIP_INSTRUCTION;
                            else if (responseResult.Value().disposition == Spi::EExternalCallDisposition::REDIRECT)
                            {
                                m_redirectAddress = responseResult.Value().redirectAddress;
                                m_controlRequest = Api::EInvocationControlRequest::REDIRECT_CALL;
                            }

                            const bool providerRedirected = m_controlRequest == Api::EInvocationControlRequest::REDIRECT_CALL;
                            if (ApplyControlRequest())
                            {
                                if (providerRedirected && m_restartRequested && m_redirectAddress && m_state == Api::EInvocationState::RUNNING)
                                    ObserveRedirectedCall(decodedInstruction);

                                return;
                            }
                        }
                    }
                }
                else if (decodedInstruction.instruction.mnemonic == ZYDIS_MNEMONIC_RET)
                {
                    snapshot.event = Api::EExecutionEvent::BEFORE_RETURN;
                    m_activeEvent = Api::EExecutionEvent::BEFORE_RETURN;
                    if (!DispatchRules(snapshot) || ApplyControlRequest())
                        return;
                }
                else if (decodedInstruction.instruction.mnemonic == ZYDIS_MNEMONIC_SYSCALL)
                {
                    snapshot.event = Api::EExecutionEvent::BEFORE_SYSTEM_CALL;
                    m_activeEvent = Api::EExecutionEvent::BEFORE_SYSTEM_CALL;
                    if (!DispatchRules(snapshot) || ApplyControlRequest())
                        return;

                    const std::shared_ptr<Spi::ISystemCallProvider>& systemCallProvider = m_componentProfile.GetSystemCallProvider();
                    if (!systemCallProvider)
                    {
                        SetTerminalState(
                            Api::EInvocationState::FAULTED,
                            Api::EInvocationStopReason::FAULTED,
                            Api::MakeError(Api::EErrorCode::UNSUPPORTED_SYSTEM_CALL, "No system-call provider is configured", address));
                        uc_emu_stop(m_engine);
                        return;
                    }

                    const std::uint64_t syscallFlags = m_currentCpuState.rflags;
                    const Api::Result<void> returnRegisterResult = SetRegister(
                        Api::EX64Register::RCX,
                        address + size);
                    if (!returnRegisterResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, returnRegisterResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    const Api::Result<void> flagsRegisterResult = SetRegister(
                        Api::EX64Register::R11,
                        syscallFlags);
                    if (!flagsRegisterResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, flagsRegisterResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    const auto systemCallRequest = Spi::SystemCallRequest(m_currentCpuState.rax, address);
                    const Api::Result<bool> systemCallResult = systemCallProvider->HandleSystemCall(systemCallRequest, *this, snapshot);
                    if (!systemCallResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, systemCallResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    if (!systemCallResult.Value())
                    {
                        SetTerminalState(
                            Api::EInvocationState::FAULTED,
                            Api::EInvocationStopReason::FAULTED,
                            Api::MakeError(Api::EErrorCode::UNSUPPORTED_SYSTEM_CALL, "The system-call provider did not handle the syscall", address));
                        uc_emu_stop(m_engine);
                        return;
                    }

                    if (m_controlRequest == Api::EInvocationControlRequest::NONE)
                        m_controlRequest = Api::EInvocationControlRequest::SKIP_INSTRUCTION;

                    if (ApplyControlRequest())
                        return;
                }

                m_activeEvent.reset();
                if (m_request.executionObserver && !m_restartRequested)
                {
                    if (m_observedBlockSize != 0 && m_observedBlockAddress == address)
                        m_request.executionObserver->EnterBlock(address, m_observedBlockSize);

                    m_observedBlockSize = 0;
                    auto flow = Spi::EObservedFlow::LINEAR;
                    if (decodedInstruction.instruction.mnemonic == ZYDIS_MNEMONIC_CALL)
                    {
                        flow = decodedInstruction.operands.front().type == ZYDIS_OPERAND_TYPE_IMMEDIATE
                            ? Spi::EObservedFlow::DIRECT_CALL : Spi::EObservedFlow::INDIRECT_CALL;
                    }
                    else if (decodedInstruction.instruction.meta.category == ZYDIS_CATEGORY_COND_BR)
                        flow = Spi::EObservedFlow::CONDITIONAL_BRANCH;
                    else if (decodedInstruction.instruction.meta.category == ZYDIS_CATEGORY_UNCOND_BR)
                        flow = Spi::EObservedFlow::UNCONDITIONAL_BRANCH;

                    m_request.executionObserver->BeginInstruction(address, std::span(decodedInstruction.bytes).first(size), flow);
                    m_observedInstruction = true;
                }
            }

            void HandleMemory(uc_mem_type accessType, std::uint64_t address, std::uint32_t size, std::uint64_t value)
            {
                if (accessType == UC_MEM_WRITE)
                    MarkMappedTransientWrite(address, size);

                if (size == 0)
                {
                    SetTerminalState(
                        Api::EInvocationState::FAULTED,
                        Api::EInvocationStopReason::FAULTED,
                        Api::MakeError(Api::EErrorCode::INVALID_ARGUMENT, "Unicorn reported a zero-sized memory access", address));
                    uc_emu_stop(m_engine);
                    return;
                }

                if (accessType == UC_MEM_FETCH)
                {
                    const Api::Result<void> fetchResult = EnsureExecutablePage(address, size);
                    if (!fetchResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, fetchResult.Failure());
                        uc_emu_stop(m_engine);
                    }

                    return;
                }

                if (accessType == UC_MEM_READ_AFTER)
                {
                    if (m_observedInstruction)
                    {
                        m_request.executionObserver->ConfirmMemoryWrite();
                        m_request.executionObserver->ReadMemory(address, size, value);
                    }

                    return;
                }

                if (m_request.executionObserver && m_observedInstruction)
                    m_request.executionObserver->ConfirmMemoryWrite();

                if (m_request.executionObserver && m_observedInstruction && accessType == UC_MEM_WRITE)
                    m_request.executionObserver->BeginMemoryWrite(address, size, value);

                const Api::EExecutionEvent event = accessType == UC_MEM_READ
                    ? Api::EExecutionEvent::BEFORE_MEMORY_READ
                    : Api::EExecutionEvent::BEFORE_MEMORY_WRITE;
                m_activeEvent = event;
                m_controlRequest = Api::EInvocationControlRequest::NONE;
                m_redirectAddress.reset();

                const Api::Result<void> stateResult = SynchronizeCpuState();
                if (!stateResult)
                    return;

                auto snapshot = Api::ExecutionSnapshot();
                snapshot.event = event;
                snapshot.cpuState = m_currentCpuState;
                snapshot.instructionPointer = m_currentInstructionPointer;
                snapshot.instructionSize = m_currentInstructionSize;
                snapshot.memoryAccessType = accessType == UC_MEM_READ ? Api::EMemoryAccessType::READ : Api::EMemoryAccessType::WRITE;
                snapshot.memoryAddress = address;
                snapshot.memorySize = size;
                snapshot.memoryValue = value;

                if (!DispatchRules(snapshot) || ApplyControlRequest())
                    return;

                const Api::EMemoryAccessType memoryAccessType = accessType == UC_MEM_READ
                    ? Api::EMemoryAccessType::READ
                    : Api::EMemoryAccessType::WRITE;
                const Api::Result<void> accessResult = m_memorySpace.CheckAccess(address, size, memoryAccessType);
                if (!accessResult)
                {
                    SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, accessResult.Failure());
                    uc_emu_stop(m_engine);
                    return;
                }

                if (accessType == UC_MEM_READ)
                {
                    const Api::Result<void> mapResult = EnsureMappedRange(address, size);
                    if (!mapResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, mapResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    std::vector<std::byte> bytes(size);
                    const Api::Result<void> readResult = m_memorySpace.ReadMemory(address, bytes);
                    if (!readResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, readResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    const uc_err writeResult = uc_mem_write(m_engine, address, bytes.data(), bytes.size());
                    if (writeResult != UC_ERR_OK)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, MakeUnicornError(writeResult, address));
                        uc_emu_stop(m_engine);
                    }
                }
                else
                {
                    m_pendingMemoryWrites.push_back(PendingMemoryWrite(address, size));
                }

                m_activeEvent.reset();
            }

            bool HandleInvalidMemory(uc_mem_type accessType, std::uint64_t address, std::uint32_t size, std::uint64_t)
            {
                const Api::EMemoryAccessType memoryAccessType =
                    accessType == UC_MEM_FETCH_UNMAPPED || accessType == UC_MEM_FETCH_PROT
                    ? Api::EMemoryAccessType::FETCH
                    : accessType == UC_MEM_READ_UNMAPPED || accessType == UC_MEM_READ_PROT
                    ? Api::EMemoryAccessType::READ
                    : Api::EMemoryAccessType::WRITE;
                const Api::Result<void> accessResult = m_memorySpace.CheckAccess(address, size, memoryAccessType);
                if (!accessResult)
                {
                    SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, accessResult.Failure());
                    return false;
                }

                Api::Result<void> mappingResult = Api::Result<void>::Success();
                if (accessType == UC_MEM_FETCH_UNMAPPED || accessType == UC_MEM_FETCH_PROT)
                    mappingResult = EnsureExecutablePage(address, size);
                else
                    mappingResult = EnsureMappedRange(address, size);

                if (mappingResult)
                {
                    if (memoryAccessType == Api::EMemoryAccessType::WRITE)
                        MarkMappedTransientWrite(address, size);

                    return true;
                }

                SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, mappingResult.Failure());
                return false;
            }

            Api::Result<DecodedInstruction> DecodeInstruction(std::uint64_t address, std::uint32_t size) const
            {
                if (size == 0 || size > 15)
                {
                    return Api::Result<DecodedInstruction>::Failure(
                        Api::MakeError(Api::EErrorCode::DECODE_FAILED, "Unicorn reported an invalid x64 instruction length", address));
                }

                auto decodedInstruction = DecodedInstruction();
                const uc_err readResult = uc_mem_read(m_engine, address, decodedInstruction.bytes.data(), size);
                if (readResult != UC_ERR_OK)
                    return Api::Result<DecodedInstruction>::Failure(MakeUnicornError(readResult, address));

                auto decoder = ZydisDecoder();
                const ZyanStatus initializeResult = ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
                if (!ZYAN_SUCCESS(initializeResult))
                {
                    return Api::Result<DecodedInstruction>::Failure(
                        Api::MakeError(Api::EErrorCode::DECODE_FAILED, "Zydis decoder initialization failed", address));
                }

                const ZyanStatus decodeResult = ZydisDecoderDecodeFull(
                    &decoder,
                    decodedInstruction.bytes.data(),
                    size,
                    &decodedInstruction.instruction,
                    decodedInstruction.operands.data());
                if (!ZYAN_SUCCESS(decodeResult))
                {
                    return Api::Result<DecodedInstruction>::Failure(
                        Api::MakeError(Api::EErrorCode::DECODE_FAILED, "Zydis could not decode the Unicorn instruction", address));
                }

                return Api::Result<DecodedInstruction>::Success(std::move(decodedInstruction));
            }

            Api::Result<std::optional<std::uint64_t>> ResolveCallTarget(std::uint64_t address, const DecodedInstruction& decodedInstruction) const
            {
                if (decodedInstruction.instruction.operand_count_visible == 0)
                    return Api::Result<std::optional<std::uint64_t>>::Success(std::nullopt);

                const ZydisDecodedOperand& operand = decodedInstruction.operands[0];
                if (operand.type == ZYDIS_OPERAND_TYPE_IMMEDIATE)
                {
                    if (!operand.imm.is_relative)
                        return Api::Result<std::optional<std::uint64_t>>::Success(operand.imm.value.u);

                    const std::int64_t instructionEnd = static_cast<std::int64_t>(address + decodedInstruction.instruction.length);
                    return Api::Result<std::optional<std::uint64_t>>::Success(
                        static_cast<std::uint64_t>(instructionEnd + operand.imm.value.s));
                }

                if (operand.type == ZYDIS_OPERAND_TYPE_REGISTER)
                {
                    const std::optional<std::uint64_t> registerValue = ReadZydisRegister(operand.reg.value, address, decodedInstruction.instruction.length);
                    if (!registerValue.has_value())
                        return Api::Result<std::optional<std::uint64_t>>::Success(std::nullopt);

                    return Api::Result<std::optional<std::uint64_t>>::Success(*registerValue);
                }

                if (operand.type != ZYDIS_OPERAND_TYPE_MEMORY)
                    return Api::Result<std::optional<std::uint64_t>>::Success(std::nullopt);

                const std::optional<std::uint64_t> base = ReadZydisRegister(operand.mem.base, address, decodedInstruction.instruction.length);
                const std::optional<std::uint64_t> index = ReadZydisRegister(operand.mem.index, address, decodedInstruction.instruction.length);
                if (!base.has_value() && operand.mem.base != ZYDIS_REGISTER_NONE)
                    return Api::Result<std::optional<std::uint64_t>>::Success(std::nullopt);

                if (!index.has_value() && operand.mem.index != ZYDIS_REGISTER_NONE)
                    return Api::Result<std::optional<std::uint64_t>>::Success(std::nullopt);

                std::uint64_t effectiveAddress = base.value_or(0);
                effectiveAddress += index.value_or(0) * operand.mem.scale;
                if (decodedInstruction.instruction.raw.disp.size != 0)
                    effectiveAddress += static_cast<std::uint64_t>(operand.mem.disp.value);

                if (operand.mem.segment == ZYDIS_REGISTER_FS)
                    effectiveAddress += m_currentCpuState.fsBase;
                else if (operand.mem.segment == ZYDIS_REGISTER_GS)
                    effectiveAddress += m_currentCpuState.gsBase;

                std::array<std::byte, sizeof(std::uint64_t)> targetBytes = { };
                const Api::Result<void> readResult = m_memorySpace.ReadMemory(effectiveAddress, targetBytes);
                if (!readResult)
                    return Api::Result<std::optional<std::uint64_t>>::Failure(readResult.Failure());

                std::uint64_t targetAddress = 0;
                std::memcpy(&targetAddress, targetBytes.data(), targetBytes.size());
                return Api::Result<std::optional<std::uint64_t>>::Success(targetAddress);
            }

            std::optional<std::uint64_t> ReadZydisRegister(ZydisRegister registerId, std::uint64_t instructionAddress, std::uint8_t instructionLength) const
            {
                switch (registerId)
                {
                case ZYDIS_REGISTER_NONE:
                    return 0;
                case ZYDIS_REGISTER_RAX:
                    return m_currentCpuState.rax;
                case ZYDIS_REGISTER_RBX:
                    return m_currentCpuState.rbx;
                case ZYDIS_REGISTER_RCX:
                    return m_currentCpuState.rcx;
                case ZYDIS_REGISTER_RDX:
                    return m_currentCpuState.rdx;
                case ZYDIS_REGISTER_RSI:
                    return m_currentCpuState.rsi;
                case ZYDIS_REGISTER_RDI:
                    return m_currentCpuState.rdi;
                case ZYDIS_REGISTER_RBP:
                    return m_currentCpuState.rbp;
                case ZYDIS_REGISTER_RSP:
                    return m_currentCpuState.rsp;
                case ZYDIS_REGISTER_R8:
                    return m_currentCpuState.r8;
                case ZYDIS_REGISTER_R9:
                    return m_currentCpuState.r9;
                case ZYDIS_REGISTER_R10:
                    return m_currentCpuState.r10;
                case ZYDIS_REGISTER_R11:
                    return m_currentCpuState.r11;
                case ZYDIS_REGISTER_R12:
                    return m_currentCpuState.r12;
                case ZYDIS_REGISTER_R13:
                    return m_currentCpuState.r13;
                case ZYDIS_REGISTER_R14:
                    return m_currentCpuState.r14;
                case ZYDIS_REGISTER_R15:
                    return m_currentCpuState.r15;
                case ZYDIS_REGISTER_RIP:
                    return instructionAddress + instructionLength;
                default:
                    return std::nullopt;
                }
            }

            bool DispatchRules(const Api::ExecutionSnapshot& snapshot)
            {
                const std::shared_ptr<const Api::ExecutionRuleSet>& ruleSet = m_componentProfile.GetExecutionRuleSet();
                if (!ruleSet)
                    return true;

                for (const Api::ExecutionRule& rule : ruleSet->GetRules())
                {
                    if (rule.GetEvent() != snapshot.event)
                        continue;

                    bool matches = true;
                    for (const std::shared_ptr<const Api::IExecutionCondition>& condition : rule.GetConditions())
                    {
                        const Api::Result<bool> conditionResult = condition->Matches(snapshot, *this);
                        if (!conditionResult)
                        {
                            SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, conditionResult.Failure());
                            uc_emu_stop(m_engine);
                            return false;
                        }

                        if (!conditionResult.Value())
                        {
                            matches = false;
                            break;
                        }
                    }

                    if (!matches)
                        continue;

                    for (const std::shared_ptr<const Api::IExecutionAction>& action : rule.GetActions())
                    {
                        const Api::Result<void> actionResult = action->Apply(*this, snapshot);
                        if (!actionResult)
                        {
                            SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, actionResult.Failure());
                            uc_emu_stop(m_engine);
                            return false;
                        }
                    }
                }

                return true;
            }

            bool ApplyControlRequest()
            {
                if (m_restartRequested && m_controlRequest == Api::EInvocationControlRequest::NONE)
                    return true;

                switch (m_controlRequest)
                {
                case Api::EInvocationControlRequest::NONE:
                    return false;
                case Api::EInvocationControlRequest::PAUSE:
                    SetTerminalState(Api::EInvocationState::PAUSED, Api::EInvocationStopReason::PAUSED, std::nullopt);
                    uc_emu_stop(m_engine);
                    return true;
                case Api::EInvocationControlRequest::STOP:
                    SetTerminalState(Api::EInvocationState::STOPPED, Api::EInvocationStopReason::STOPPED, std::nullopt);
                    uc_emu_stop(m_engine);
                    return true;
                case Api::EInvocationControlRequest::SKIP_INSTRUCTION:
                {
                    const std::uint64_t nextAddress = m_currentInstructionPointer + m_currentInstructionSize;
                    const Api::Result<void> registerResult = SetRegister(Api::EX64Register::RIP, nextAddress);
                    if (!registerResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, registerResult.Failure());
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    m_restartRequested = true;
                    uc_emu_stop(m_engine);
                    return true;
                }
                case Api::EInvocationControlRequest::REDIRECT_INSTRUCTION:
                {
                    if (!m_redirectAddress.has_value())
                    {
                        SetTerminalState(
                            Api::EInvocationState::FAULTED,
                            Api::EInvocationStopReason::FAULTED,
                            Api::MakeError(Api::EErrorCode::INVALID_STATE, "A redirect request has no target", m_currentInstructionPointer));
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    const Api::Result<void> registerResult = SetRegister(Api::EX64Register::RIP, *m_redirectAddress);
                    if (!registerResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, registerResult.Failure());
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    m_restartRequested = true;
                    uc_emu_stop(m_engine);
                    return true;
                }
                case Api::EInvocationControlRequest::REDIRECT_CALL:
                {
                    if (!m_redirectAddress.has_value())
                    {
                        SetTerminalState(
                            Api::EInvocationState::FAULTED,
                            Api::EInvocationStopReason::FAULTED,
                            Api::MakeError(Api::EErrorCode::INVALID_STATE, "A call redirect request has no target", m_currentInstructionPointer));
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    if (m_currentCpuState.rsp < sizeof(std::uint64_t))
                    {
                        SetTerminalState(
                            Api::EInvocationState::FAULTED,
                            Api::EInvocationStopReason::FAULTED,
                            Api::MakeError(Api::EErrorCode::MEMORY_WRITE_FAILED, "A call redirect cannot push a return address", m_currentCpuState.rsp));
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    const std::uint64_t returnAddress = m_currentInstructionPointer + m_currentInstructionSize;
                    const std::uint64_t stackPointer = m_currentCpuState.rsp - sizeof(std::uint64_t);
                    std::array<std::byte, sizeof(std::uint64_t)> returnAddressBytes = { };
                    std::memcpy(returnAddressBytes.data(), &returnAddress, returnAddressBytes.size());
                    const Api::Result<void> writeResult = m_memorySpace.WriteGuestMemory(stackPointer, returnAddressBytes);
                    if (!writeResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, writeResult.Failure());
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    const Api::Result<void> stackResult = SetRegister(Api::EX64Register::RSP, stackPointer);
                    if (!stackResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, stackResult.Failure());
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    const Api::Result<void> instructionResult = SetRegister(Api::EX64Register::RIP, *m_redirectAddress);
                    if (!instructionResult)
                    {
                        SetTerminalState(Api::EInvocationState::FAULTED, Api::EInvocationStopReason::FAULTED, instructionResult.Failure());
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    m_restartRequested = true;
                    uc_emu_stop(m_engine);
                    return true;
                }
                }

                return false;
            }

            [[nodiscard]] bool IsMemoryEvent() const
            {
                return m_activeEvent.has_value() &&
                    (*m_activeEvent == Api::EExecutionEvent::BEFORE_MEMORY_READ || *m_activeEvent == Api::EExecutionEvent::BEFORE_MEMORY_WRITE);
            }

            [[nodiscard]] bool OverlapsCurrentInstruction(std::uint64_t address, std::uint64_t size) const
            {
                if (m_currentInstructionSize == 0 || size == 0)
                    return false;

                const auto currentInstruction = Api::AddressRange(m_currentInstructionPointer, m_currentInstructionSize);
                const auto changedRange = Api::AddressRange(address, size);
                return currentInstruction.Overlaps(changedRange);
            }

            void SetTerminalState(Api::EInvocationState state, Api::EInvocationStopReason stopReason, std::optional<Api::Error> error)
            {
                if (m_state == Api::EInvocationState::RUNNING && m_hasRunningSince)
                {
                    m_accumulatedRunningTime += std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() - m_runningSince);
                    m_hasRunningSince = false;
                }

                m_state = state;
                m_stopReason = stopReason;
                m_error = std::move(error);
            }

            void HandleCallbackException()
            {
                SetTerminalState(
                    Api::EInvocationState::FAULTED,
                    Api::EInvocationStopReason::FAULTED,
                    Api::MakeError(Api::EErrorCode::EXECUTION_FAULT, "A host callback threw an exception", m_currentInstructionPointer));
                uc_emu_stop(m_engine);
            }

            static void BlockHook(uc_engine*, std::uint64_t address, std::uint32_t size, void* userData)
            {
                auto& invocation = *static_cast<UnicornInvocation*>(userData);
                invocation.m_observedBlockAddress = address;
                invocation.m_observedBlockSize = size;
            }

            static void CodeHook(uc_engine*, std::uint64_t address, std::uint32_t size, void* userData)
            {
                UnicornInvocation* invocation = static_cast<UnicornInvocation*>(userData);
                try
                {
                    invocation->HandleCode(address, size);
                }
                catch (...)
                {
                    invocation->HandleCallbackException();
                }
            }

            static void MemoryHook(
                uc_engine*,
                uc_mem_type accessType,
                std::uint64_t address,
                int size,
                std::int64_t value,
                void* userData)
            {
                UnicornInvocation* invocation = static_cast<UnicornInvocation*>(userData);
                try
                {
                    if (size <= 0)
                    {
                        invocation->HandleMemory(accessType, address, 0, static_cast<std::uint64_t>(value));
                        return;
                    }

                    invocation->HandleMemory(
                        accessType,
                        address,
                        static_cast<std::uint32_t>(size),
                        static_cast<std::uint64_t>(value));
                }
                catch (...)
                {
                    invocation->HandleCallbackException();
                }
            }

            static bool InvalidMemoryHook(
                uc_engine*,
                uc_mem_type accessType,
                std::uint64_t address,
                int size,
                std::int64_t value,
                void* userData)
            {
                if (size <= 0)
                    return false;

                UnicornInvocation* invocation = static_cast<UnicornInvocation*>(userData);
                try
                {
                    return invocation->HandleInvalidMemory(
                        accessType,
                        address,
                        static_cast<std::uint32_t>(size),
                        static_cast<std::uint64_t>(value));
                }
                catch (...)
                {
                    invocation->HandleCallbackException();
                    return false;
                }
            }

            Api::ComponentProfile m_componentProfile;
            Api::InvocationMemoryLayout m_memoryLayout = { };
            Api::ExecutionLimits m_executionLimits = { };
            Api::InvocationRequest m_request = { };
            std::uint64_t m_observedBlockAddress = 0;
            std::uint32_t m_observedBlockSize = 0;
            bool m_observedInstruction = false;
            Core::MemorySpace m_memorySpace;
            uc_engine* m_engine = nullptr;
            std::unordered_map<std::uint64_t, PageState> m_pages = { };
            std::unordered_set<std::uint64_t> m_dirtyDataPages = { };
            std::vector<PendingMemoryWrite> m_pendingMemoryWrites = { };
            Api::X64CpuState m_currentCpuState = { };
            Api::EInvocationState m_state = { Api::EInvocationState::READY };
            Api::EInvocationStopReason m_stopReason = { Api::EInvocationStopReason::NONE };
            std::optional<Api::Error> m_error = { };
            std::optional<Api::EExecutionEvent> m_activeEvent = { };
            Api::EInvocationControlRequest m_controlRequest = { Api::EInvocationControlRequest::NONE };
            std::optional<std::uint64_t> m_redirectAddress = { };
            std::uint64_t m_currentInstructionPointer = 0;
            std::uint32_t m_currentInstructionSize = 0;
            std::uint64_t m_executedInstructions = 0;
            bool m_fastExecution = false;
            bool m_restartRequested = false;
            bool m_hasRunningSince = false;
            std::chrono::steady_clock::time_point m_runningSince = { };
            std::chrono::microseconds m_accumulatedRunningTime = { };
        };

    }

    Api::Result<std::unique_ptr<Api::IInvocation>> CreateUnicornInvocation(
        const Api::ComponentProfile& componentProfile,
        const Api::InvocationMemoryLayout& memoryLayout,
        const Api::ExecutionLimits& executionLimits,
        const Api::InvocationRequest& request)
    {
        return UnicornInvocation::Create(componentProfile, memoryLayout, executionLimits, request);
    }

}
