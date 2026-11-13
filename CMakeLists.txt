cmake_minimum_required(VERSION 3.24)

project(Emul8 VERSION 0.1.0 LANGUAGES C CXX)

include(FetchContent)
include(CTest)

option(EMUL8_BUILD_TESTS "Build Emul8 tests" ${PROJECT_IS_TOP_LEVEL})
option(EMUL8_WARNINGS_AS_ERRORS "Treat Emul8 warnings as errors" ON)

set(FETCHCONTENT_QUIET OFF)
set(UNICORN_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(UNICORN_BUILD_SAMPLES OFF CACHE BOOL "" FORCE)
set(UNICORN_INSTALL OFF CACHE BOOL "" FORCE)
set(UNICORN_ARCH "x86" CACHE STRING "" FORCE)
set(ZYDIS_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(ZYDIS_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(ZYDIS_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ZYDIS_BUILD_SHARED_LIB OFF CACHE BOOL "" FORCE)

set(EMUL8_UNICORN_PATCH_COMMAND)
if(WIN32)
    find_package(Git REQUIRED)
    set(EMUL8_UNICORN_PATCH_COMMAND
        PATCH_COMMAND "${GIT_EXECUTABLE}" apply --ignore-whitespace
            "${CMAKE_CURRENT_SOURCE_DIR}/Dependencies/Unicorn/WindowsTimeout.patch"
    )
endif()

FetchContent_Declare(
    Unicorn
    GIT_REPOSITORY https://github.com/unicorn-engine/unicorn.git
    GIT_TAG 8028ec436f2d9376525352dd38ed9ed6b9f6be10
    GIT_SHALLOW TRUE
    ${EMUL8_UNICORN_PATCH_COMMAND}
)

FetchContent_Declare(
    Zydis
    GIT_REPOSITORY https://github.com/zyantific/zydis.git
    GIT_TAG a2278f1d254e492f6a6b39f6cb5d1f5d515659dc
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(Unicorn Zydis)

add_library(Emul8
    Source/Core/ComponentProfile.cpp
    Source/Core/CpuState.cpp
    Source/Core/ExecutionRule.cpp
    Source/Core/MemoryProfile.cpp
    Source/Core/MemorySpace.cpp
    Source/Core/Win64Call.cpp
    Source/Adapters/Unicorn/UnicornCpu.cpp
    Source/Adapters/Unicorn/UnicornCpuFactory.cpp
    Source/Adapters/Windows/CurrentProcessMemoryProvider.cpp
    Source/Adapters/Windows/CurrentProcessWindowsEnvironmentProvider.cpp
    Source/Adapters/Windows/RemoteProcessMemoryProvider.cpp
    Source/Adapters/Windows/RemoteProcessWindowsEnvironmentProvider.cpp
    Source/Adapters/Windows/WindowsImportCatalog.cpp
    Source/Adapters/Windows/WindowsModuleCatalog.cpp
    Source/Composition/Emul8Factory.cpp
)

add_library(Emul8::Emul8 ALIAS Emul8)

target_compile_features(Emul8 PUBLIC cxx_std_20)
target_include_directories(Emul8
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Include>
        $<INSTALL_INTERFACE:include>
)
target_link_libraries(Emul8 PRIVATE unicorn Zydis)
target_compile_definitions(Emul8 PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

if(BUILD_SHARED_LIBS AND WIN32)
    set_target_properties(Emul8 PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
endif()

if(MSVC)
    target_compile_options(Emul8 PRIVATE /W4 /permissive- /Zc:__cplusplus)
    if(EMUL8_WARNINGS_AS_ERRORS)
        target_compile_options(Emul8 PRIVATE /WX)
    endif()
else()
    target_compile_options(Emul8 PRIVATE -Wall -Wextra -Wpedantic)
    if(EMUL8_WARNINGS_AS_ERRORS)
        target_compile_options(Emul8 PRIVATE -Werror)
    endif()
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(Emul8 PRIVATE -Wno-unused-function)
endif()

if(EMUL8_BUILD_TESTS)
    add_subdirectory(Tests)
endif()
