#pragma once

#include <vector>

#include <Emul8/Api/RegisterAssignment.h>
#include <Emul8/Api/StackWrite.h>
#include <Emul8/Api/VectorRegisterAssignment.h>

namespace Emul8::Api
{
    struct RawCallFrame final
    {
        std::vector<RegisterAssignment> registerAssignments = { };
        std::vector<VectorRegisterAssignment> vectorRegisterAssignments = { };
        std::vector<StackWrite> stackWrites = { };
    };
}
