#pragma once

#include <Emul8/Api/Execution/ExecutionRule.h>
#include <Emul8/Spi/SystemCallRequest.h>

namespace Emul8::Spi
{
    class ISystemCallProvider
    {
    public:
        virtual ~ISystemCallProvider() = default;

        [[nodiscard]] virtual Api::Result<bool> HandleSystemCall(const SystemCallRequest& request, Api::IExecutionControl& control, const Api::ExecutionSnapshot& snapshot) = 0;
    };
}
