#pragma once

#include <memory>
#include <vector>

#include <Emul8/Api/ExecutionEvent.h>
#include <Emul8/Api/Export.h>
#include <Emul8/Api/IExecutionAction.h>
#include <Emul8/Api/IExecutionCondition.h>
#include <Emul8/Api/Result.h>

namespace Emul8::Api
{
    class EMUL8_API ExecutionRule final
    {
    public:
        [[nodiscard]] static Result<ExecutionRule> Create(
            ExecutionEvent event,
            std::vector<std::shared_ptr<const IExecutionCondition>> conditions,
            std::vector<std::shared_ptr<const IExecutionAction>> actions);

        [[nodiscard]] ExecutionEvent GetEvent() const;
        [[nodiscard]] const std::vector<std::shared_ptr<const IExecutionCondition>>& GetConditions() const;
        [[nodiscard]] const std::vector<std::shared_ptr<const IExecutionAction>>& GetActions() const;

    private:
        ExecutionRule(
            ExecutionEvent event,
            std::vector<std::shared_ptr<const IExecutionCondition>> conditions,
            std::vector<std::shared_ptr<const IExecutionAction>> actions);

        ExecutionEvent m_event = { ExecutionEvent::BeforeInstruction };
        std::vector<std::shared_ptr<const IExecutionCondition>> m_conditions = { };
        std::vector<std::shared_ptr<const IExecutionAction>> m_actions = { };
    };
}

#include <Emul8/Api/AllOfCondition.h>
#include <Emul8/Api/AnyOfCondition.h>
#include <Emul8/Api/CallbackCondition.h>
#include <Emul8/Api/CallbackExecutionAction.h>
#include <Emul8/Api/CallTargetCondition.h>
#include <Emul8/Api/ExecutionEvent.h>
#include <Emul8/Api/ExecutionRuleSet.h>
#include <Emul8/Api/ExecutionSnapshot.h>
#include <Emul8/Api/IExecutionAction.h>
#include <Emul8/Api/IExecutionCondition.h>
#include <Emul8/Api/IExecutionControl.h>
#include <Emul8/Api/IExecutionMemoryView.h>
#include <Emul8/Api/InstructionAddressCondition.h>
#include <Emul8/Api/InvocationControlRequest.h>
#include <Emul8/Api/MemoryPatternCondition.h>
#include <Emul8/Api/NotCondition.h>
#include <Emul8/Api/PatchMemoryAction.h>
#include <Emul8/Api/PauseExecutionAction.h>
#include <Emul8/Api/RegisterEqualsCondition.h>
#include <Emul8/Api/RedirectCallAction.h>
#include <Emul8/Api/RedirectInstructionAction.h>
#include <Emul8/Api/ReplaceCallAction.h>
#include <Emul8/Api/SetRegisterAction.h>
#include <Emul8/Api/SkipInstructionAction.h>
#include <Emul8/Api/StopExecutionAction.h>
