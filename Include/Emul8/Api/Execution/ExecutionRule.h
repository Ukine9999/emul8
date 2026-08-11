#pragma once

#include <memory>
#include <vector>

#include <Emul8/Api/Execution/ExecutionEvent.h>
#include <Emul8/Api/Execution/IExecutionAction.h>
#include <Emul8/Api/Execution/IExecutionCondition.h>
#include <Emul8/Api/Core/Result.h>

namespace Emul8::Api
{
    class ExecutionRule final
    {
    public:
        [[nodiscard]] static Result<ExecutionRule> Create(EExecutionEvent event, std::vector<std::shared_ptr<const IExecutionCondition>> conditions, std::vector<std::shared_ptr<const IExecutionAction>> actions);

        [[nodiscard]] EExecutionEvent GetEvent() const;
        [[nodiscard]] const std::vector<std::shared_ptr<const IExecutionCondition>>& GetConditions() const;
        [[nodiscard]] const std::vector<std::shared_ptr<const IExecutionAction>>& GetActions() const;

    private:
        ExecutionRule(EExecutionEvent event, std::vector<std::shared_ptr<const IExecutionCondition>> conditions, std::vector<std::shared_ptr<const IExecutionAction>> actions);

        EExecutionEvent m_event = { EExecutionEvent::BEFORE_INSTRUCTION };
        std::vector<std::shared_ptr<const IExecutionCondition>> m_conditions = { };
        std::vector<std::shared_ptr<const IExecutionAction>> m_actions = { };
    };
}

#include <Emul8/Api/Execution/Conditions/AllOfCondition.h>
#include <Emul8/Api/Execution/Conditions/AnyOfCondition.h>
#include <Emul8/Api/Execution/Conditions/CallbackCondition.h>
#include <Emul8/Api/Execution/Actions/CallbackExecutionAction.h>
#include <Emul8/Api/Execution/Conditions/CallTargetCondition.h>
#include <Emul8/Api/Execution/ExecutionEvent.h>
#include <Emul8/Api/Execution/ExecutionRuleSet.h>
#include <Emul8/Api/Execution/ExecutionSnapshot.h>
#include <Emul8/Api/Execution/IExecutionAction.h>
#include <Emul8/Api/Execution/IExecutionCondition.h>
#include <Emul8/Api/Execution/IExecutionControl.h>
#include <Emul8/Api/Execution/IExecutionMemoryView.h>
#include <Emul8/Api/Execution/Conditions/InstructionAddressCondition.h>
#include <Emul8/Api/Execution/InvocationControlRequest.h>
#include <Emul8/Api/Execution/Conditions/MemoryPatternCondition.h>
#include <Emul8/Api/Execution/Conditions/NotCondition.h>
#include <Emul8/Api/Execution/Actions/PatchMemoryAction.h>
#include <Emul8/Api/Execution/Actions/PauseExecutionAction.h>
#include <Emul8/Api/Execution/Conditions/RegisterEqualsCondition.h>
#include <Emul8/Api/Execution/Actions/RedirectCallAction.h>
#include <Emul8/Api/Execution/Actions/RedirectInstructionAction.h>
#include <Emul8/Api/Execution/Actions/ReplaceCallAction.h>
#include <Emul8/Api/Execution/Actions/SetRegisterAction.h>
#include <Emul8/Api/Execution/Actions/SkipInstructionAction.h>
#include <Emul8/Api/Execution/Actions/StopExecutionAction.h>
