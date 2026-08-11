#include <Windows.h>

#include <cstdint>
#include <iostream>

namespace
{
    constexpr std::uint64_t MarkerValue = 0x1122334455667788ull;
}

extern "C" __declspec(dllexport) volatile std::uintptr_t MarkerAddress = 0;

extern "C" __declspec(dllexport) __declspec(noinline) std::uint64_t WriteMarker(std::uint8_t* destination)
{
    *reinterpret_cast<volatile std::uint64_t*>(destination) = MarkerValue;
    return MarkerValue;
}

int main()
{
    std::cout << std::hex << reinterpret_cast<std::uintptr_t>(&WriteMarker) << '\n';
    std::cout << std::hex << reinterpret_cast<std::uintptr_t>(&MarkerAddress) << '\n';
    std::cout.flush();

    while (MarkerAddress == 0)
        Sleep(1);

    while (*reinterpret_cast<volatile std::uint64_t*>(MarkerAddress) != MarkerValue)
        Sleep(1);

    std::cout << "verified\n";
    std::cout.flush();
    return 0;
}
