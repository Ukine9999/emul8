#include "UnicornCpu.h"

#include "../../Core/MemorySpace.h"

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
#include <utility>

namespace Emul8::Adapters::Unicorn
{
    namespace
    {
        [[nodiscard]] int ToUnicornRegister(Api::X64Register registerId)
        {
            switch (registerId)
            {
            case Api::X64Register::Rax:
                return UC_X86_REG_RAX;
            case Api::X64Register::Rbx:
                return UC_X86_REG_RBX;
            case Api::X64Register::Rcx:
                return UC_X86_REG_RCX;
            case Api::X64Register::Rdx:
                return UC_X86_REG_RDX;
            case Api::X64Register::Rsi:
                return UC_X86_REG_RSI;
            case Api::X64Register::Rdi:
                return UC_X86_REG_RDI;
            case Api::X64Register::Rbp:
                return UC_X86_REG_RBP;
            case Api::X64Register::Rsp:
                return UC_X86_REG_RSP;
            case Api::X64Register::R8:
                return UC_X86_REG_R8;
            case Api::X64Register::R9:
                return UC_X86_REG_R9;
            case Api::X64Register::R10:
                return UC_X86_REG_R10;
            case Api::X64Register::R11:
                return UC_X86_REG_R11;
            case Api::X64Register::R12:
                return UC_X86_REG_R12;
            case Api::X64Register::R13:
                return UC_X86_REG_R13;
            case Api::X64Register::R14:
                return UC_X86_REG_R14;
            case Api::X64Register::R15:
                return UC_X86_REG_R15;
            case Api::X64Register::Rip:
                return UC_X86_REG_RIP;
            case Api::X64Register::Rflags:
                return UC_X86_REG_EFLAGS;
            case Api::X64Register::FsBase:
                return UC_X86_REG_FS_BASE;
            case Api::X64Register::GsBase:
                return UC_X86_REG_GS_BASE;
            }

            return UC_X86_REG_RAX;
        }

        [[nodiscard]] int ToUnicornVectorRegister(Api::X64VectorRegister registerId)
        {
            switch (registerId)
            {
            case Api::X64VectorRegister::Xmm0:
                return UC_X86_REG_XMM0;
            case Api::X64VectorRegister::Xmm1:
                return UC_X86_REG_XMM1;
            case Api::X64VectorRegister::Xmm2:
                return UC_X86_REG_XMM2;
            case Api::X64VectorRegister::Xmm3:
                return UC_X86_REG_XMM3;
            case Api::X64VectorRegister::Xmm4:
                return UC_X86_REG_XMM4;
            case Api::X64VectorRegister::Xmm5:
                return UC_X86_REG_XMM5;
            case Api::X64VectorRegister::Xmm6:
                return UC_X86_REG_XMM6;
            case Api::X64VectorRegister::Xmm7:
                return UC_X86_REG_XMM7;
            case Api::X64VectorRegister::Xmm8:
                return UC_X86_REG_XMM8;
            case Api::X64VectorRegister::Xmm9:
                return UC_X86_REG_XMM9;
            case Api::X64VectorRegister::Xmm10:
                return UC_X86_REG_XMM10;
            case Api::X64VectorRegister::Xmm11:
                return UC_X86_REG_XMM11;
            case Api::X64VectorRegister::Xmm12:
                return UC_X86_REG_XMM12;
            case Api::X64VectorRegister::Xmm13:
                return UC_X86_REG_XMM13;
            case Api::X64VectorRegister::Xmm14:
                return UC_X86_REG_XMM14;
            case Api::X64VectorRegister::Xmm15:
                return UC_X86_REG_XMM15;
            }

            return UC_X86_REG_XMM0;
        }

        [[nodiscard]] Api::Error MakeUnicornError(uc_err error, Api::GuestAddress address = 0)
        {
            return Api::MakeError(
                Api::ErrorCode::ExecutionFault,
                uc_strerror(error),
                address == 0 ? std::nullopt : std::optional<Api::GuestAddress>(address));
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
                if (m_state != Api::InvocationState::Ready)
                    return BuildResult();

                m_state = Api::InvocationState::Running;
                m_runningSince = std::chrono::steady_clock::now();
                m_hasRunningSince = true;
                return Execute();
            }

            Api::InvocationResult Resume() override
            {
                if (m_state != Api::InvocationState::Paused)
                    return BuildResult();

                m_state = Api::InvocationState::Running;
                m_runningSince = std::chrono::steady_clock::now();
                m_hasRunningSince = true;
                return Execute();
            }

            Api::InvocationResult GetResult() const override
            {
                return BuildResult();
            }

            Api::Result<void> ReadMemory(Api::GuestAddress address, std::span<Api::Byte> destination) const override
            {
                return m_memorySpace.ReadMemory(address, destination);
            }

            Api::Result<void> WriteMemory(
                Api::GuestAddress address,
                std::span<const Api::Byte> source,
                Api::MirrorWriteMode writeMode) override
            {
                const Api::Result<void> writeResult = m_memorySpace.WriteMemory(address, source, writeMode);
                if (!writeResult)
                    return writeResult;

                return RefreshDataAfterMemoryChange(address, source.size());
            }

            Api::Result<void> PatchMemory(
                Api::GuestAddress address,
                std::span<const Api::Byte> source,
                Api::MirrorWriteMode writeMode) override
            {
                const Api::Result<void> patchResult = m_memorySpace.PatchMemory(address, source, writeMode);
                if (!patchResult)
                    return patchResult;

                const Api::Result<void> refreshResult = RefreshAfterMemoryChange(address, source.size());
                if (!refreshResult)
                    return refreshResult;

                if (m_state == Api::InvocationState::Running && OverlapsCurrentInstruction(address, source.size()))
                {
                    m_restartRequested = true;
                    uc_emu_stop(m_engine);
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> InvalidateCode(Api::GuestAddress address, std::uint64_t size) override
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                const Api::GuestAddress firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const Api::GuestAddress lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (Api::GuestAddress pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    const auto page = m_pages.find(pageAddress);
                    if (page != m_pages.end())
                    {
                        page->second.executable = false;
                        const Api::Result<void> cacheResult = InvalidateTranslationPage(pageAddress);
                        if (!cacheResult)
                            return cacheResult;
                    }

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::X64CpuState GetCpuState() const override
            {
                return m_currentCpuState;
            }

            Api::Result<void> SetCpuState(const Api::X64CpuState& cpuState) override
            {
                if (m_state != Api::InvocationState::Ready &&
                    m_state != Api::InvocationState::Paused &&
                    m_state != Api::InvocationState::Running)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidState, "The CPU state cannot be changed after invocation termination"));
                }

                const Api::Result<void> writeResult = WriteCpuState(cpuState);
                if (!writeResult)
                    return writeResult;

                m_currentCpuState = cpuState;
                return Api::Result<void>::Success();
            }

