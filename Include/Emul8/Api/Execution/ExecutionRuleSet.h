#pragma once

#include <vector>

#include <Emul8/Api/Execution/ExecutionRule.h>

namespace Emul8::Api
{
    class ExecutionRuleSet final
    {
    public:
        ExecutionRuleSet() = default;
        explicit ExecutionRuleSet(std::vector<ExecutionRule> rules);

        [[nodiscard]] const std::vector<ExecutionRule>& GetRules() const;

    private:
        std::vector<ExecutionRule> m_rules = { };
    };
}
