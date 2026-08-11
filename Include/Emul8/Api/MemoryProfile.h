#pragma once

#include <memory>
#include <vector>

#include <Emul8/Api/Export.h>
#include <Emul8/Api/MemoryProfileBinding.h>

namespace Emul8::Api
{
    class EMUL8_API MemoryProfile final
    {
    public:
        MemoryProfile() = default;

        [[nodiscard]] const std::vector<MemoryProfileBinding>& GetBindings() const;

    private:
        explicit MemoryProfile(std::vector<MemoryProfileBinding> bindings);

        std::vector<MemoryProfileBinding> m_bindings = { };

        friend class MemoryProfileBuilder;
    };
}

#include <Emul8/Api/MemoryProfileBuilder.h>
