#pragma once

#include <Emul8/Api/X64VectorRegister.h>
#include <Emul8/Api/XmmValue.h>

namespace Emul8::Api
{
    struct VectorRegisterAssignment final
    {
        X64VectorRegister registerId = { X64VectorRegister::Xmm0 };
        XmmValue value = { };
    };
}
