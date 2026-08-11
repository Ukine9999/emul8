#pragma once

#include <memory>

#include <Emul8/Api/Execution/Invocation.h>

namespace Emul8::Adapters::Unicorn
{
    [[nodiscard]] Api::Result<std::unique_ptr<Api::ICpu>> CreateUnicornCpu(const Api::CpuConfiguration& configuration);
}
