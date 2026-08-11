#pragma once

#include <memory>

#include <Emul8/Api/Emul8.h>

namespace Emul8Tests
{
    class ReturningExternalCallProvider final : public Emul8::Spi::IExternalCallProvider
    {
    public:
        explicit ReturningExternalCallProvider(Emul8::Api::GuestAddress targetAddress)
            : m_targetAddress(targetAddress)
        {
        }

        Emul8::Api::Result<Emul8::Spi::ExternalCallResponse> HandleCall(
            Emul8::Api::GuestAddress targetAddress,
            Emul8::Api::IExecutionControl& control,
            const Emul8::Api::ExecutionSnapshot&) override
        {
            if (targetAddress != m_targetAddress)
                return Emul8::Api::Result<Emul8::Spi::ExternalCallResponse>::Success(Emul8::Spi::ExternalCallResponse());

            m_wasCalled = true;
            const Emul8::Api::Result<void> registerResult = control.SetRegister(Emul8::Api::X64Register::Rax, 91);
            if (!registerResult)
                return Emul8::Api::Result<Emul8::Spi::ExternalCallResponse>::Failure(registerResult.Failure());

            return Emul8::Api::Result<Emul8::Spi::ExternalCallResponse>::Success(
                Emul8::Spi::ExternalCallResponse(Emul8::Spi::ExternalCallDisposition::ReturnToCaller, 0));
        }

        [[nodiscard]] bool WasCalled() const
        {
            return m_wasCalled;
        }

    private:
        Emul8::Api::GuestAddress m_targetAddress = 0;
        bool m_wasCalled = false;
    };
}
