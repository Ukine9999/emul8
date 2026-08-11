#pragma once

#include <optional>
#include <utility>
#include <variant>

#include <Emul8/Api/Core/Error.h>

namespace Emul8::Api
{
    template <typename TValue>
    class [[nodiscard]] Result final
    {
    public:
        static Result Success(TValue value)
        {
            return Result(std::move(value));
        }

        static Result Failure(Error error)
        {
            return Result(std::move(error));
        }

        [[nodiscard]] bool IsSuccess() const
        {
            return std::holds_alternative<TValue>(m_value);
        }

        [[nodiscard]] explicit operator bool() const
        {
            return IsSuccess();
        }

        [[nodiscard]] TValue& Value()
        {
            return std::get<TValue>(m_value);
        }

        [[nodiscard]] const TValue& Value() const
        {
            return std::get<TValue>(m_value);
        }

        [[nodiscard]] TValue&& TakeValue() &&
        {
            return std::move(std::get<TValue>(m_value));
        }

        [[nodiscard]] Error& Failure()
        {
            return std::get<Error>(m_value);
        }

        [[nodiscard]] const Error& Failure() const
        {
            return std::get<Error>(m_value);
        }

    private:
        explicit Result(TValue value)
            : m_value(std::move(value))
        {
        }

        explicit Result(Error error)
            : m_value(std::move(error))
        {
        }

        std::variant<TValue, Error> m_value;
    };

    template <>
    class [[nodiscard]] Result<void> final
    {
    public:
        static Result Success()
        {
            return Result();
        }

        static Result Failure(Error error)
        {
            return Result(std::move(error));
        }

        [[nodiscard]] bool IsSuccess() const
        {
            return !m_error.has_value();
        }

        [[nodiscard]] explicit operator bool() const
        {
            return IsSuccess();
        }

        [[nodiscard]] Error& Failure()
        {
            return *m_error;
        }

        [[nodiscard]] const Error& Failure() const
        {
            return *m_error;
        }

    private:
        Result() = default;

        explicit Result(Error error)
            : m_error(std::move(error))
        {
        }

        std::optional<Error> m_error = { };
    };
}
