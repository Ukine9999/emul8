#pragma once

#include <cstdint>

#include <Emul8/Api/Execution/ExecutionRule.h>
#include <Emul8/Spi/ExternalCallDisposition.h>
#include <Emul8/Spi/ExternalCallResponse.h>

namespace Emul8::Spi
{
    class IExternalCallProvider
    {
    public:
        virtual ~IExternalCallProvider() = default;

        [[nodiscard]] virtual Api::Result<ExternalCallResponse> HandleCall(std::uint64_t targetAddress, Api::IExecutionControl& control, const Api::ExecutionSnapshot& snapshot) = 0;
    };
}
