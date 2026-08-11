#include <Emul8/Api/Execution/Invocation.h>

#include "../Adapters/Unicorn/UnicornCpu.h"

namespace Emul8::Api
{
    Result<std::unique_ptr<ICpu>> CreateCpu(const CpuConfiguration& configuration)
    {
        return Adapters::Unicorn::CreateUnicornCpu(configuration);
    }
}
