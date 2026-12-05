# Native port build (skeleton shipped with the harness).
# T05 adds the game-thread prototype, T10 grows this to compile every file under src/ into ape_core,
# T22/T50 generate the Xcode project for the macOS and iOS apps.
cmake_minimum_required(VERSION 3.24)
project(ApeEscapeNative C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)          # the decomp uses GNU extensions

get_filename_component(APE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

# Flags every native target shares (ARCHITECTURE section 5).
add_library(ape_flags INTERFACE)
target_compile_definitions(ape_flags INTERFACE APE_NATIVE=1)
target_compile_options(ape_flags INTERFACE -fwrapv -fno-strict-aliasing -fsigned-char -Wall)
target_include_directories(ape_flags INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${APE_ROOT}/include"
    "${CMAKE_BINARY_DIR}/gen")
if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    target_compile_options(ape_flags INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(ape_flags INTERFACE -fsanitize=address,undefined)
endif()

# Runtime (arena, game thread; dispatch, overlays, save states later).
add_library(ape_runtime STATIC
    src/runtime/arena.c
    src/runtime/gamethread.c)
target_link_libraries(ape_runtime PUBLIC ape_flags)

# ape_core (T10): file(GLOB_RECURSE ...) over ${APE_ROOT}/src minus handwritten-asm units, plus src/hal/**.
# ape_headless (T16): CLI front end.

enable_testing()
add_executable(test_arena tests/test_arena.c)
target_link_libraries(test_arena PRIVATE ape_runtime)
add_test(NAME arena COMMAND test_arena)

add_executable(test_gamethread tests/test_gamethread.c)
target_link_libraries(test_gamethread PRIVATE ape_runtime)
add_test(NAME gamethread COMMAND test_gamethread)
