#include <Emul8/Api/ExecutionRule.h>

#include <algorithm>
#include <utility>

namespace Emul8::Api
{
    Result<ExecutionRule> ExecutionRule::Create(
        ExecutionEvent event,
        std::vector<std::shared_ptr<const IExecutionCondition>> conditions,
        std::vector<std::shared_ptr<const IExecutionAction>> actions)
    {
        if (actions.empty())
            return Result<ExecutionRule>::Failure(MakeError(ErrorCode::InvalidArgument, "An execution rule requires an action"));

        for (const std::shared_ptr<const IExecutionCondition>& condition : conditions)
        {
            if (!condition)
                return Result<ExecutionRule>::Failure(MakeError(ErrorCode::InvalidArgument, "An execution rule contains a null condition"));
        }

        for (const std::shared_ptr<const IExecutionAction>& action : actions)
        {
            if (!action)
                return Result<ExecutionRule>::Failure(MakeError(ErrorCode::InvalidArgument, "An execution rule contains a null action"));
        }

        return Result<ExecutionRule>::Success(ExecutionRule(event, std::move(conditions), std::move(actions)));
    }

    ExecutionRule::ExecutionRule(
        ExecutionEvent event,
        std::vector<std::shared_ptr<const IExecutionCondition>> conditions,
        std::vector<std::shared_ptr<const IExecutionAction>> actions)
        : m_event(event),
          m_conditions(std::move(conditions)),
          m_actions(std::move(actions))
    {
    }

    ExecutionEvent ExecutionRule::GetEvent() const
    {
        return m_event;
    }

    const std::vector<std::shared_ptr<const IExecutionCondition>>& ExecutionRule::GetConditions() const
    {
        return m_conditions;
    }

    const std::vector<std::shared_ptr<const IExecutionAction>>& ExecutionRule::GetActions() const
    {
        return m_actions;
    }

    ExecutionRuleSet::ExecutionRuleSet(std::vector<ExecutionRule> rules)
        : m_rules(std::move(rules))
    {
    }

    const std::vector<ExecutionRule>& ExecutionRuleSet::GetRules() const
    {
        return m_rules;
    }

    InstructionAddressCondition::InstructionAddressCondition(GuestAddress address)
        : m_address(address)
    {
    }

