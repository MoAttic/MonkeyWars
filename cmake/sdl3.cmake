# SPDX-License-Identifier: GPL-3.0-or-later
# Pinned static SDL3, shared by the engine build and the Fast3D renderer.
include("${CMAKE_CURRENT_LIST_DIR}/answers.cmake")
if(ANDROID) # the Java activity loads libSDL3.so
    set(SDL_SHARED ON CACHE BOOL "" FORCE)
    set(SDL_STATIC OFF CACHE BOOL "" FORCE)
else()
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
endif()
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_TESTS OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
# The pin is the commit of tag release-3.2.28. A git checkout has no REVISION.txt, so SDL would run git describe at
# configure time and bake its answer into SDL_revision.h. Through the shared source view git can answer
# HEAD-HASH-NOTFOUND instead of the tag, and two builds of one commit then differ in every section. The revision is
# fixed here from the tag, written as git describe writes it on the tagged commit (SDL-<version>-<tag>).
set(RAGE_SDL3_TAG release-3.2.28)
string(REGEX REPLACE "^release-" "" rage_sdl3_version "${RAGE_SDL3_TAG}")
set(SDL_REVISION "SDL-${rage_sdl3_version}-${RAGE_SDL3_TAG}" CACHE STRING "" FORCE)
rage_dep(SDL3 https://github.com/libsdl-org/SDL.git 7f3ae3d57459e59943a4ecfefc8f6277ec6bf540
    GIT_SHALLOW FALSE)
# SDL3 builds each of its ~275 sources through a precompiled header, which ccache cannot cache: every fresh tree
# recompiled all of SDL (~150 s CPU). Plain compiles hit the shared ccache across trees.
# SDL warns under -Wall: the strict gate (tools/ci/sanitize-gate.sh) turns warnings into errors for this repository's code only.
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
# SDL asks the compiler some 200 questions, most of the time of a fresh configure.
rage_answers_begin(SDL3 "${CMAKE_CURRENT_LIST_FILE}")
set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
FetchContent_MakeAvailable(SDL3)
unset(CMAKE_DISABLE_PRECOMPILE_HEADERS)
rage_answers_end()
unset(CMAKE_COMPILE_WARNING_AS_ERROR)
# Third-party SDL3 has ~275 C units; keep them out of ThinLTO bitcode so ccache shares them with non-LTO builds and
# every unit test binary does not re-run ThinLTO codegen across SDL3 at link time.
if(CMAKE_C_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
    foreach(rage_sdl_target SDL3-static SDL3-shared SDL_uclibc)
        if(TARGET ${rage_sdl_target})
            target_compile_options(${rage_sdl_target} PRIVATE -fno-lto)
        endif()
    endforeach()
endif()
# A new pin needs its tag above: the fixed revision must name the version the sources declare.
file(STRINGS "${sdl3_SOURCE_DIR}/include/SDL3/SDL_version.h" rage_sdl3_parts
    REGEX "^#define SDL_(MAJOR|MINOR|MICRO)_VERSION +[0-9]+$")
string(REGEX REPLACE "[^0-9;]" "" rage_sdl3_parts "${rage_sdl3_parts}")
list(JOIN rage_sdl3_parts "." rage_sdl3_source_version)
if(NOT rage_sdl3_source_version STREQUAL rage_sdl3_version)
    message(FATAL_ERROR "SDL3 sources are ${rage_sdl3_source_version} but RAGE_SDL3_TAG is ${RAGE_SDL3_TAG}")
endif()

# The D3D12 backend writes a draw's descriptor tables past the end of its heap (cmake/sdl3_d3d12.cmake). The desktop
# builds link the static SDL. Android has no D3D12.
if(NOT ANDROID)
    include("${CMAKE_CURRENT_LIST_DIR}/sdl3_d3d12.cmake")
    rage_patch_sdl3_d3d12(TARGET SDL3-static SOURCE_DIR "${sdl3_SOURCE_DIR}" BINARY_DIR "${CMAKE_BINARY_DIR}/rage-sdl3")
endif()

# Shimmy guards SDL's Wayland keyboard enter lookup in the build tree (here when Shimmy is already loaded,
# otherwise in cmake/install.cmake right after Shimmy is fetched).
if(COMMAND shimmy_patch_sdl3_wayland)
    shimmy_patch_sdl3_wayland(TARGET SDL3-static SOURCE_DIR "${sdl3_SOURCE_DIR}")
endif()