            Api::Result<void> SetRegister(Api::X64Register registerId, std::uint64_t value) override
            {
                if (m_state != Api::InvocationState::Ready &&
                    m_state != Api::InvocationState::Paused &&
                    m_state != Api::InvocationState::Running)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidState, "A register cannot be changed after invocation termination"));
                }

                const uc_err writeResult = uc_reg_write(m_engine, ToUnicornRegister(registerId), &value);
                if (writeResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(writeResult, m_currentInstructionPointer));

                m_currentCpuState.SetRegister(registerId, value);
                return Api::Result<void>::Success();
            }

            Api::InvocationControlRequest GetPendingControlRequest() const override
            {
                return m_controlRequest;
            }

            Api::Result<void> RequestPause() override
            {
                if (m_state != Api::InvocationState::Running)
                    return Api::Result<void>::Failure(Api::MakeError(Api::ErrorCode::InvalidState, "Pause requires a running invocation"));

                m_controlRequest = Api::InvocationControlRequest::Pause;
                return Api::Result<void>::Success();
            }

            Api::Result<void> RequestStop() override
            {
                if (m_state != Api::InvocationState::Running)
                    return Api::Result<void>::Failure(Api::MakeError(Api::ErrorCode::InvalidState, "Stop requires a running invocation"));

                m_controlRequest = Api::InvocationControlRequest::Stop;
                return Api::Result<void>::Success();
            }

            Api::Result<void> SkipCurrentInstruction() override
            {
                if (IsMemoryEvent())
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidState, "Memory events cannot skip a partially executing instruction", m_currentInstructionPointer));
                }

                if (m_currentInstructionSize == 0)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidState, "There is no current instruction to skip"));
                }

                m_controlRequest = Api::InvocationControlRequest::SkipInstruction;
                return Api::Result<void>::Success();
            }

            Api::Result<void> RedirectCurrentInstruction(Api::GuestAddress address) override
            {
                if (IsMemoryEvent())
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidState, "Memory events cannot redirect a partially executing instruction", m_currentInstructionPointer));
                }

                m_redirectAddress = address;
                m_controlRequest = m_activeEvent == Api::ExecutionEvent::BeforeCall
                    ? Api::InvocationControlRequest::RedirectCall
                    : Api::InvocationControlRequest::RedirectInstruction;
                return Api::Result<void>::Success();
            }

            Api::Result<void> RedirectCurrentCall(Api::GuestAddress address) override
            {
                if (m_activeEvent != Api::ExecutionEvent::BeforeCall)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidState, "A call redirect requires a call event", m_currentInstructionPointer));
                }

                m_redirectAddress = address;
                m_controlRequest = Api::InvocationControlRequest::RedirectCall;
                return Api::Result<void>::Success();
            }

        private:
            struct DecodedInstruction final
            {
                ZydisDecodedInstruction instruction = { };
                std::array<ZydisDecodedOperand, ZYDIS_MAX_OPERAND_COUNT> operands = { };
            };

            struct PageState final
            {
                bool executable = false;
            };

            struct PendingMemoryWrite final
            {
                Api::GuestAddress address = 0;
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
                  m_memorySpace(m_componentProfile.GetMemoryProvider(), m_componentProfile.GetMemoryProfile())
            {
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
                        Api::MakeError(Api::ErrorCode::InvalidArgument, "The invocation stack range is invalid", m_memoryLayout.stackRange.address));
                }

                if (m_memoryLayout.returnSentinelAddress == 0)
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidArgument, "A nonzero return sentinel address is required"));
                }

                const auto sentinelRange = Api::AddressRange(
                    Api::AlignDown(m_memoryLayout.returnSentinelAddress, Api::MemoryPageSize),
                    Api::MemoryPageSize);
                if (!sentinelRange.IsValid() || sentinelRange.Overlaps(m_memoryLayout.stackRange))
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidArgument, "The return sentinel page overlaps the stack", m_memoryLayout.returnSentinelAddress));
                }

                if (m_memoryLayout.scratchRange.has_value())
                {
                    if (!m_memoryLayout.scratchRange->IsValid())
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::ErrorCode::InvalidArgument, "The scratch range is invalid", m_memoryLayout.scratchRange->address));
                    }

                    if (m_memoryLayout.scratchRange->Overlaps(m_memoryLayout.stackRange) || m_memoryLayout.scratchRange->Overlaps(sentinelRange))
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::ErrorCode::InvalidArgument, "The scratch range overlaps another invocation-local range", m_memoryLayout.scratchRange->address));
                    }
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> InstallHooks()
            {
                auto hook = uc_hook();
                uc_err hookResult = uc_hook_add(
                    m_engine,
                    &hook,
                    UC_HOOK_CODE,
                    reinterpret_cast<void*>(CodeHook),
                    this,
                    1,
                    0);
                if (hookResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(hookResult));

                hookResult = uc_hook_add(
                    m_engine,
                    &hook,
                    UC_HOOK_MEM_FETCH | UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE,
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

                return Api::Result<void>::Success();
            }

            Api::Result<void> AddInvocationLocalRanges()
            {
                Api::Result<void> rangeResult = m_memorySpace.AddLocalRange(
                    m_memoryLayout.stackRange,
                    Api::MemoryPermission::Read | Api::MemoryPermission::Write);
                if (!rangeResult)
                    return rangeResult;

                if (m_memoryLayout.scratchRange.has_value())
                {
                    rangeResult = m_memorySpace.AddLocalRange(
                        *m_memoryLayout.scratchRange,
                        Api::MemoryPermission::Read | Api::MemoryPermission::Write);
                    if (!rangeResult)
                        return rangeResult;
                }

                const auto sentinelRange = Api::AddressRange(
                    Api::AlignDown(m_memoryLayout.returnSentinelAddress, Api::MemoryPageSize),
                    Api::MemoryPageSize);
                rangeResult = m_memorySpace.AddLocalRange(
                    sentinelRange,
                    Api::MemoryPermission::Read | Api::MemoryPermission::Write | Api::MemoryPermission::Execute);
                if (!rangeResult)
                    return rangeResult;

                const auto haltInstruction = std::array<Api::Byte, 1>{ static_cast<Api::Byte>(0xf4) };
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
                    const Api::Result<std::optional<Api::GuestAddress>> tebResult = environmentProvider->GetThreadEnvironmentBlockAddress();
                    if (!tebResult)
                        return Api::Result<void>::Failure(tebResult.Failure());

                    if (tebResult.Value().has_value() && cpuState.gsBase == 0)
                        cpuState.gsBase = *tebResult.Value();
                }

                const Api::GuestAddress alignedStackTop = Api::AlignDown(
                    m_memoryLayout.stackRange.address + m_memoryLayout.stackRange.size,
                    16);
                if (alignedStackTop < m_memoryLayout.stackRange.address + sizeof(Api::GuestAddress))
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidArgument, "The stack range cannot hold a return address", m_memoryLayout.stackRange.address));
                }

                const Api::GuestAddress stackPointer = alignedStackTop - sizeof(Api::GuestAddress);
                if (!m_memoryLayout.stackRange.Contains(stackPointer, sizeof(Api::GuestAddress)))
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidArgument, "The initial stack pointer is outside the stack range", stackPointer));
                }

                std::array<Api::Byte, sizeof(Api::GuestAddress)> returnAddressBytes = { };
                std::memcpy(returnAddressBytes.data(), &m_memoryLayout.returnSentinelAddress, returnAddressBytes.size());
                Api::Result<void> writeResult = m_memorySpace.WriteGuestMemory(stackPointer, returnAddressBytes);
                if (!writeResult)
                    return writeResult;

                for (const Api::StackWrite& stackWrite : m_request.callFrame.stackWrites)
                {
                    if (stackWrite.bytes.empty())
                        continue;

                    if (stackWrite.offset > std::numeric_limits<Api::GuestAddress>::max() - stackPointer)
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::ErrorCode::InvalidArgument, "A stack argument address overflows", stackPointer));
                    }

                    const Api::GuestAddress stackAddress = stackPointer + stackWrite.offset;
                    if (!m_memoryLayout.stackRange.Contains(stackAddress, stackWrite.bytes.size()))
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::ErrorCode::InvalidArgument, "A stack argument is outside the invocation stack", stackAddress));
                    }

                    writeResult = m_memorySpace.WriteGuestMemory(stackAddress, stackWrite.bytes);
                    if (!writeResult)
                        return writeResult;
                }

                for (const Api::RegisterAssignment& assignment : m_request.callFrame.registerAssignments)
                {
                    if (assignment.registerId == Api::X64Register::Rsp || assignment.registerId == Api::X64Register::Rip)
                    {
                        return Api::Result<void>::Failure(
                            Api::MakeError(Api::ErrorCode::InvalidArgument, "A raw call frame cannot assign RSP or RIP"));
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
                while (m_state == Api::InvocationState::Running)
                {
                    if (HasTimedOut())
                    {
                        SetTerminalState(Api::InvocationState::Stopped, Api::InvocationStopReason::TimeBudgetExceeded, std::nullopt);
                        break;
                    }

                    const Api::Result<void> stateResult = SynchronizeCpuState();
                    if (!stateResult)
                        break;

                    const std::size_t instructionCount = RemainingInstructionCount();
                    const std::uint64_t timeout = RemainingTimeoutMicroseconds();
                    m_restartRequested = false;
                    const uc_err executionResult = uc_emu_start(m_engine, m_currentCpuState.rip, 0, timeout, instructionCount);

                    const Api::Result<void> pendingWriteResult = FlushPendingMemoryWrites();
                    if (!pendingWriteResult)
                        break;

                    const Api::Result<void> synchronizeResult = SynchronizeCpuState();
                    if (!synchronizeResult)
                        break;

                    if (m_state != Api::InvocationState::Running)
                        break;

                    if (m_restartRequested)
                        continue;

                    std::size_t unicornTimedOut = 0;
                    const uc_err timeoutQueryResult = uc_query(m_engine, UC_QUERY_TIMEOUT, &unicornTimedOut);
                    if (timeoutQueryResult != UC_ERR_OK)
                    {
                        SetTerminalState(
                            Api::InvocationState::Faulted,
                            Api::InvocationStopReason::Faulted,
                            MakeUnicornError(timeoutQueryResult, m_currentCpuState.rip));
                        break;
                    }

                    if (unicornTimedOut != 0 || HasTimedOut())
                    {
                        SetTerminalState(Api::InvocationState::Stopped, Api::InvocationStopReason::TimeBudgetExceeded, std::nullopt);
                        break;
                    }

                    if (executionResult != UC_ERR_OK)
                    {
                        SetTerminalState(
                            Api::InvocationState::Faulted,
                            Api::InvocationStopReason::Faulted,
                            MakeUnicornError(executionResult, m_currentCpuState.rip));
                        break;
                    }

                    if (m_executionLimits.maximumInstructions != 0 && m_executedInstructions >= m_executionLimits.maximumInstructions)
                    {
                        SetTerminalState(Api::InvocationState::Stopped, Api::InvocationStopReason::InstructionBudgetExceeded, std::nullopt);
                        break;
                    }

                    SetTerminalState(
                        Api::InvocationState::Faulted,
                        Api::InvocationStopReason::Faulted,
                        Api::MakeError(Api::ErrorCode::ExecutionFault, "Unicorn stopped without a terminal execution event", m_currentCpuState.rip));
                }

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
                    static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max())));
            }

            Api::Result<void> SynchronizeCpuState()
            {
                auto cpuState = Api::X64CpuState();
                const Api::Result<void> readResult = ReadCpuState(cpuState);
                if (!readResult)
                {
                    SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, readResult.Failure());
                    return readResult;
                }

                m_currentCpuState = cpuState;
                return Api::Result<void>::Success();
            }

            Api::Result<void> ReadCpuState(Api::X64CpuState& cpuState) const
            {
                const auto generalRegisters = std::array<std::pair<Api::X64Register, std::uint64_t*>, 20>{
                    std::pair{Api::X64Register::Rax, &cpuState.rax},
                    std::pair{Api::X64Register::Rbx, &cpuState.rbx},
                    std::pair{Api::X64Register::Rcx, &cpuState.rcx},
                    std::pair{Api::X64Register::Rdx, &cpuState.rdx},
                    std::pair{Api::X64Register::Rsi, &cpuState.rsi},
                    std::pair{Api::X64Register::Rdi, &cpuState.rdi},
                    std::pair{Api::X64Register::Rbp, &cpuState.rbp},
                    std::pair{Api::X64Register::Rsp, &cpuState.rsp},
                    std::pair{Api::X64Register::R8, &cpuState.r8},
                    std::pair{Api::X64Register::R9, &cpuState.r9},
                    std::pair{Api::X64Register::R10, &cpuState.r10},
                    std::pair{Api::X64Register::R11, &cpuState.r11},
                    std::pair{Api::X64Register::R12, &cpuState.r12},
                    std::pair{Api::X64Register::R13, &cpuState.r13},
                    std::pair{Api::X64Register::R14, &cpuState.r14},
                    std::pair{Api::X64Register::R15, &cpuState.r15},
                    std::pair{Api::X64Register::Rip, &cpuState.rip},
                    std::pair{Api::X64Register::Rflags, &cpuState.rflags},
                    std::pair{Api::X64Register::FsBase, &cpuState.fsBase},
                    std::pair{Api::X64Register::GsBase, &cpuState.gsBase} };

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
                        ToUnicornVectorRegister(static_cast<Api::X64VectorRegister>(registerIndex)),
                        cpuState.xmm[registerIndex].bytes.data());
                    if (readResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(readResult, m_currentInstructionPointer));
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> WriteCpuState(const Api::X64CpuState& cpuState) const
            {
                const auto generalRegisters = std::array<std::pair<Api::X64Register, const std::uint64_t*>, 20>{
                    std::pair{Api::X64Register::Rax, &cpuState.rax},
                    std::pair{Api::X64Register::Rbx, &cpuState.rbx},
                    std::pair{Api::X64Register::Rcx, &cpuState.rcx},
                    std::pair{Api::X64Register::Rdx, &cpuState.rdx},
                    std::pair{Api::X64Register::Rsi, &cpuState.rsi},
                    std::pair{Api::X64Register::Rdi, &cpuState.rdi},
                    std::pair{Api::X64Register::Rbp, &cpuState.rbp},
                    std::pair{Api::X64Register::Rsp, &cpuState.rsp},
                    std::pair{Api::X64Register::R8, &cpuState.r8},
                    std::pair{Api::X64Register::R9, &cpuState.r9},
                    std::pair{Api::X64Register::R10, &cpuState.r10},
                    std::pair{Api::X64Register::R11, &cpuState.r11},
                    std::pair{Api::X64Register::R12, &cpuState.r12},
                    std::pair{Api::X64Register::R13, &cpuState.r13},
                    std::pair{Api::X64Register::R14, &cpuState.r14},
                    std::pair{Api::X64Register::R15, &cpuState.r15},
                    std::pair{Api::X64Register::Rip, &cpuState.rip},
                    std::pair{Api::X64Register::Rflags, &cpuState.rflags},
                    std::pair{Api::X64Register::FsBase, &cpuState.fsBase},
                    std::pair{Api::X64Register::GsBase, &cpuState.gsBase} };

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
                        ToUnicornVectorRegister(static_cast<Api::X64VectorRegister>(registerIndex)),
                        cpuState.xmm[registerIndex].bytes.data());
                    if (writeResult != UC_ERR_OK)
                        return Api::Result<void>::Failure(MakeUnicornError(writeResult, m_currentInstructionPointer));
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> EnsureMapped(Api::GuestAddress address)
            {
                const Api::GuestAddress pageAddress = Api::AlignDown(address, Api::MemoryPageSize);
                if (m_pages.contains(pageAddress))
                    return Api::Result<void>::Success();

                const uc_err mapResult = uc_mem_map(m_engine, pageAddress, Api::MemoryPageSize, UC_PROT_ALL);
                if (mapResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(mapResult, pageAddress));

                std::array<Api::Byte, Api::MemoryPageSize> bytes = { };
                const Api::Result<void> readResult = m_memorySpace.ReadBestEffort(pageAddress, bytes);
                if (!readResult)
                    return readResult;

                const uc_err writeResult = uc_mem_write(m_engine, pageAddress, bytes.data(), bytes.size());
                if (writeResult != UC_ERR_OK)
                    return Api::Result<void>::Failure(MakeUnicornError(writeResult, pageAddress));

                m_pages.emplace(pageAddress, PageState());
                return Api::Result<void>::Success();
            }

            Api::Result<void> EnsureMappedRange(Api::GuestAddress address, std::uint64_t size)
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                const Api::GuestAddress firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const Api::GuestAddress lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (Api::GuestAddress pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    const Api::Result<void> mapResult = EnsureMapped(pageAddress);
                    if (!mapResult)
                        return mapResult;

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> EnsureExecutablePage(Api::GuestAddress address, std::uint32_t accessSize)
            {
                const Api::Result<void> accessResult = m_memorySpace.CheckAccess(
                    address,
                    accessSize,
                    Api::MemoryAccessType::Fetch);
                if (!accessResult)
                    return accessResult;

                const Api::Result<void> mapResult = EnsureMappedRange(address, accessSize);
                if (!mapResult)
                    return mapResult;

                const Api::GuestAddress firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const Api::GuestAddress lastPage = Api::AlignDown(address + accessSize - 1, Api::MemoryPageSize);
                bool requiresRefresh = false;
                for (Api::GuestAddress pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    if (!m_pages.at(pageAddress).executable)
                        requiresRefresh = true;

                    if (pageAddress == lastPage)
                        break;
                }

                if (!requiresRefresh)
                    return Api::Result<void>::Success();

                std::vector<Api::Byte> instructionBytes(accessSize);
                const Api::Result<void> readableResult = m_memorySpace.ReadMemory(address, instructionBytes);
                if (!readableResult)
                    return readableResult;

                for (Api::GuestAddress pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    PageState& page = m_pages.at(pageAddress);
                    if (!page.executable)
                    {
                        const Api::Result<void> refreshResult = RefreshPage(pageAddress);
                        if (!refreshResult)
                            return refreshResult;

                        page.executable = true;
                    }

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> RefreshAfterMemoryChange(Api::GuestAddress address, std::uint64_t size)
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                const Api::GuestAddress firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const Api::GuestAddress lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (Api::GuestAddress pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    if (m_pages.contains(pageAddress))
                    {
                        const Api::Result<void> refreshResult = RefreshPage(pageAddress);
                        if (!refreshResult)
                            return refreshResult;
                    }

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> RefreshDataAfterMemoryChange(Api::GuestAddress address, std::uint64_t size)
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                const Api::GuestAddress firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const Api::GuestAddress lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (Api::GuestAddress pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
                {
                    const auto page = m_pages.find(pageAddress);
                    if (page != m_pages.end() && !page->second.executable)
                    {
                        const Api::Result<void> refreshResult = RefreshPage(pageAddress);
                        if (!refreshResult)
                            return refreshResult;
                    }

                    if (pageAddress == lastPage)
                        break;
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> InvalidateMappedPages(Api::GuestAddress address, std::uint64_t size)
            {
                const Api::Result<void> rangeResult = ValidateAddressRange(address, size);
                if (!rangeResult)
                    return rangeResult;

                if (size == 0)
                    return Api::Result<void>::Success();

                const Api::GuestAddress firstPage = Api::AlignDown(address, Api::MemoryPageSize);
                const Api::GuestAddress lastPage = Api::AlignDown(address + size - 1, Api::MemoryPageSize);
                for (Api::GuestAddress pageAddress = firstPage;; pageAddress += Api::MemoryPageSize)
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

            Api::Result<void> RefreshPage(Api::GuestAddress pageAddress)
            {
                std::array<Api::Byte, Api::MemoryPageSize> bytes = { };
                const Api::Result<void> readResult = m_memorySpace.ReadBestEffort(pageAddress, bytes);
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

            Api::Result<void> InvalidateTranslationPage(Api::GuestAddress pageAddress)
            {
                const Api::GuestAddress maximumAddress = std::numeric_limits<Api::GuestAddress>::max();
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

            Api::Result<void> ValidateAddressRange(Api::GuestAddress address, std::uint64_t size) const
            {
                if (size == 0)
                    return Api::Result<void>::Success();

                if (address > std::numeric_limits<Api::GuestAddress>::max() - (size - 1))
                {
                    return Api::Result<void>::Failure(
                        Api::MakeError(Api::ErrorCode::InvalidArgument, "Guest address range overflows", address));
                }

                return Api::Result<void>::Success();
            }

            Api::Result<void> FlushPendingMemoryWrites()
            {
                for (const PendingMemoryWrite& pendingWrite : m_pendingMemoryWrites)
                {
                    std::vector<Api::Byte> bytes(pendingWrite.size);
                    const uc_err readResult = uc_mem_read(
                        m_engine,
                        pendingWrite.address,
                        bytes.data(),
                        bytes.size());
                    if (readResult != UC_ERR_OK)
                    {
                        const Api::Error error = MakeUnicornError(readResult, pendingWrite.address);
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, error);
                        return Api::Result<void>::Failure(error);
                    }

                    const Api::Result<void> writeResult = m_memorySpace.WriteGuestMemory(pendingWrite.address, bytes);
                    if (!writeResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, writeResult.Failure());
                        return writeResult;
                    }

                    const Api::Result<void> invalidateResult = InvalidateMappedPages(pendingWrite.address, pendingWrite.size);
                    if (!invalidateResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, invalidateResult.Failure());
                        return invalidateResult;
                    }
                }

                m_pendingMemoryWrites.clear();
                return Api::Result<void>::Success();
            }

            void HandleCode(Api::GuestAddress address, std::uint32_t size)
            {
                m_currentInstructionPointer = address;
                m_currentInstructionSize = size;
                m_controlRequest = Api::InvocationControlRequest::None;
                m_redirectAddress.reset();

                const Api::Result<void> pendingWriteResult = FlushPendingMemoryWrites();
                if (!pendingWriteResult)
                    return;

                if (address == m_memoryLayout.returnSentinelAddress)
                {
                    SetTerminalState(Api::InvocationState::Returned, Api::InvocationStopReason::Returned, std::nullopt);
                    uc_emu_stop(m_engine);
                    return;
                }

                const Api::Result<void> accessResult = m_memorySpace.CheckAccess(
                    address,
                    size,
                    Api::MemoryAccessType::Fetch);
                if (!accessResult)
                {
                    SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, accessResult.Failure());
                    uc_emu_stop(m_engine);
                    return;
                }

                ++m_executedInstructions;
                if (m_executionLimits.maximumInstructions != 0 && m_executedInstructions > m_executionLimits.maximumInstructions)
                {
                    SetTerminalState(Api::InvocationState::Stopped, Api::InvocationStopReason::InstructionBudgetExceeded, std::nullopt);
                    uc_emu_stop(m_engine);
                    return;
                }

                const Api::Result<void> stateResult = SynchronizeCpuState();
                if (!stateResult)
                    return;

                const Api::Result<DecodedInstruction> decodeResult = DecodeInstruction(address, size);
                if (!decodeResult)
                {
                    SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, decodeResult.Failure());
                    uc_emu_stop(m_engine);
                    return;
                }

                auto snapshot = Api::ExecutionSnapshot();
                snapshot.event = Api::ExecutionEvent::BeforeInstruction;
                snapshot.cpuState = m_currentCpuState;
                snapshot.instructionPointer = address;
                snapshot.instructionSize = size;

                m_activeEvent = Api::ExecutionEvent::BeforeInstruction;
                if (!DispatchRules(snapshot) || ApplyControlRequest())
                    return;

                const DecodedInstruction& decodedInstruction = decodeResult.Value();
                if (decodedInstruction.instruction.mnemonic == ZYDIS_MNEMONIC_CALL)
                {
                    const Api::Result<std::optional<Api::GuestAddress>> targetResult = ResolveCallTarget(address, decodedInstruction);
                    if (!targetResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, targetResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    snapshot.event = Api::ExecutionEvent::BeforeCall;
                    snapshot.callTarget = targetResult.Value();
                    m_activeEvent = Api::ExecutionEvent::BeforeCall;
                    if (!DispatchRules(snapshot) || ApplyControlRequest())
                        return;

                    if (snapshot.callTarget.has_value())
                    {
                        const std::shared_ptr<Spi::IExternalCallProvider>& externalCallProvider = m_componentProfile.GetExternalCallProvider();
                        if (externalCallProvider)
                        {
                            const Api::Result<Spi::ExternalCallResponse> responseResult = externalCallProvider->HandleCall(*snapshot.callTarget, *this, snapshot);
                            if (!responseResult)
                            {
                                SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, responseResult.Failure());
                                uc_emu_stop(m_engine);
                                return;
                            }

                            if (responseResult.Value().disposition == Spi::ExternalCallDisposition::ReturnToCaller)
                                m_controlRequest = Api::InvocationControlRequest::SkipInstruction;
                            else if (responseResult.Value().disposition == Spi::ExternalCallDisposition::Redirect)
                            {
                                m_redirectAddress = responseResult.Value().redirectAddress;
                                m_controlRequest = Api::InvocationControlRequest::RedirectCall;
                            }

                            if (ApplyControlRequest())
                                return;
                        }
                    }
                }
                else if (decodedInstruction.instruction.mnemonic == ZYDIS_MNEMONIC_RET)
                {
                    snapshot.event = Api::ExecutionEvent::BeforeReturn;
                    m_activeEvent = Api::ExecutionEvent::BeforeReturn;
                    if (!DispatchRules(snapshot) || ApplyControlRequest())
                        return;
                }
                else if (decodedInstruction.instruction.mnemonic == ZYDIS_MNEMONIC_SYSCALL)
                {
                    snapshot.event = Api::ExecutionEvent::BeforeSystemCall;
                    m_activeEvent = Api::ExecutionEvent::BeforeSystemCall;
                    if (!DispatchRules(snapshot) || ApplyControlRequest())
                        return;

                    const std::shared_ptr<Spi::ISystemCallProvider>& systemCallProvider = m_componentProfile.GetSystemCallProvider();
                    if (!systemCallProvider)
                    {
                        SetTerminalState(
                            Api::InvocationState::Faulted,
                            Api::InvocationStopReason::Faulted,
                            Api::MakeError(Api::ErrorCode::UnsupportedSystemCall, "No system-call provider is configured", address));
                        uc_emu_stop(m_engine);
                        return;
                    }

                    const std::uint64_t syscallFlags = m_currentCpuState.rflags;
                    const Api::Result<void> returnRegisterResult = SetRegister(
                        Api::X64Register::Rcx,
                        address + size);
                    if (!returnRegisterResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, returnRegisterResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    const Api::Result<void> flagsRegisterResult = SetRegister(
                        Api::X64Register::R11,
                        syscallFlags);
                    if (!flagsRegisterResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, flagsRegisterResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    const auto systemCallRequest = Spi::SystemCallRequest(m_currentCpuState.rax, address);
                    const Api::Result<bool> systemCallResult = systemCallProvider->HandleSystemCall(systemCallRequest, *this, snapshot);
                    if (!systemCallResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, systemCallResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    if (!systemCallResult.Value())
                    {
                        SetTerminalState(
                            Api::InvocationState::Faulted,
                            Api::InvocationStopReason::Faulted,
                            Api::MakeError(Api::ErrorCode::UnsupportedSystemCall, "The system-call provider did not handle the syscall", address));
                        uc_emu_stop(m_engine);
                        return;
                    }

                    if (m_controlRequest == Api::InvocationControlRequest::None)
                        m_controlRequest = Api::InvocationControlRequest::SkipInstruction;

                    if (ApplyControlRequest())
                        return;
                }

                m_activeEvent.reset();
            }

            void HandleMemory(uc_mem_type accessType, Api::GuestAddress address, std::uint32_t size, std::uint64_t value)
            {
                if (size == 0)
                {
                    SetTerminalState(
                        Api::InvocationState::Faulted,
                        Api::InvocationStopReason::Faulted,
                        Api::MakeError(Api::ErrorCode::InvalidArgument, "Unicorn reported a zero-sized memory access", address));
                    uc_emu_stop(m_engine);
                    return;
                }

                if (accessType == UC_MEM_FETCH)
                {
                    const Api::Result<void> fetchResult = EnsureExecutablePage(address, size);
                    if (!fetchResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, fetchResult.Failure());
                        uc_emu_stop(m_engine);
                    }

                    return;
                }

                const Api::ExecutionEvent event = accessType == UC_MEM_READ
                    ? Api::ExecutionEvent::BeforeMemoryRead
                    : Api::ExecutionEvent::BeforeMemoryWrite;
                m_activeEvent = event;
                m_controlRequest = Api::InvocationControlRequest::None;
                m_redirectAddress.reset();

                const Api::Result<void> stateResult = SynchronizeCpuState();
                if (!stateResult)
                    return;

                auto snapshot = Api::ExecutionSnapshot();
                snapshot.event = event;
                snapshot.cpuState = m_currentCpuState;
                snapshot.instructionPointer = m_currentInstructionPointer;
                snapshot.instructionSize = m_currentInstructionSize;
                snapshot.memoryAccessType = accessType == UC_MEM_READ ? Api::MemoryAccessType::Read : Api::MemoryAccessType::Write;
                snapshot.memoryAddress = address;
                snapshot.memorySize = size;
                snapshot.memoryValue = value;

                if (!DispatchRules(snapshot) || ApplyControlRequest())
                    return;

                const Api::MemoryAccessType memoryAccessType = accessType == UC_MEM_READ
                    ? Api::MemoryAccessType::Read
                    : Api::MemoryAccessType::Write;
                const Api::Result<void> accessResult = m_memorySpace.CheckAccess(address, size, memoryAccessType);
                if (!accessResult)
                {
                    SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, accessResult.Failure());
                    uc_emu_stop(m_engine);
                    return;
                }

                if (accessType == UC_MEM_READ)
                {
                    const Api::Result<void> mapResult = EnsureMappedRange(address, size);
                    if (!mapResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, mapResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    std::vector<Api::Byte> bytes(size);
                    const Api::Result<void> readResult = m_memorySpace.ReadMemory(address, bytes);
                    if (!readResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, readResult.Failure());
                        uc_emu_stop(m_engine);
                        return;
                    }

                    const uc_err writeResult = uc_mem_write(m_engine, address, bytes.data(), bytes.size());
                    if (writeResult != UC_ERR_OK)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, MakeUnicornError(writeResult, address));
                        uc_emu_stop(m_engine);
                    }
                }
                else
                {
                    m_pendingMemoryWrites.push_back(PendingMemoryWrite(address, size));
                }

                m_activeEvent.reset();
            }

            bool HandleInvalidMemory(uc_mem_type accessType, Api::GuestAddress address, std::uint32_t size, std::uint64_t)
            {
                const Api::MemoryAccessType memoryAccessType =
                    accessType == UC_MEM_FETCH_UNMAPPED || accessType == UC_MEM_FETCH_PROT
                    ? Api::MemoryAccessType::Fetch
                    : accessType == UC_MEM_READ_UNMAPPED || accessType == UC_MEM_READ_PROT
                    ? Api::MemoryAccessType::Read
                    : Api::MemoryAccessType::Write;
                const Api::Result<void> accessResult = m_memorySpace.CheckAccess(address, size, memoryAccessType);
                if (!accessResult)
                {
                    SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, accessResult.Failure());
                    return false;
                }

                Api::Result<void> mappingResult = Api::Result<void>::Success();
                if (accessType == UC_MEM_FETCH_UNMAPPED || accessType == UC_MEM_FETCH_PROT)
                    mappingResult = EnsureExecutablePage(address, size);
                else
                    mappingResult = EnsureMappedRange(address, size);

                if (mappingResult)
                    return true;

                SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, mappingResult.Failure());
                return false;
            }

            Api::Result<DecodedInstruction> DecodeInstruction(Api::GuestAddress address, std::uint32_t size) const
            {
                if (size == 0 || size > 15)
                {
                    return Api::Result<DecodedInstruction>::Failure(
                        Api::MakeError(Api::ErrorCode::DecodeFailed, "Unicorn reported an invalid x64 instruction length", address));
                }

                std::array<std::uint8_t, 15> bytes = { };
                const uc_err readResult = uc_mem_read(m_engine, address, bytes.data(), size);
                if (readResult != UC_ERR_OK)
                    return Api::Result<DecodedInstruction>::Failure(MakeUnicornError(readResult, address));

                auto decoder = ZydisDecoder();
                const ZyanStatus initializeResult = ZydisDecoderInit(&decoder, ZYDIS_MACHINE_MODE_LONG_64, ZYDIS_STACK_WIDTH_64);
                if (!ZYAN_SUCCESS(initializeResult))
                {
                    return Api::Result<DecodedInstruction>::Failure(
                        Api::MakeError(Api::ErrorCode::DecodeFailed, "Zydis decoder initialization failed", address));
                }

                auto decodedInstruction = DecodedInstruction();
                const ZyanStatus decodeResult = ZydisDecoderDecodeFull(
                    &decoder,
                    bytes.data(),
                    size,
                    &decodedInstruction.instruction,
                    decodedInstruction.operands.data());
                if (!ZYAN_SUCCESS(decodeResult))
                {
                    return Api::Result<DecodedInstruction>::Failure(
                        Api::MakeError(Api::ErrorCode::DecodeFailed, "Zydis could not decode the Unicorn instruction", address));
                }

                return Api::Result<DecodedInstruction>::Success(std::move(decodedInstruction));
            }

            Api::Result<std::optional<Api::GuestAddress>> ResolveCallTarget(
                Api::GuestAddress address,
                const DecodedInstruction& decodedInstruction) const
            {
                if (decodedInstruction.instruction.operand_count_visible == 0)
                    return Api::Result<std::optional<Api::GuestAddress>>::Success(std::nullopt);

                const ZydisDecodedOperand& operand = decodedInstruction.operands[0];
                if (operand.type == ZYDIS_OPERAND_TYPE_IMMEDIATE)
                {
                    if (!operand.imm.is_relative)
                        return Api::Result<std::optional<Api::GuestAddress>>::Success(operand.imm.value.u);

                    const std::int64_t instructionEnd = static_cast<std::int64_t>(address + decodedInstruction.instruction.length);
                    return Api::Result<std::optional<Api::GuestAddress>>::Success(
                        static_cast<Api::GuestAddress>(instructionEnd + operand.imm.value.s));
                }

                if (operand.type == ZYDIS_OPERAND_TYPE_REGISTER)
                {
                    const std::optional<std::uint64_t> registerValue = ReadZydisRegister(operand.reg.value, address, decodedInstruction.instruction.length);
                    if (!registerValue.has_value())
                        return Api::Result<std::optional<Api::GuestAddress>>::Success(std::nullopt);

                    return Api::Result<std::optional<Api::GuestAddress>>::Success(*registerValue);
                }

                if (operand.type != ZYDIS_OPERAND_TYPE_MEMORY)
                    return Api::Result<std::optional<Api::GuestAddress>>::Success(std::nullopt);

                const std::optional<std::uint64_t> base = ReadZydisRegister(operand.mem.base, address, decodedInstruction.instruction.length);
                const std::optional<std::uint64_t> index = ReadZydisRegister(operand.mem.index, address, decodedInstruction.instruction.length);
                if (!base.has_value() && operand.mem.base != ZYDIS_REGISTER_NONE)
                    return Api::Result<std::optional<Api::GuestAddress>>::Success(std::nullopt);

                if (!index.has_value() && operand.mem.index != ZYDIS_REGISTER_NONE)
                    return Api::Result<std::optional<Api::GuestAddress>>::Success(std::nullopt);

                std::uint64_t effectiveAddress = base.value_or(0);
                effectiveAddress += index.value_or(0) * operand.mem.scale;
                if (operand.mem.disp.has_displacement)
                    effectiveAddress = static_cast<std::uint64_t>(static_cast<std::int64_t>(effectiveAddress) + operand.mem.disp.value);

                std::array<Api::Byte, sizeof(Api::GuestAddress)> targetBytes = { };
                const Api::Result<void> readResult = m_memorySpace.ReadMemory(effectiveAddress, targetBytes);
                if (!readResult)
                    return Api::Result<std::optional<Api::GuestAddress>>::Failure(readResult.Failure());

                Api::GuestAddress targetAddress = 0;
                std::memcpy(&targetAddress, targetBytes.data(), targetBytes.size());
                return Api::Result<std::optional<Api::GuestAddress>>::Success(targetAddress);
            }

            std::optional<std::uint64_t> ReadZydisRegister(
                ZydisRegister registerId,
                Api::GuestAddress instructionAddress,
                std::uint8_t instructionLength) const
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
                            SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, conditionResult.Failure());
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
                            SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, actionResult.Failure());
                            uc_emu_stop(m_engine);
                            return false;
                        }
                    }
                }

                return true;
            }

            bool ApplyControlRequest()
            {
                if (m_restartRequested && m_controlRequest == Api::InvocationControlRequest::None)
                    return true;

                switch (m_controlRequest)
                {
                case Api::InvocationControlRequest::None:
                    return false;
                case Api::InvocationControlRequest::Pause:
                    SetTerminalState(Api::InvocationState::Paused, Api::InvocationStopReason::Paused, std::nullopt);
                    uc_emu_stop(m_engine);
                    return true;
                case Api::InvocationControlRequest::Stop:
                    SetTerminalState(Api::InvocationState::Stopped, Api::InvocationStopReason::Stopped, std::nullopt);
                    uc_emu_stop(m_engine);
                    return true;
                case Api::InvocationControlRequest::SkipInstruction:
                {
                    const Api::GuestAddress nextAddress = m_currentInstructionPointer + m_currentInstructionSize;
                    const Api::Result<void> registerResult = SetRegister(Api::X64Register::Rip, nextAddress);
                    if (!registerResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, registerResult.Failure());
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    m_restartRequested = true;
                    uc_emu_stop(m_engine);
                    return true;
                }
                case Api::InvocationControlRequest::RedirectInstruction:
                {
                    if (!m_redirectAddress.has_value())
                    {
                        SetTerminalState(
                            Api::InvocationState::Faulted,
                            Api::InvocationStopReason::Faulted,
                            Api::MakeError(Api::ErrorCode::InvalidState, "A redirect request has no target", m_currentInstructionPointer));
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    const Api::Result<void> registerResult = SetRegister(Api::X64Register::Rip, *m_redirectAddress);
                    if (!registerResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, registerResult.Failure());
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    m_restartRequested = true;
                    uc_emu_stop(m_engine);
                    return true;
                }
                case Api::InvocationControlRequest::RedirectCall:
                {
                    if (!m_redirectAddress.has_value())
                    {
                        SetTerminalState(
                            Api::InvocationState::Faulted,
                            Api::InvocationStopReason::Faulted,
                            Api::MakeError(Api::ErrorCode::InvalidState, "A call redirect request has no target", m_currentInstructionPointer));
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    if (m_currentCpuState.rsp < sizeof(Api::GuestAddress))
                    {
                        SetTerminalState(
                            Api::InvocationState::Faulted,
                            Api::InvocationStopReason::Faulted,
                            Api::MakeError(Api::ErrorCode::MemoryWriteFailed, "A call redirect cannot push a return address", m_currentCpuState.rsp));
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    const Api::GuestAddress returnAddress = m_currentInstructionPointer + m_currentInstructionSize;
                    const Api::GuestAddress stackPointer = m_currentCpuState.rsp - sizeof(Api::GuestAddress);
                    std::array<Api::Byte, sizeof(Api::GuestAddress)> returnAddressBytes = { };
                    std::memcpy(returnAddressBytes.data(), &returnAddress, returnAddressBytes.size());
                    const Api::Result<void> writeResult = m_memorySpace.WriteGuestMemory(stackPointer, returnAddressBytes);
                    if (!writeResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, writeResult.Failure());
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    const Api::Result<void> stackResult = SetRegister(Api::X64Register::Rsp, stackPointer);
                    if (!stackResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, stackResult.Failure());
                        uc_emu_stop(m_engine);
                        return true;
                    }

                    const Api::Result<void> instructionResult = SetRegister(Api::X64Register::Rip, *m_redirectAddress);
                    if (!instructionResult)
                    {
                        SetTerminalState(Api::InvocationState::Faulted, Api::InvocationStopReason::Faulted, instructionResult.Failure());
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
                    (*m_activeEvent == Api::ExecutionEvent::BeforeMemoryRead || *m_activeEvent == Api::ExecutionEvent::BeforeMemoryWrite);
            }

            [[nodiscard]] bool OverlapsCurrentInstruction(Api::GuestAddress address, std::uint64_t size) const
            {
                if (m_currentInstructionSize == 0 || size == 0)
                    return false;

                const auto currentInstruction = Api::AddressRange(m_currentInstructionPointer, m_currentInstructionSize);
                const auto changedRange = Api::AddressRange(address, size);
                return currentInstruction.Overlaps(changedRange);
            }

            void SetTerminalState(
                Api::InvocationState state,
                Api::InvocationStopReason stopReason,
                std::optional<Api::Error> error)
            {
                if (m_state == Api::InvocationState::Running && m_hasRunningSince)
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
                    Api::InvocationState::Faulted,
                    Api::InvocationStopReason::Faulted,
                    Api::MakeError(Api::ErrorCode::ExecutionFault, "A host callback threw an exception", m_currentInstructionPointer));
                uc_emu_stop(m_engine);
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
            Core::MemorySpace m_memorySpace;
            uc_engine* m_engine = nullptr;
            std::unordered_map<Api::GuestAddress, PageState> m_pages = { };
            std::vector<PendingMemoryWrite> m_pendingMemoryWrites = { };
            Api::X64CpuState m_currentCpuState = { };
            Api::InvocationState m_state = { Api::InvocationState::Ready };
            Api::InvocationStopReason m_stopReason = { Api::InvocationStopReason::None };
            std::optional<Api::Error> m_error = { };
            std::optional<Api::ExecutionEvent> m_activeEvent = { };
            Api::InvocationControlRequest m_controlRequest = { Api::InvocationControlRequest::None };
            std::optional<Api::GuestAddress> m_redirectAddress = { };
            Api::GuestAddress m_currentInstructionPointer = 0;
            std::uint32_t m_currentInstructionSize = 0;
            std::uint64_t m_executedInstructions = 0;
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