    Result<bool> InstructionAddressCondition::Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView&) const
    {
        return Result<bool>::Success(snapshot.instructionPointer == m_address);
    }

    CallTargetCondition::CallTargetCondition(GuestAddress address)
        : m_address(address)
    {
    }

    Result<bool> CallTargetCondition::Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView&) const
    {
        return Result<bool>::Success(snapshot.callTarget.has_value() && *snapshot.callTarget == m_address);
    }

    RegisterEqualsCondition::RegisterEqualsCondition(X64Register registerId, std::uint64_t value, std::uint64_t mask)
        : m_registerId(registerId),
          m_value(value),
          m_mask(mask)
    {
    }

    Result<bool> RegisterEqualsCondition::Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView&) const
    {
        return Result<bool>::Success((snapshot.cpuState.GetRegister(m_registerId) & m_mask) == (m_value & m_mask));
    }

    MemoryPatternCondition::MemoryPatternCondition(GuestAddress address, std::vector<Byte> expectedBytes)
        : m_address(address),
          m_expectedBytes(std::move(expectedBytes))
    {
    }

    Result<bool> MemoryPatternCondition::Matches(const ExecutionSnapshot&, const IExecutionMemoryView& memoryView) const
    {
        if (m_expectedBytes.empty())
            return Result<bool>::Failure(MakeError(ErrorCode::InvalidArgument, "A memory pattern condition requires bytes", m_address));

        std::vector<Byte> actualBytes(m_expectedBytes.size());
        const Result<void> readResult = memoryView.ReadMemory(m_address, actualBytes);
        if (!readResult)
            return Result<bool>::Failure(readResult.Failure());

        return Result<bool>::Success(actualBytes == m_expectedBytes);
    }

    AllOfCondition::AllOfCondition(std::vector<std::shared_ptr<const IExecutionCondition>> conditions)
        : m_conditions(std::move(conditions))
    {
    }

    Result<bool> AllOfCondition::Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const
    {
        for (const std::shared_ptr<const IExecutionCondition>& condition : m_conditions)
        {
            if (!condition)
                return Result<bool>::Failure(MakeError(ErrorCode::InvalidArgument, "An all-of condition contains a null condition"));

            const Result<bool> conditionResult = condition->Matches(snapshot, memoryView);
            if (!conditionResult)
                return Result<bool>::Failure(conditionResult.Failure());

            if (!conditionResult.Value())
                return Result<bool>::Success(false);
        }

        return Result<bool>::Success(true);
    }

    AnyOfCondition::AnyOfCondition(std::vector<std::shared_ptr<const IExecutionCondition>> conditions)
        : m_conditions(std::move(conditions))
    {
    }

    Result<bool> AnyOfCondition::Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const
    {
        for (const std::shared_ptr<const IExecutionCondition>& condition : m_conditions)
        {
            if (!condition)
                return Result<bool>::Failure(MakeError(ErrorCode::InvalidArgument, "An any-of condition contains a null condition"));

            const Result<bool> conditionResult = condition->Matches(snapshot, memoryView);
            if (!conditionResult)
                return Result<bool>::Failure(conditionResult.Failure());

            if (conditionResult.Value())
                return Result<bool>::Success(true);
        }

        return Result<bool>::Success(false);
    }

    NotCondition::NotCondition(std::shared_ptr<const IExecutionCondition> condition)
        : m_condition(std::move(condition))
    {
    }

    Result<bool> NotCondition::Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const
    {
        if (!m_condition)
            return Result<bool>::Failure(MakeError(ErrorCode::InvalidArgument, "A not condition requires a condition"));

        const Result<bool> conditionResult = m_condition->Matches(snapshot, memoryView);
        if (!conditionResult)
            return Result<bool>::Failure(conditionResult.Failure());

        return Result<bool>::Success(!conditionResult.Value());
    }

    CallbackCondition::CallbackCondition(Callback callback)
        : m_callback(std::move(callback))
    {
    }

    Result<bool> CallbackCondition::Matches(const ExecutionSnapshot& snapshot, const IExecutionMemoryView& memoryView) const
    {
        if (!m_callback)
            return Result<bool>::Failure(MakeError(ErrorCode::InvalidArgument, "A callback condition requires a callback"));

        return m_callback(snapshot, memoryView);
    }

    Result<void> PauseExecutionAction::Apply(IExecutionControl& control, const ExecutionSnapshot&) const
    {
        return control.RequestPause();
    }

    Result<void> StopExecutionAction::Apply(IExecutionControl& control, const ExecutionSnapshot&) const
    {
        return control.RequestStop();
    }

    SetRegisterAction::SetRegisterAction(X64Register registerId, std::uint64_t value)
        : m_registerId(registerId),
          m_value(value)
    {
    }

    Result<void> SetRegisterAction::Apply(IExecutionControl& control, const ExecutionSnapshot&) const
    {
        return control.SetRegister(m_registerId, m_value);
    }

    PatchMemoryAction::PatchMemoryAction(GuestAddress address, std::vector<Byte> bytes, MirrorWriteMode writeMode)
        : m_address(address),
          m_bytes(std::move(bytes)),
          m_writeMode(writeMode)
    {
    }

    Result<void> PatchMemoryAction::Apply(IExecutionControl& control, const ExecutionSnapshot&) const
    {
        if (m_bytes.empty())
            return Result<void>::Failure(MakeError(ErrorCode::InvalidArgument, "A patch action requires bytes", m_address));

        return control.PatchMemory(m_address, m_bytes, m_writeMode);
    }

    Result<void> SkipInstructionAction::Apply(IExecutionControl& control, const ExecutionSnapshot&) const
    {
        return control.SkipCurrentInstruction();
    }

    RedirectInstructionAction::RedirectInstructionAction(GuestAddress address)
        : m_address(address)
    {
    }

    Result<void> RedirectInstructionAction::Apply(IExecutionControl& control, const ExecutionSnapshot&) const
    {
        return control.RedirectCurrentInstruction(m_address);
    }

    RedirectCallAction::RedirectCallAction(GuestAddress address)
        : m_address(address)
    {
    }

    Result<void> RedirectCallAction::Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const
    {
        if (snapshot.event != ExecutionEvent::BeforeCall)
        {
            return Result<void>::Failure(
                MakeError(ErrorCode::InvalidState, "A call redirect can run only at a call event", snapshot.instructionPointer));
        }

        return control.RedirectCurrentCall(m_address);
    }

    CallbackExecutionAction::CallbackExecutionAction(Callback callback)
        : m_callback(std::move(callback))
    {
    }

    Result<void> CallbackExecutionAction::Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const
    {
        if (!m_callback)
            return Result<void>::Failure(MakeError(ErrorCode::InvalidArgument, "A callback action requires a callback"));

        return m_callback(control, snapshot);
    }

    ReplaceCallAction::ReplaceCallAction(std::shared_ptr<const IExecutionAction> replacement)
        : m_replacement(std::move(replacement))
    {
    }

    Result<void> ReplaceCallAction::Apply(IExecutionControl& control, const ExecutionSnapshot& snapshot) const
    {
        if (snapshot.event != ExecutionEvent::BeforeCall)
            return Result<void>::Failure(MakeError(ErrorCode::InvalidState, "A call replacement can run only at a call event", snapshot.instructionPointer));

        if (!m_replacement)
            return Result<void>::Failure(MakeError(ErrorCode::InvalidArgument, "A call replacement requires an action", snapshot.instructionPointer));

        const Result<void> replacementResult = m_replacement->Apply(control, snapshot);
        if (!replacementResult)
            return replacementResult;

        if (control.GetPendingControlRequest() != InvocationControlRequest::None)
            return Result<void>::Success();

        return control.SkipCurrentInstruction();
    }
}
