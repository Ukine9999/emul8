#include "UnicornCpu.h"

#include <utility>

namespace Emul8::Adapters::Unicorn
{
    [[nodiscard]] Api::Result<std::unique_ptr<Api::IInvocation>> CreateUnicornInvocation(
        const Api::ComponentProfile& componentProfile,
        const Api::InvocationMemoryLayout& memoryLayout,
        const Api::ExecutionLimits& executionLimits,
        const Api::InvocationRequest& request);

    namespace
    {
        class UnicornCpu final : public Api::ICpu
        {
        public:
            explicit UnicornCpu(Api::CpuConfiguration configuration)
                : m_configuration(std::move(configuration))
            {
            }

            Api::Result<std::unique_ptr<Api::IInvocation>> BeginInvocation(const Api::InvocationRequest& request) override
            {
                const Api::ComponentProfile& componentProfile = request.componentProfileOverride.has_value()
                    ? *request.componentProfileOverride
                    : m_configuration.componentProfile;
                const Api::InvocationMemoryLayout& memoryLayout = request.memoryLayoutOverride.has_value()
                    ? *request.memoryLayoutOverride
                    : m_configuration.memoryLayout;
                const Api::ExecutionLimits& executionLimits = request.executionLimitsOverride.has_value()
                    ? *request.executionLimitsOverride
                    : m_configuration.executionLimits;

                if (!componentProfile.GetMemoryProvider())
                {
                    return Api::Result<std::unique_ptr<Api::IInvocation>>::Failure(
                        Api::MakeError(Api::EErrorCode::MISSING_COMPONENT, "The effective component profile has no memory provider"));
                }

                return CreateUnicornInvocation(componentProfile, memoryLayout, executionLimits, request);
            }

        private:
            Api::CpuConfiguration m_configuration;
        };
    }

    Api::Result<std::unique_ptr<Api::ICpu>> CreateUnicornCpu(const Api::CpuConfiguration& configuration)
    {
        if (!configuration.componentProfile.GetMemoryProvider())
        {
            return Api::Result<std::unique_ptr<Api::ICpu>>::Failure(
                Api::MakeError(Api::EErrorCode::MISSING_COMPONENT, "A CPU requires a memory provider"));
        }

        std::unique_ptr<Api::ICpu> cpu(new UnicornCpu(configuration));
        return Api::Result<std::unique_ptr<Api::ICpu>>::Success(std::move(cpu));
    }
}
