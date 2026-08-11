#pragma once

#include <cstddef>

#include <Windows.h>

#include <cstdint>
#include <span>
#include <string>

#include <Emul8/Api/Core/Result.h>

namespace Emul8::Adapters::Windows::Internal
{
    [[nodiscard]] inline Api::EMemoryPermission TranslateProtection(DWORD protection)
    {
        if ((protection & PAGE_GUARD) != 0 || (protection & PAGE_NOACCESS) != 0)
            return Api::EMemoryPermission::NONE;

        const DWORD baseProtection = protection & 0xff;
        switch (baseProtection)
        {
        case PAGE_READONLY:
            return Api::EMemoryPermission::READ;
        case PAGE_READWRITE:
        case PAGE_WRITECOPY:
            return Api::EMemoryPermission::READ | Api::EMemoryPermission::WRITE;
        case PAGE_EXECUTE:
            return Api::EMemoryPermission::EXECUTE;
        case PAGE_EXECUTE_READ:
            return Api::EMemoryPermission::READ | Api::EMemoryPermission::EXECUTE;
        case PAGE_EXECUTE_READWRITE:
        case PAGE_EXECUTE_WRITECOPY:
            return Api::EMemoryPermission::READ | Api::EMemoryPermission::WRITE | Api::EMemoryPermission::EXECUTE;
        default:
            return Api::EMemoryPermission::NONE;
        }
    }

    [[nodiscard]] inline Api::Error MakeWindowsMemoryError(Api::EErrorCode code, const char* operation, std::uint64_t address)
    {
        return Api::MakeError(code, std::string(operation) + " failed with Win32 error " + std::to_string(GetLastError()), address);
    }

    [[nodiscard]] inline Api::Result<Api::MemoryRegion> QueryProcessMemory(HANDLE processHandle, std::uint64_t address)
    {
        auto information = MEMORY_BASIC_INFORMATION();
        const SIZE_T querySize = VirtualQueryEx(
            processHandle,
            reinterpret_cast<LPCVOID>(static_cast<std::uintptr_t>(address)),
            &information,
            sizeof(information));
        if (querySize == 0)
            return Api::Result<Api::MemoryRegion>::Failure(MakeWindowsMemoryError(Api::EErrorCode::MEMORY_UNAVAILABLE, "VirtualQueryEx", address));

        Api::EMemoryPermission permissions = Api::EMemoryPermission::NONE;
        if (information.State == MEM_COMMIT)
            permissions = TranslateProtection(information.Protect);

        return Api::Result<Api::MemoryRegion>::Success(Api::MemoryRegion(
            Api::AddressRange(
                reinterpret_cast<std::uint64_t>(information.BaseAddress),
                static_cast<std::uint64_t>(information.RegionSize)),
            permissions));
    }

    [[nodiscard]] inline Api::Result<void> ReadProcessMemoryExact(HANDLE processHandle, std::uint64_t address, std::span<std::byte> destination)
    {
        if (destination.empty())
            return Api::Result<void>::Success();

        SIZE_T bytesRead = 0;
        const BOOL readResult = ReadProcessMemory(
            processHandle,
            reinterpret_cast<LPCVOID>(static_cast<std::uintptr_t>(address)),
            destination.data(),
            destination.size(),
            &bytesRead);
        if (!readResult || bytesRead != destination.size())
            return Api::Result<void>::Failure(MakeWindowsMemoryError(Api::EErrorCode::MEMORY_READ_FAILED, "ReadProcessMemory", address));

        return Api::Result<void>::Success();
    }

    [[nodiscard]] inline Api::Result<void> WriteProcessMemoryExact(HANDLE processHandle, std::uint64_t address, std::span<const std::byte> source)
    {
        if (source.empty())
            return Api::Result<void>::Success();

        SIZE_T bytesWritten = 0;
        const BOOL writeResult = WriteProcessMemory(
            processHandle,
            reinterpret_cast<LPVOID>(static_cast<std::uintptr_t>(address)),
            source.data(),
            source.size(),
            &bytesWritten);
        if (!writeResult || bytesWritten != source.size())
            return Api::Result<void>::Failure(MakeWindowsMemoryError(Api::EErrorCode::MEMORY_WRITE_FAILED, "WriteProcessMemory", address));

        return Api::Result<void>::Success();
    }
}
