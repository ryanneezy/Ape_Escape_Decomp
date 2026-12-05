# Native port build.
# T05 adds the game-thread prototype, T10 grows this to compile every file under src/,
# T22/T50 generate the Xcode project for the macOS and iOS apps.
cmake_minimum_required(VERSION 3.24)
project(ApeEscapeNative C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

get_filename_component(APE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

# Flags every native target shares (ARCHITECTURE section 5).
add_library(ape_flags INTERFACE)
target_compile_definitions(ape_flags INTERFACE APE_NATIVE=1)
target_compile_options(ape_flags INTERFACE -fwrapv -fno-strict-aliasing -fsigned-char)
target_compile_options(ape_flags INTERFACE -Wno-return-type -Wno-parentheses -Wno-writable-strings
    -Wno-c++11-narrowing -Wno-deprecated-register -Wno-write-strings)
# port/include is the ONLY include path: it contains native overrides for GTE, libc, tag24,
# and symlinks to include/*.h for everything else. This avoids the "same-directory rule"
# where #include "inline_n.h" from include/ctx.h would resolve to include/inline_n.h
# (the PS1 asm version) instead of the native override.
target_include_directories(ape_flags INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/hw"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/cd"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gte"
    "${CMAKE_BINARY_DIR}/gen")
if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    target_compile_options(ape_flags INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(ape_flags INTERFACE -fsanitize=address,undefined)
endif()

# Runtime (arena, game thread, overlay manager; dispatch, save states later).
add_library(ape_runtime STATIC
    src/runtime/arena.c
    src/runtime/exe_loader.c
    src/runtime/gamethread.c
    src/runtime/overlay_mgr.c
    "${CMAKE_BINARY_DIR}/gen/overlay_map.c")
target_link_libraries(ape_runtime PUBLIC ape_flags)

# --- Collect game sources ---
# Main executable code (src/game/)
file(GLOB_RECURSE GAME_MAIN_SRC "${APE_ROOT}/src/game/*.c")
# Overlay code (src/overlays/)
file(GLOB_RECURSE GAME_OVERLAY_SRC "${APE_ROOT}/src/overlays/*.c")
# Minigame code (src/minigames/)
file(GLOB_RECURSE GAME_MINI_SRC "${APE_ROOT}/src/minigames/*.c")

# Exclude handwritten asm files (they're .s, not .c, so GLOB won't pick them up anyway)
# But just to be safe, also exclude any .c files that only wrap asm:
# Files that are pure MIPS asm and cannot compile on ARM at all.
# These will be replaced by HAL implementations or software equivalents.
set(ASM_ONLY_FILES
    "${APE_ROOT}/src/game/unsorted/func_80036B98.c"
    "${APE_ROOT}/src/game/unsorted/func_80046638.c"
    "${APE_ROOT}/src/game/unsorted/func_80095668.c"
    "${APE_ROOT}/src/game/unsorted/func_8009640C.c"
    "${APE_ROOT}/src/game/unsorted/func_800A0BEC.c")
# Minigame Psy-Q reimplementations — replaced by HAL stubs in the native build.
file(GLOB MINI_PSYQ_SRC "${APE_ROOT}/src/minigames/*/psyq/*.c")
# Files that redeclare libc functions with incompatible signatures (PS1 K&R style).
# Files excluded from native build: libc redeclarations, PTOI in static initializers
# (pointers don't fit s32 on 64-bit), etc. Fixed properly in T11.
set(NATIVE_EXCLUDE_FILES
    "${APE_ROOT}/src/minigames/specter_boxing/game/Boxing_LoadFile_801112FC.c"
    "${APE_ROOT}/src/minigames/specter_boxing/game/Boxing_PauseMenu_80115728.c"
    "${APE_ROOT}/src/minigames/specter_boxing/game/Boxing_RunGame_80116FCC.c"
    "${APE_ROOT}/src/minigames/specter_boxing/game/Boxing_ShowBanner_80104A04.c"
    "${APE_ROOT}/src/minigames/specter_boxing/game/Boxing_SmallData.c"
    "${APE_ROOT}/src/minigames/specter_boxing/game/Boxing_TitleMenu_801168C0.c"
    "${APE_ROOT}/src/minigames/specter_boxing/game/Boxing_UpdateBgmFade_80112224.c")
set(GAME_ALL_SRC ${GAME_MAIN_SRC} ${GAME_OVERLAY_SRC} ${GAME_MINI_SRC})
list(REMOVE_ITEM GAME_ALL_SRC ${ASM_ONLY_FILES} ${MINI_PSYQ_SRC} ${NATIVE_EXCLUDE_FILES})

# All game .c files compile as C++ for variant-b PsxPtr<T>.
set_source_files_properties(${GAME_ALL_SRC} PROPERTIES LANGUAGE CXX)

# --- Psy-Q stubs ---
file(GLOB_RECURSE HAL_STUBS_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/stubs/*.cpp")

# --- HAL implementations ---
file(GLOB HAL_HW_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/hw/*.c")
file(GLOB HAL_CD_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/cd/*.c")
file(GLOB HAL_GTE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gte/*.c")

# --- ape_core: the game compiled natively ---
# Generated dispatch table (port/gen/dispatch.py -> build/native/gen/dispatch.cpp)
set(DISPATCH_SRC "${CMAKE_BINARY_DIR}/gen/dispatch.cpp")

add_library(ape_core STATIC ${GAME_ALL_SRC} ${HAL_STUBS_SRC} ${HAL_HW_SRC} ${HAL_CD_SRC} ${HAL_GTE_SRC} ${DISPATCH_SRC})
target_link_libraries(ape_core PUBLIC ape_runtime)
# Force-include the native prelude (section attrs, stdint).
target_compile_options(ape_core PRIVATE
    -Wno-everything
    -fpermissive
    -ferror-limit=0
    "-include${CMAKE_CURRENT_SOURCE_DIR}/include/native_prelude.h")
# jungle_river.c uses 'this' as a variable name (C keyword in C++).
# It compiles as C (in C_ONLY_FILES) so this is not a problem.

# Files with C-isms that don't compile as C++ (void* implicit conversion, anonymous struct
# tag conflicts, 'this' as identifier). These compile as C for now; PsxPtr<T> conversion
# is deferred to T11. All overlays and minigames fall back to C wholesale — they are loaded
# at runtime anyway and rarely share typed pointers with the core.
set(C_ONLY_GAME_FILES
    "${APE_ROOT}/src/game/camera/camera.c"
    "${APE_ROOT}/src/game/collision/collision.c"
    "${APE_ROOT}/src/game/collision/ground.c"
    "${APE_ROOT}/src/game/core/cdload.c"
    "${APE_ROOT}/src/game/core/ingame.c"
    "${APE_ROOT}/src/game/debug/debug_menu.c"
    "${APE_ROOT}/src/game/debug/debug_mon.c"
    "${APE_ROOT}/src/game/effects/effect.c"
    "${APE_ROOT}/src/game/enemies/enemy_shot.c"
    "${APE_ROOT}/src/game/enemies/zako_util.c"
    "${APE_ROOT}/src/game/gadgets/gadget.c"
    "${APE_ROOT}/src/game/gadgets/projectile.c"
    "${APE_ROOT}/src/game/gadgets/slingshot.c"
    "${APE_ROOT}/src/game/graphics/model.c"
    "${APE_ROOT}/src/game/graphics/trail.c"
    "${APE_ROOT}/src/game/items/item.c"
    "${APE_ROOT}/src/game/math/math.c"
    "${APE_ROOT}/src/game/mechanisms/door.c"
    "${APE_ROOT}/src/game/mechanisms/message_obj.c"
    "${APE_ROOT}/src/game/monkeys/monkey.c"
    "${APE_ROOT}/src/game/player/player_shot.c"
    "${APE_ROOT}/src/game/rooms/room_area.c"
    "${APE_ROOT}/src/game/rooms/room_enter.c"
    "${APE_ROOT}/src/game/save/card.c"
    "${APE_ROOT}/src/game/sound/snd.c"
    "${APE_ROOT}/src/game/sound/sound.c"
    "${APE_ROOT}/src/game/ui/message_window.c"
    "${APE_ROOT}/src/game/ui/pause.c"
    "${APE_ROOT}/src/game/ui/text.c")
set_source_files_properties(${C_ONLY_GAME_FILES} PROPERTIES LANGUAGE C)
set_source_files_properties(${GAME_OVERLAY_SRC} PROPERTIES LANGUAGE C)
set_source_files_properties(${GAME_MINI_SRC} PROPERTIES LANGUAGE C)

# --- Tests ---
enable_testing()
add_executable(test_arena tests/test_arena.c)
target_link_libraries(test_arena PRIVATE ape_runtime)
add_test(NAME arena COMMAND test_arena)

add_executable(test_gamethread tests/test_gamethread.c)
target_link_libraries(test_gamethread PRIVATE ape_runtime)
add_test(NAME gamethread COMMAND test_gamethread)

add_executable(test_exe_loader tests/test_exe_loader.c)
target_link_libraries(test_exe_loader PRIVATE ape_runtime)
add_test(NAME exe_loader COMMAND test_exe_loader)

add_executable(test_dispatch tests/test_dispatch.c)
target_link_libraries(test_dispatch PRIVATE ape_flags)
set_target_properties(test_dispatch PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
add_test(NAME dispatch COMMAND test_dispatch WORKING_DIRECTORY "${CMAKE_BINARY_DIR}")

add_executable(test_cd tests/test_cd.c)
target_link_libraries(test_cd PRIVATE ape_core)
add_test(NAME cd_hal COMMAND test_cd)

add_executable(test_timers tests/test_timers.c)
target_include_directories(test_timers PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/hw")
target_link_libraries(test_timers PRIVATE ape_core)
add_test(NAME timers COMMAND test_timers)

add_executable(test_gte tests/test_gte.c)
target_link_libraries(test_gte PRIVATE ape_core)
add_test(NAME gte COMMAND test_gte)
