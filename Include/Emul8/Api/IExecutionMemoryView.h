#pragma once

#include <span>

#include <Emul8/Api/Export.h>
#include <Emul8/Api/Result.h>
#include <Emul8/Api/Types.h>

namespace Emul8::Api
{
    class EMUL8_API IExecutionMemoryView
    {
    public:
        virtual ~IExecutionMemoryView() = default;

        [[nodiscard]] virtual Result<void> ReadMemory(GuestAddress address, std::span<Byte> destination) const = 0;
    };
}
