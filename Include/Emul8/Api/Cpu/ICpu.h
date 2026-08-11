#pragma once

#include <memory>

#include <Emul8/Api/Cpu/CpuConfiguration.h>
#include <Emul8/Api/Execution/IInvocation.h>
#include <Emul8/Api/Execution/InvocationRequest.h>
#include <Emul8/Api/Core/Result.h>

namespace Emul8::Api
{
    class ICpu
    {
    public:
        virtual ~ICpu() = default;

        [[nodiscard]] virtual Result<std::unique_ptr<IInvocation>> BeginInvocation(const InvocationRequest& request) = 0;
    };

    [[nodiscard]] Result<std::unique_ptr<ICpu>> CreateCpu(const CpuConfiguration& configuration);
}
