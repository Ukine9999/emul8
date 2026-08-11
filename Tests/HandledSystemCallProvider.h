#pragma once

#include <cstddef>

#include <cstdint>

#include <Emul8/Api/Emul8.h>

namespace Emul8Tests
{
    class HandledSystemCallProvider final : public Emul8::Spi::ISystemCallProvider
    {
    public:
        Emul8::Api::Result<bool> HandleSystemCall(
            const Emul8::Spi::SystemCallRequest& request,
            Emul8::Api::IExecutionControl&,
            const Emul8::Api::ExecutionSnapshot&) override
        {
            m_serviceNumber = request.serviceNumber;
            return Emul8::Api::Result<bool>::Success(true);
        }

        [[nodiscard]] std::uint64_t GetServiceNumber() const
        {
            return m_serviceNumber;
        }

    private:
        std::uint64_t m_serviceNumber = 0;
    };
}
