add_executable(Emul8RemoteFixture
    RemoteFixture.cpp
)

target_compile_features(Emul8RemoteFixture PRIVATE cxx_std_20)
target_compile_definitions(Emul8RemoteFixture PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
set_target_properties(Emul8RemoteFixture PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}")

if(MSVC)
    target_compile_options(Emul8RemoteFixture PRIVATE /W4 /permissive- /Zc:__cplusplus)
    if(EMUL8_WARNINGS_AS_ERRORS)
        target_compile_options(Emul8RemoteFixture PRIVATE /WX)
    endif()
else()
    target_compile_options(Emul8RemoteFixture PRIVATE -Wall -Wextra -Wpedantic)
    if(EMUL8_WARNINGS_AS_ERRORS)
        target_compile_options(Emul8RemoteFixture PRIVATE -Werror)
    endif()
endif()

add_executable(Emul8Tests
    TestMain.cpp
    RemoteFixtureProcess.cpp
)

target_link_libraries(Emul8Tests PRIVATE Emul8::Emul8)
target_compile_features(Emul8Tests PRIVATE cxx_std_20)
add_dependencies(Emul8Tests Emul8RemoteFixture)

if(BUILD_SHARED_LIBS)
    add_custom_command(
        TARGET Emul8Tests
        POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Emul8> $<TARGET_FILE_DIR:Emul8Tests>
    )

    if(TARGET unicorn)
        add_custom_command(
            TARGET Emul8Tests
            POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:unicorn> $<TARGET_FILE_DIR:Emul8Tests>
        )
    endif()
endif()

if(MSVC)
    target_compile_options(Emul8Tests PRIVATE /W4 /permissive- /Zc:__cplusplus)
    if(EMUL8_WARNINGS_AS_ERRORS)
        target_compile_options(Emul8Tests PRIVATE /WX)
    endif()
else()
    target_compile_options(Emul8Tests PRIVATE -Wall -Wextra -Wpedantic)
    if(EMUL8_WARNINGS_AS_ERRORS)
        target_compile_options(Emul8Tests PRIVATE -Werror)
    endif()
endif()

add_test(NAME Emul8Tests COMMAND Emul8Tests)
