#pragma once

#include <cstdint>

#include <bit>
#include <concepts>
#include <cstring>
#include <type_traits>

#include <Emul8/Api/Cpu/ICpu.h>
#include <Emul8/Api/Execution/Invocation.h>
#include <Emul8/Api/Call/Win64CallFrameBuilder.h>

namespace Emul8::Api
{
    template <typename TValue>
    [[nodiscard]] Result<void> AddWin64Argument(Win64CallFrameBuilder& builder, TValue value)
    {
        if constexpr (std::is_pointer_v<TValue>)
            return builder.AddInteger(reinterpret_cast<std::uint64_t>(value));
        else if constexpr (std::is_integral_v<TValue> || std::is_enum_v<TValue>)
            return builder.AddInteger(static_cast<std::uint64_t>(value));
        else if constexpr (std::is_same_v<TValue, float>)
            return builder.AddFloating(value);
        else if constexpr (std::is_same_v<TValue, double>)
            return builder.AddFloating(value);
        else
            static_assert(std::is_same_v<TValue, void>, "Win64 typed calls support only scalars and pointers");
    }

    template <typename TResult, typename... TArguments>
    [[nodiscard]] Result<TResult> InvokeWin64(ICpu& cpu, std::uint64_t targetAddress, TArguments... arguments)
    {
        Win64CallFrameBuilder builder;
        Result<void> argumentResult = Result<void>::Success();
        ((argumentResult = argumentResult ? AddWin64Argument(builder, arguments) : argumentResult), ...);
        if (!argumentResult)
            return Result<TResult>::Failure(argumentResult.Failure());

        InvocationRequest request = { };
        request.targetAddress = targetAddress;
        request.callFrame = std::move(builder).Build();

        Result<std::unique_ptr<IInvocation>> invocationResult = cpu.BeginInvocation(request);
        if (!invocationResult)
            return Result<TResult>::Failure(invocationResult.Failure());

        std::unique_ptr<IInvocation> invocation = std::move(invocationResult).TakeValue();
        const InvocationResult result = invocation->Run();
        if (result.stopReason != EInvocationStopReason::RETURNED)
        {
            if (result.error.has_value())
                return Result<TResult>::Failure(*result.error);

            return Result<TResult>::Failure(MakeError(EErrorCode::EXECUTION_STOPPED, "Win64 invocation did not return"));
        }

        if constexpr (std::is_pointer_v<TResult>)
            return Result<TResult>::Success(reinterpret_cast<TResult>(result.cpuState.rax));
        else if constexpr (std::is_same_v<TResult, bool>)
            return Result<TResult>::Success((result.cpuState.rax & 0xff) != 0);
        else if constexpr (std::is_integral_v<TResult> || std::is_enum_v<TResult>)
            return Result<TResult>::Success(static_cast<TResult>(result.cpuState.rax));
        else if constexpr (std::is_same_v<TResult, float>)
        {
            float value = 0;
            std::memcpy(&value, result.cpuState.xmm[0].bytes.data(), sizeof(value));
            return Result<TResult>::Success(value);
        }
        else if constexpr (std::is_same_v<TResult, double>)
        {
            double value = 0;
            std::memcpy(&value, result.cpuState.xmm[0].bytes.data(), sizeof(value));
            return Result<TResult>::Success(value);
        }
        else
            static_assert(std::is_same_v<TResult, void>, "Win64 typed calls support only scalar return values");
    }
}
