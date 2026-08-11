#pragma once

#include <Emul8/Api/ExecutionRule.h>
#include <Emul8/Api/Export.h>
#include <Emul8/Spi/ExternalCallDisposition.h>
#include <Emul8/Spi/ExternalCallResponse.h>

namespace Emul8::Spi
{
    class EMUL8_API IExternalCallProvider
    {
    public:
        virtual ~IExternalCallProvider() = default;

        [[nodiscard]] virtual Api::Result<ExternalCallResponse> HandleCall(
            Api::GuestAddress targetAddress,
            Api::IExecutionControl& control,
            const Api::ExecutionSnapshot& snapshot) = 0;
    };
}
