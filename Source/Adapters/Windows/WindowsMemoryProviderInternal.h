#pragma once

#include <Windows.h>

#include <cstdint>
#include <span>
#include <string>

#include <Emul8/Api/Result.h>

namespace Emul8::Adapters::Windows::Internal
{
    [[nodiscard]] inline Api::MemoryPermission TranslateProtection(DWORD protection)
    {
        if ((protection & PAGE_GUARD) != 0 || (protection & PAGE_NOACCESS) != 0)
            return Api::MemoryPermission::None;

        const DWORD baseProtection = protection & 0xff;
        switch (baseProtection)
        {
        case PAGE_READONLY:
            return Api::MemoryPermission::Read;
        case PAGE_READWRITE:
        case PAGE_WRITECOPY:
            return Api::MemoryPermission::Read | Api::MemoryPermission::Write;
        case PAGE_EXECUTE:
            return Api::MemoryPermission::Execute;
        case PAGE_EXECUTE_READ:
            return Api::MemoryPermission::Read | Api::MemoryPermission::Execute;
        case PAGE_EXECUTE_READWRITE:
        case PAGE_EXECUTE_WRITECOPY:
            return Api::MemoryPermission::Read | Api::MemoryPermission::Write | Api::MemoryPermission::Execute;
        default:
            return Api::MemoryPermission::None;
        }
    }

    [[nodiscard]] inline Api::Error MakeWindowsMemoryError(Api::ErrorCode code, const char* operation, Api::GuestAddress address)
    {
        return Api::MakeError(code, std::string(operation) + " failed with Win32 error " + std::to_string(GetLastError()), address);
    }

    [[nodiscard]] inline Api::Result<Api::MemoryRegion> QueryProcessMemory(HANDLE processHandle, Api::GuestAddress address)
    {
        auto information = MEMORY_BASIC_INFORMATION();
        const SIZE_T querySize = VirtualQueryEx(
            processHandle,
            reinterpret_cast<LPCVOID>(static_cast<std::uintptr_t>(address)),
            &information,
            sizeof(information));
        if (querySize == 0)
            return Api::Result<Api::MemoryRegion>::Failure(MakeWindowsMemoryError(Api::ErrorCode::MemoryUnavailable, "VirtualQueryEx", address));

        Api::MemoryPermission permissions = Api::MemoryPermission::None;
        if (information.State == MEM_COMMIT)
            permissions = TranslateProtection(information.Protect);

        return Api::Result<Api::MemoryRegion>::Success(Api::MemoryRegion(
            Api::AddressRange(
                reinterpret_cast<Api::GuestAddress>(information.BaseAddress),
                static_cast<std::uint64_t>(information.RegionSize)),
            permissions));
    }

    [[nodiscard]] inline Api::Result<void> ReadProcessMemoryExact(
        HANDLE processHandle,
        Api::GuestAddress address,
        std::span<Api::Byte> destination)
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
            return Api::Result<void>::Failure(MakeWindowsMemoryError(Api::ErrorCode::MemoryReadFailed, "ReadProcessMemory", address));

        return Api::Result<void>::Success();
    }

    [[nodiscard]] inline Api::Result<void> WriteProcessMemoryExact(
        HANDLE processHandle,
        Api::GuestAddress address,
        std::span<const Api::Byte> source)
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
            return Api::Result<void>::Failure(MakeWindowsMemoryError(Api::ErrorCode::MemoryWriteFailed, "WriteProcessMemory", address));

        return Api::Result<void>::Success();
    }
}
