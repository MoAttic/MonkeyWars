# SPDX-License-Identifier: GPL-3.0-or-later
# Pinned ISO C23 MoTech engine core linked by every MonkeyWars subsystem slice.
set(MOTECH_BUILD_PHYSICS ON CACHE BOOL "" FORCE)
set(MOTECH_BUILD_JOLT OFF CACHE BOOL "" FORCE)
set(MOTECH_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MOTECH_GIT_URL "https://github.com/MoAttic/MoTech.git" CACHE STRING "MoTech repository URL")
set(MOTECH_GIT_TAG "ea22da51835450c923fd1f331f565724699dd917" CACHE STRING "Pinned MoTech commit SHA")

# The engine profiler: Debug and RelWithDebInfo builds on 64 bit Linux and Android carry it, every other build holds none
# of it.
# A fuzz build (MOTECH_FUZZ) brings counters of its own and has no profiler.
set(RAGE_PROFILER OFF)
if(NOT MOTECH_FUZZ AND CMAKE_SYSTEM_NAME MATCHES "^(Linux|Android)$" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|aarch64)$"
        AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_BUILD_TYPE MATCHES "^(Debug|RelWithDebInfo)$")
    set(RAGE_PROFILER ON)
endif()
set(MOTECH_PROFILE ${RAGE_PROFILER} CACHE BOOL "" FORCE)
# Function times come from Clang's XRay runtime, which cannot link beside AddressSanitizer: both carry the same
# sanitizer support code. A sanitizer build keeps the zones, memory owners and counters, as does an Android build, whose
# Clang brings no XRay runtime for the phone.
set(RAGE_PROFILER_XRAY OFF)
if(RAGE_PROFILER AND NOT ANDROID AND CMAKE_C_COMPILER_ID STREQUAL "Clang" AND NOT RAGE_SANITIZERS)
    set(RAGE_PROFILER_XRAY ON)
    add_compile_options($<$<COMPILE_LANGUAGE:C>:-fxray-instrument>) # function times of the engine and the game
endif()
set(MOTECH_PROFILER_XRAY ${RAGE_PROFILER_XRAY} CACHE BOOL "" FORCE)

# rage_profiler_attach(<target>): builds the profiler start into a program, with the function names beside it.
function(rage_profiler_attach target)
    target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code/sys/sys_profiler.c")
    target_link_libraries(${target} PRIVATE motech_profiler)
    if(RAGE_PROFILER_XRAY)
        find_program(RAGE_LLVM_XRAY NAMES llvm-xray-23 llvm-xray REQUIRED)
        target_compile_definitions(${target} PRIVATE SYS_PROFILER_MAP="${target}.xraymap")
        add_custom_command(TARGET ${target} POST_BUILD
            COMMAND "${RAGE_LLVM_XRAY}" extract --symbolize "$<TARGET_FILE:${target}>"
                -o "$<TARGET_FILE_DIR:${target}>/${target}.xraymap"
            VERBATIM)
    endif()
endfunction()

# A sanitizer build puts its sanitizers into the engine too, and reports a bad array index instead of trapping.
set(rage_sanitize_flags "")
if(RAGE_SANITIZERS)
    set(rage_sanitize_flags -fsanitize=address,undefined -fno-omit-frame-pointer)
elseif(RAGE_THREAD_SANITIZER)
    set(rage_sanitize_flags -fsanitize=thread -fno-omit-frame-pointer)
endif()
set(MOTECH_SANITIZE_FLAGS "${rage_sanitize_flags}" CACHE STRING "" FORCE)

rage_dep(MoTech "${MOTECH_GIT_URL}" "${MOTECH_GIT_TAG}" GIT_SHALLOW FALSE)
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
FetchContent_MakeAvailable(MoTech)
unset(CMAKE_DISABLE_PRECOMPILE_HEADERS)
# The UDP network plugin is its own project inside the engine source and builds against the engine's motech_net.
add_subdirectory("${motech_SOURCE_DIR}/plugins/netudp" "${CMAKE_BINARY_DIR}/_deps/motech_netudp-build" EXCLUDE_FROM_ALL)
# The achievement service that code/sys/sys_game_entry.c opens. No other unit of the game knows it.
add_subdirectory("${motech_SOURCE_DIR}/plugins/retroachievements"
    "${CMAKE_BINARY_DIR}/_deps/motech_retroachievements-build" EXCLUDE_FROM_ALL)
# The show of the picture (code/sys/sys_video_show.h): the CRT and OLED Care filters, and for SDL_GPU the device that presents.
# The OpenGL ES 3.0 build shows through the OpenGL device of motech_gpu itself.
foreach(filter crt oled_care)
    add_subdirectory("${motech_SOURCE_DIR}/plugins/${filter}" "${CMAKE_BINARY_DIR}/_deps/motech_${filter}-build" EXCLUDE_FROM_ALL)
endforeach()
if(RAGE_GPU STREQUAL "sdl")
    add_subdirectory("${motech_SOURCE_DIR}/plugins/sdl3_gpu" "${CMAKE_BINARY_DIR}/_deps/motech_sdl3_gpu-build" EXCLUDE_FROM_ALL)
endif()
if(RAGE_PROFILER)
    add_subdirectory("${motech_SOURCE_DIR}/plugins/profiler" "${CMAKE_BINARY_DIR}/_deps/motech_profiler-build"
        EXCLUDE_FROM_ALL)
endif()
unset(CMAKE_COMPILE_WARNING_AS_ERROR)
if(BUILD_TESTING)
    motech_enable_guardrails(CONFIG "${PROJECT_SOURCE_DIR}/tools/motech_guard.cfg")
endif()
