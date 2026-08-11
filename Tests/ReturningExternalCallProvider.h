#pragma once

#include <cstddef>

#include <memory>

#include <Emul8/Api/Emul8.h>

namespace Emul8Tests
{
    class ReturningExternalCallProvider final : public Emul8::Spi::IExternalCallProvider
    {
    public:
        explicit ReturningExternalCallProvider(std::uint64_t targetAddress)
            : m_targetAddress(targetAddress)
        {
        }

        Emul8::Api::Result<Emul8::Spi::ExternalCallResponse> HandleCall(
            std::uint64_t targetAddress,
            Emul8::Api::IExecutionControl& control,
            const Emul8::Api::ExecutionSnapshot&) override
        {
            if (targetAddress != m_targetAddress)
                return Emul8::Api::Result<Emul8::Spi::ExternalCallResponse>::Success(Emul8::Spi::ExternalCallResponse());

            m_wasCalled = true;
            const Emul8::Api::Result<void> registerResult = control.SetRegister(Emul8::Api::EX64Register::RAX, 91);
            if (!registerResult)
                return Emul8::Api::Result<Emul8::Spi::ExternalCallResponse>::Failure(registerResult.Failure());

            return Emul8::Api::Result<Emul8::Spi::ExternalCallResponse>::Success(
                Emul8::Spi::ExternalCallResponse(Emul8::Spi::EExternalCallDisposition::RETURN_TO_CALLER, 0));
        }

        [[nodiscard]] bool WasCalled() const
        {
            return m_wasCalled;
        }

    private:
        std::uint64_t m_targetAddress = 0;
        bool m_wasCalled = false;
    };
}
