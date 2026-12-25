cmake_minimum_required(VERSION 3.20...3.30)
project(ecs VERSION 0.1.0 LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(ecs_top_level ON)
else()
    set(ecs_top_level OFF)
endif()

option(ECS_BUILD_TESTS "Build unit tests" ${ecs_top_level})
option(ECS_BUILD_BENCHMARKS "Build benchmarks" ${ecs_top_level})
option(ECS_BUILD_EXAMPLES "Build examples" ${ecs_top_level})
option(ECS_ENABLE_ASAN "Build tests, benchmarks and examples with ASan (+UBSan)" OFF)

add_library(ecs INTERFACE)
add_library(ecs::ecs ALIAS ecs)
target_include_directories(ecs INTERFACE include)
target_compile_features(ecs INTERFACE cxx_std_20)

# warnings and sanitizers for our own executables only
add_library(ecs_dev INTERFACE)
target_link_libraries(ecs_dev INTERFACE ecs::ecs)
if(MSVC)
    target_compile_options(ecs_dev INTERFACE /W4 /permissive-)
    if(ECS_ENABLE_ASAN)
        target_compile_options(ecs_dev INTERFACE /fsanitize=address)
    endif()
else()
    target_compile_options(ecs_dev INTERFACE -Wall -Wextra -Wpedantic)
    if(ECS_ENABLE_ASAN)
        set(ecs_sanitize -fsanitize=address,undefined)
        target_compile_options(ecs_dev INTERFACE
            ${ecs_sanitize} -fno-sanitize-recover=all -fno-omit-frame-pointer)
        target_link_options(ecs_dev INTERFACE ${ecs_sanitize})
    endif()
endif()

include(FetchContent)

if(ECS_BUILD_TESTS)
    FetchContent_Declare(googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.tar.gz)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    add_subdirectory(tests)
endif()

if(ECS_BUILD_BENCHMARKS)
    FetchContent_Declare(benchmark
        URL https://github.com/google/benchmark/archive/refs/tags/v1.10.0.tar.gz)
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(benchmark)

    add_subdirectory(bench)
endif()

if(ECS_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
