#pragma once

#include <vector>

#include <Emul8/Api/ExecutionRule.h>
#include <Emul8/Api/Export.h>

namespace Emul8::Api
{
    class EMUL8_API ExecutionRuleSet final
    {
    public:
        ExecutionRuleSet() = default;
        explicit ExecutionRuleSet(std::vector<ExecutionRule> rules);

        [[nodiscard]] const std::vector<ExecutionRule>& GetRules() const;

    private:
        std::vector<ExecutionRule> m_rules = { };
    };
}
