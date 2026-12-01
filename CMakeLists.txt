cmake_minimum_required(VERSION 3.20)
project(ray_tracing
    VERSION 1.0.0
    DESCRIPTION "Modular C++20/23 Ray Tracer with Parallel Task Scheduling"
    LANGUAGES CXX
)

# Use C++20 by default for portability across GCC 11.5 (Dijkstra) and Clang 23 (local),
# while allowing -DCMAKE_CXX_STANDARD=23 when desired.
if(NOT DEFINED CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 20)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(RT_ENABLE_NATIVE_OPT "Enable -march=native optimizations in Release builds" ON)
option(RT_BUILD_TESTS "Build correctness and unit tests" ON)

find_package(Threads REQUIRED)

# Header-only core library (keeps hot-path ray tracing fully inlinable)
add_library(rt_core INTERFACE)
target_include_directories(rt_core INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)
target_link_libraries(rt_core INTERFACE Threads::Threads)

target_compile_options(rt_core INTERFACE
    -Wall -Wextra -Wpedantic
    $<$<CONFIG:Release>:-O3>
    $<$<AND:$<CONFIG:Release>,$<BOOL:${RT_ENABLE_NATIVE_OPT}>>:-march=native>
)

# Main executable
add_executable(ray_tracer src/main.cpp)
target_link_libraries(ray_tracer PRIVATE rt_core)

# Put binaries in bin/ inside build dir or as configured
set_target_properties(ray_tracer PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

if(RT_BUILD_TESTS)
    enable_testing()
    add_executable(rt_tests tests/correctness_test.cpp)
    target_link_libraries(rt_tests PRIVATE rt_core)
    set_target_properties(rt_tests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(NAME correctness_test COMMAND rt_tests)
endif()
