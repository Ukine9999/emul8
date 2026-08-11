#pragma once

#include <cstdint>

#include <Emul8/Api/X64Register.h>

namespace Emul8::Api
{
    struct RegisterAssignment final
    {
        X64Register registerId = { X64Register::Rax };
        std::uint64_t value = 0;
    };
}
