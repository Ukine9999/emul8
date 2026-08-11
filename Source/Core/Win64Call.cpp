#include <Emul8/Api/Call/Win64Call.h>

#include <array>
#include <cstring>
#include <utility>

namespace Emul8::Api
{
    Result<void> Win64CallFrameBuilder::AddInteger(std::uint64_t value)
    {
        static constexpr std::array<EX64Register, 4> registers = {
            EX64Register::RCX,
            EX64Register::RDX,
            EX64Register::R8,
            EX64Register::R9};

        if (m_argumentIndex < registers.size())
            m_callFrame.registerAssignments.push_back(RegisterAssignment(registers[m_argumentIndex], value));
        else
        {
            std::vector<std::byte> bytes(sizeof(value));
            std::memcpy(bytes.data(), &value, sizeof(value));
            m_callFrame.stackWrites.push_back(StackWrite(0x28 + (m_argumentIndex - registers.size()) * sizeof(std::uint64_t), std::move(bytes)));
        }

        ++m_argumentIndex;
        return Result<void>::Success();
    }

    Result<void> Win64CallFrameBuilder::AddFloating(float value)
    {
        if (m_argumentIndex < 4)
        {
            auto vectorValue = XmmValue();
            std::memcpy(vectorValue.bytes.data(), &value, sizeof(value));
            m_callFrame.vectorRegisterAssignments.push_back(
                VectorRegisterAssignment(static_cast<EX64VectorRegister>(m_argumentIndex), vectorValue));
            ++m_argumentIndex;
            return Result<void>::Success();
        }

        std::vector<std::byte> bytes(sizeof(std::uint64_t));
        std::memcpy(bytes.data(), &value, sizeof(value));
        return AddStackBytes(std::move(bytes));
    }

    Result<void> Win64CallFrameBuilder::AddFloating(double value)
    {
        if (m_argumentIndex < 4)
        {
            auto vectorValue = XmmValue();
            std::memcpy(vectorValue.bytes.data(), &value, sizeof(value));
            m_callFrame.vectorRegisterAssignments.push_back(
                VectorRegisterAssignment(static_cast<EX64VectorRegister>(m_argumentIndex), vectorValue));
            ++m_argumentIndex;
            return Result<void>::Success();
        }

        std::vector<std::byte> bytes(sizeof(std::uint64_t));
        std::memcpy(bytes.data(), &value, sizeof(value));
        return AddStackBytes(std::move(bytes));
    }

    Result<void> Win64CallFrameBuilder::AddStackBytes(std::vector<std::byte> bytes)
    {
        if (bytes.size() > sizeof(std::uint64_t))
        {
            return Result<void>::Failure(
                MakeError(EErrorCode::INVALID_ARGUMENT, "A Win64 stack argument must fit one eight-byte slot"));
        }

        if (m_argumentIndex < 4)
        {
            return Result<void>::Failure(
                MakeError(EErrorCode::INVALID_ARGUMENT, "A raw stack argument requires four preceding register arguments"));
        }

        bytes.resize(sizeof(std::uint64_t));
        m_callFrame.stackWrites.push_back(StackWrite(0x28 + (m_argumentIndex - 4) * sizeof(std::uint64_t), std::move(bytes)));
        ++m_argumentIndex;
        return Result<void>::Success();
    }

    RawCallFrame Win64CallFrameBuilder::Build() &&
    {
        return std::move(m_callFrame);
    }
}
