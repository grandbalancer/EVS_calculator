cmake_minimum_required(VERSION 3.16)

project(PodryvnoeDelo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PD_BUILD_TESTS "Build the core unit tests" ON)
option(PD_BUILD_APP "Build the Qt application (needs Qt 5.15)" OFF)

if(MSVC)
    add_compile_options(/W4 /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

if(WIN32)
    # Windows 7 SP1 is the oldest supported system.
    add_compile_definitions(_WIN32_WINNT=0x0601 WINVER=0x0601)
endif()

add_subdirectory(core)

if(PD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/core)
endif()

if(PD_BUILD_APP)
    add_subdirectory(app)
endif()
