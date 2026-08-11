#pragma once

#include <vector>

#include <Emul8/Api/Call/RegisterAssignment.h>
#include <Emul8/Api/Call/StackWrite.h>
#include <Emul8/Api/Call/VectorRegisterAssignment.h>

namespace Emul8::Api
{
    struct RawCallFrame final
    {
        std::vector<RegisterAssignment> registerAssignments = { };
        std::vector<VectorRegisterAssignment> vectorRegisterAssignments = { };
        std::vector<StackWrite> stackWrites = { };
    };
}
