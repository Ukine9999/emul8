#pragma once

#include <cstdint>

#include <Emul8/Api/Cpu/X64Register.h>

namespace Emul8::Api
{
    struct RegisterAssignment final
    {
        EX64Register registerId = { EX64Register::RAX };
        std::uint64_t value = 0;
    };
}
