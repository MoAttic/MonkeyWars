# SPDX-License-Identifier: GPL-3.0-or-later
# Pinned ISO C23 MoTech engine core linked by every MonkeyWars subsystem slice.
set(MOTECH_BUILD_PHYSICS ON CACHE BOOL "" FORCE)
set(MOTECH_BUILD_JOLT OFF CACHE BOOL "" FORCE)
set(MOTECH_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MOTECH_GIT_URL "https://github.com/MoAttic/MoTech.git" CACHE STRING "MoTech repository URL")
set(MOTECH_GIT_TAG "749252e3f1338cef891830a2551c5ece5f557f25" CACHE STRING "Pinned MoTech commit SHA")

# The engine profiler: Debug and RelWithDebInfo builds on 64 bit Linux and Android carry it, every other build holds none
# of it.
# A fuzz build (MOTECH_FUZZ) brings counters of its own and has no profiler.
set(RAGE_PROFILER OFF)
if(NOT MOTECH_FUZZ AND CMAKE_SYSTEM_NAME MATCHES "^(Linux|Android)$" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|aarch64)$"
        AND CMAKE_SIZEOF_VOID_P EQUAL 8 AND CMAKE_BUILD_TYPE MATCHES "^(Debug|RelWithDebInfo)$")
    set(RAGE_PROFILER ON)
endif()
set(MOTECH_PROFILE ${RAGE_PROFILER} CACHE BOOL "" FORCE)

# rage_profiler_time(<library>): times every function of a library of the game as a nested call. The library does not link the
# plugin, since a test of it may stand in for the allocator as the plugin does. A program without the plugin takes the empty
# hooks of the C library.
function(rage_profiler_time library)
    if(RAGE_PROFILER)
        target_compile_options(${library} PRIVATE ${MOTECH_PROFILER_TIMED})
    endif()
endfunction()

# rage_profiler_attach(<target>): builds the profiler start into a program and times the functions of the program itself. On
# Android the switch of the plugin starts a run.
function(rage_profiler_attach target)
    if(NOT ANDROID)
        target_sources(${target} PRIVATE "${PROJECT_SOURCE_DIR}/code/sys/sys_profiler.c")
    endif()
    motech_profiler_time(${target})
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
if(RAGE_LINT_TREE)
    unset(CMAKE_COMPILE_WARNING_AS_ERROR)
    motech_enable_guardrails(CONFIG "${PROJECT_SOURCE_DIR}/tools/motech_guard.cfg")
    return()
endif()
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
# The marks of the GPU passes on the OpenGL ES device. Without the profiler they are empty and need no library.
add_library(rage_gl_passes INTERFACE)
target_include_directories(rage_gl_passes INTERFACE "${motech_SOURCE_DIR}/plugins/profiler/include")
target_link_libraries(rage_gl_passes INTERFACE motech_contracts $<$<BOOL:${RAGE_PROFILER}>:motech_profiler_gl>)
unset(CMAKE_COMPILE_WARNING_AS_ERROR)
if(BUILD_TESTING)
    motech_enable_guardrails(CONFIG "${PROJECT_SOURCE_DIR}/tools/motech_guard.cfg")
endif()
