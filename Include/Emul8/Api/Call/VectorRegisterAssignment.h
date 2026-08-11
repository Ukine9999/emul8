#pragma once

#include <Emul8/Api/Cpu/X64VectorRegister.h>
#include <Emul8/Api/Cpu/XmmValue.h>

namespace Emul8::Api
{
    struct VectorRegisterAssignment final
    {
        EX64VectorRegister registerId = { EX64VectorRegister::XMM0 };
        XmmValue value = { };
    };
}
