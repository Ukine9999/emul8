#pragma once

#include <memory>

#include <Emul8/Api/CpuConfiguration.h>
#include <Emul8/Api/Export.h>
#include <Emul8/Api/IInvocation.h>
#include <Emul8/Api/InvocationRequest.h>
#include <Emul8/Api/Result.h>

namespace Emul8::Api
{
    class EMUL8_API ICpu
    {
    public:
        virtual ~ICpu() = default;

        [[nodiscard]] virtual Result<std::unique_ptr<IInvocation>> BeginInvocation(const InvocationRequest& request) = 0;
    };

    [[nodiscard]] EMUL8_API Result<std::unique_ptr<ICpu>> CreateCpu(const CpuConfiguration& configuration);
}
