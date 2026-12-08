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
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gpu"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/spu"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/input"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/mcard"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/audio"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/mdec"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/hud"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/render"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime"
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
    src/runtime/frame_pacer.c
    src/runtime/perf_signpost.c
    src/runtime/bench.c
    src/runtime/interp_identity.c
    src/runtime/tick_ring.c
    src/runtime/interp_state.c
    src/runtime/camera_snap.c
    src/runtime/overlay_mgr.c
    src/runtime/port_settings.c
    src/render/tex_replace.c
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

# All game .c files compile as C for consistent C linkage.
# PsxPtr<T> (variant-b) is deferred; the port currently uses PSX_ADDR macros.
set_source_files_properties(${GAME_ALL_SRC} PROPERTIES LANGUAGE C)

# --- Psy-Q stubs ---
file(GLOB_RECURSE HAL_STUBS_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/stubs/*.cpp")
file(GLOB_RECURSE HAL_STUBS_C_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/stubs/*.c")

# --- HAL implementations ---
file(GLOB HAL_HW_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/hw/*.c")
file(GLOB HAL_CD_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/cd/*.c")
file(GLOB HAL_GTE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gte/*.c")
file(GLOB HAL_GPU_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gpu/*.c")
file(GLOB HAL_SPU_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/spu/*.c")
file(GLOB HAL_INPUT_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/input/*.c")
file(GLOB HAL_MCARD_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/mcard/*.c")
file(GLOB HAL_AUDIO_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/audio/*.c")
file(GLOB HAL_MDEC_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/mdec/*.c")
file(GLOB HAL_HUD_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/hud/*.c")
file(GLOB DEBUG_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/debug/*.c")
file(GLOB PORT_GAME_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.c")

# --- ape_core: the game compiled natively ---
# Generated dispatch table (port/gen/dispatch.py -> build/native/gen/dispatch.cpp)
set(DISPATCH_SRC "${CMAKE_BINARY_DIR}/gen/dispatch.cpp")

add_library(ape_core STATIC ${GAME_ALL_SRC} ${HAL_STUBS_SRC} ${HAL_STUBS_C_SRC} ${HAL_HW_SRC} ${HAL_CD_SRC} ${HAL_GTE_SRC} ${HAL_GPU_SRC} ${HAL_SPU_SRC} ${HAL_INPUT_SRC} ${HAL_MCARD_SRC} ${HAL_AUDIO_SRC} ${HAL_MDEC_SRC} ${HAL_HUD_SRC} ${DEBUG_SRC} ${PORT_GAME_SRC} ${DISPATCH_SRC})
target_link_libraries(ape_core PUBLIC ape_runtime)
if(APPLE)
    target_link_libraries(ape_core PUBLIC "-framework AudioToolbox")
endif()
# Force-include the native prelude (section attrs, stdint).
target_compile_options(ape_core PRIVATE
    -Wno-everything
    -fpermissive
    -ferror-limit=0
    "-include${CMAKE_CURRENT_SOURCE_DIR}/include/native_prelude.h")
# jungle_river.c uses 'this' as a variable name (C keyword in C++).
# It compiles as C (in C_ONLY_FILES) so this is not a problem.

# Overlay files share PS1 load addresses, producing duplicate symbols.
# Compile with -fcommon so tentative data defs merge, and use linker dedup.
set_source_files_properties(${GAME_OVERLAY_SRC} PROPERTIES COMPILE_OPTIONS "-fcommon")

# --- Metal renderer (Apple only, not in headless) ---
if(APPLE)
    file(GLOB METAL_RENDER_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/render/metal/*.m")
    add_library(ape_metal STATIC ${METAL_RENDER_SRC})
    target_link_libraries(ape_metal PUBLIC ape_flags)
    target_include_directories(ape_metal PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/render/metal"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gpu")
    target_link_libraries(ape_metal PUBLIC "-framework Metal" "-framework Foundation")
    set_source_files_properties(${METAL_RENDER_SRC} PROPERTIES COMPILE_FLAGS "-fobjc-arc")

    # Compile .metal shaders into a metallib.
    set(METAL_PSX_SHADER "${CMAKE_CURRENT_SOURCE_DIR}/src/render/metal/psx_shaders.metal")
    set(METAL_POST_SHADER "${CMAKE_CURRENT_SOURCE_DIR}/src/render/metal/post_process.metal")
    set(METAL_PSX_AIR "${CMAKE_BINARY_DIR}/psx_shaders.air")
    set(METAL_POST_AIR "${CMAKE_BINARY_DIR}/post_process.air")
    set(METAL_LIB "${CMAKE_BINARY_DIR}/psx_shaders.metallib")
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        set(METAL_SDK "iphonesimulator")
        set(METAL_EXTRA_FLAGS "-DPSX_NO_FB_FETCH=1")
    else()
        set(METAL_SDK "macosx")
        set(METAL_EXTRA_FLAGS "")
    endif()
    add_custom_command(
        OUTPUT ${METAL_PSX_AIR}
        COMMAND xcrun -sdk ${METAL_SDK} metal ${METAL_EXTRA_FLAGS} -c ${METAL_PSX_SHADER} -o ${METAL_PSX_AIR}
        DEPENDS ${METAL_PSX_SHADER}
        COMMENT "Compiling PSX Metal shaders")
    add_custom_command(
        OUTPUT ${METAL_POST_AIR}
        COMMAND xcrun -sdk ${METAL_SDK} metal -c ${METAL_POST_SHADER} -o ${METAL_POST_AIR}
        DEPENDS ${METAL_POST_SHADER}
        COMMENT "Compiling post-process Metal shaders")
    add_custom_command(
        OUTPUT ${METAL_LIB}
        COMMAND xcrun -sdk ${METAL_SDK} metallib ${METAL_PSX_AIR} ${METAL_POST_AIR} -o ${METAL_LIB}
        DEPENDS ${METAL_PSX_AIR} ${METAL_POST_AIR}
        COMMENT "Linking Metal shader library")
    add_custom_target(metal_shaders DEPENDS ${METAL_LIB})
    add_dependencies(ape_metal metal_shaders)

    # --- macOS app (T22) ---
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
        file(GLOB MACOS_APP_SRC "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple/macOS/*.m")
        file(GLOB APPLE_SHARED_SRC "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple/*.m")
        add_executable(ApeEscape MACOSX_BUNDLE ${MACOS_APP_SRC} ${APPLE_SHARED_SRC})
        target_link_libraries(ApeEscape PRIVATE ape_core ape_metal)
        target_include_directories(ApeEscape PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/debug"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/spu"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/input"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/mcard"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gpu"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/render/metal"
            "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple/macOS"
            "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple")
        target_link_libraries(ApeEscape PRIVATE
            "-framework Cocoa" "-framework Metal" "-framework MetalKit"
            "-framework QuartzCore" "-framework GameController" "-framework CoreHaptics")
        set_source_files_properties(${MACOS_APP_SRC} ${APPLE_SHARED_SRC}
            PROPERTIES COMPILE_FLAGS "-fobjc-arc")
        set_target_properties(ApeEscape PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple/macOS/Info.plist"
            MACOSX_BUNDLE_BUNDLE_NAME "Ape Escape"
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.ape-escape.native")

        # Copy metallib into the app bundle.
        add_custom_command(TARGET ApeEscape POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${METAL_LIB}
                $<TARGET_BUNDLE_DIR:ApeEscape>/Contents/Resources/psx_shaders.metallib)
        add_dependencies(ApeEscape metal_shaders)
    endif()

    # --- iOS app (T50) ---
    if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
        file(GLOB IOS_APP_SRC "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple/iOS/*.m")
        file(GLOB APPLE_SHARED_SRC_IOS "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple/*.m")
        add_executable(ApeEscape-iOS MACOSX_BUNDLE ${IOS_APP_SRC} ${APPLE_SHARED_SRC_IOS})
        target_link_libraries(ApeEscape-iOS PRIVATE ape_core ape_metal)
        target_include_directories(ApeEscape-iOS PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/debug"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/spu"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/input"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/mcard"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gpu"
            "${CMAKE_CURRENT_SOURCE_DIR}/src/render/metal"
            "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple/iOS"
            "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple")
        target_link_libraries(ApeEscape-iOS PRIVATE
            "-framework UIKit" "-framework Metal" "-framework MetalKit"
            "-framework QuartzCore" "-framework GameController" "-framework CoreHaptics"
            "-framework AVFoundation" "-framework UniformTypeIdentifiers"
            "-framework CoreGraphics")
        set_source_files_properties(${IOS_APP_SRC} ${APPLE_SHARED_SRC_IOS}
            PROPERTIES COMPILE_FLAGS "-fobjc-arc")
        set_target_properties(ApeEscape-iOS PROPERTIES
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/platform/apple/iOS/Info.plist"
            MACOSX_BUNDLE_BUNDLE_NAME "Ape Escape"
            MACOSX_BUNDLE_GUI_IDENTIFIER "com.ape-escape.native"
            XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
            XCODE_ATTRIBUTE_IPHONEOS_DEPLOYMENT_TARGET "17.0"
            XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
            XCODE_ATTRIBUTE_DEVELOPMENT_TEAM "327S98B56X"
            XCODE_ATTRIBUTE_CODE_SIGN_IDENTITY "Apple Development")

        # Copy metallib into the iOS app bundle.
        add_custom_command(TARGET ApeEscape-iOS POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                ${METAL_LIB}
                $<TARGET_BUNDLE_DIR:ApeEscape-iOS>/psx_shaders.metallib)
        add_dependencies(ApeEscape-iOS metal_shaders)
    endif()
endif()

# --- Headless runner ---
add_executable(ape_headless src/headless/main.c)
target_link_libraries(ape_headless PRIVATE ape_core)
target_include_directories(ape_headless PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/debug"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/spu"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/input"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/mcard")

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

add_executable(test_gpu tests/test_gpu.c)
target_link_libraries(test_gpu PRIVATE ape_core)
target_include_directories(test_gpu PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gpu")
add_test(NAME gpu COMMAND test_gpu)

add_executable(test_spu tests/test_spu.c)
target_link_libraries(test_spu PRIVATE ape_core)
target_include_directories(test_spu PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/spu")
add_test(NAME spu COMMAND test_spu)

add_executable(test_input tests/test_input.c)
target_link_libraries(test_input PRIVATE ape_core)
target_include_directories(test_input PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/input")
add_test(NAME input_replay COMMAND test_input)

add_executable(test_mcard tests/test_mcard.c)
target_link_libraries(test_mcard PRIVATE ape_core)
target_include_directories(test_mcard PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/mcard")
add_test(NAME mcard COMMAND test_mcard)

add_executable(test_xa_adpcm tests/test_xa_adpcm.c)
target_link_libraries(test_xa_adpcm PRIVATE ape_core)
target_include_directories(test_xa_adpcm PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/audio")
add_test(NAME xa_adpcm COMMAND test_xa_adpcm)

add_executable(test_mdec tests/test_mdec.c)
target_link_libraries(test_mdec PRIVATE ape_core)
target_include_directories(test_mdec PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/mdec")
add_test(NAME mdec COMMAND test_mdec)

add_executable(test_frame_pacer tests/test_frame_pacer.c)
target_link_libraries(test_frame_pacer PRIVATE ape_runtime)
target_include_directories(test_frame_pacer PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime")
add_test(NAME frame_pacer COMMAND test_frame_pacer)

add_executable(test_pgxp tests/test_pgxp.c)
target_link_libraries(test_pgxp PRIVATE ape_core)
target_include_directories(test_pgxp PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gte")
add_test(NAME pgxp COMMAND test_pgxp)

add_executable(test_tex_filter tests/test_tex_filter.c)
target_link_libraries(test_tex_filter PRIVATE ape_runtime)
add_test(NAME tex_filter COMMAND test_tex_filter)

add_executable(test_bench tests/test_bench.c)
target_link_libraries(test_bench PRIVATE ape_runtime)
add_test(NAME bench COMMAND test_bench)

add_executable(test_resolution tests/test_resolution.c)
target_link_libraries(test_resolution PRIVATE ape_runtime)
add_test(NAME resolution COMMAND test_resolution)

add_executable(test_postprocess tests/test_postprocess.c)
target_link_libraries(test_postprocess PRIVATE ape_runtime)
add_test(NAME postprocess COMMAND test_postprocess)

add_executable(test_interp tests/test_interp.c)
target_link_libraries(test_interp PRIVATE ape_runtime)
target_include_directories(test_interp PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/runtime")
add_test(NAME interp COMMAND test_interp)

add_executable(test_widescreen tests/test_widescreen.c
    src/hal/gte/widescreen.c)
target_link_libraries(test_widescreen PRIVATE ape_runtime)
target_include_directories(test_widescreen PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src/hal/gte")
add_test(NAME widescreen COMMAND test_widescreen)
