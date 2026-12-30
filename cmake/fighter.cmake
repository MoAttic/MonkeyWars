# SPDX-License-Identifier: GPL-3.0-or-later
# The animation and physics plugins of pack characters, from the MoTech source that cmake/motech.cmake fetched.
# ozz-animation and Jolt Physics are declared here first, with the pins of the plugin files, so that FetchContent in the
# plugins takes the shared or offline source folder of rage_dep.
rage_dep(ozz https://github.com/guillaumeblanc/ozz-animation.git 744eb9d99f606eda849acb0b1204f7a3dc20bca1
    SOURCE_SUBDIR media)
rage_dep(JoltPhysics https://github.com/jrouwe/JoltPhysics.git cf16769bb0ede9c45d57d06068ff0689e9702f5c
    SOURCE_SUBDIR Build EXCLUDE_FROM_ALL SYSTEM)

set(MOTECH_OZZ_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(MOTECH_JOLT_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(CMAKE_COMPILE_WARNING_AS_ERROR OFF)
# Jolt builds its sources through a precompiled header, which ccache cannot cache: every fresh tree recompiled all of
# Jolt. Plain compiles hit the shared ccache across trees.
set(CMAKE_DISABLE_PRECOMPILE_HEADERS ON)
foreach(plugin ozz jolt)
    add_subdirectory("${motech_SOURCE_DIR}/plugins/${plugin}" "${CMAKE_BINARY_DIR}/_deps/motech_${plugin}-build"
        EXCLUDE_FROM_ALL)
endforeach()
unset(CMAKE_DISABLE_PRECOMPILE_HEADERS)
unset(CMAKE_COMPILE_WARNING_AS_ERROR)
# Keep Jolt and ozz out of ThinLTO bitcode so ccache shares them with non-LTO builds and no test binary re-runs ThinLTO
# codegen across them at link time. A Debug tree optimizes them too: nobody steps through them here, and unoptimized they took
# nine tenths of the time of the physics tests.
if(CMAKE_CXX_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
    foreach(rage_fighter_target Jolt motech_jolt motech_ozz_engine motech_ozz)
        target_compile_options(${rage_fighter_target} PRIVATE -fno-lto $<$<CONFIG:Debug>:-O2>)
    endforeach()
endif()
# The intrin.h of mingw includes mm3dnow.h, which Clang keeps only to warn that 3dNow is gone, and the plugin makes every
# warning an error. The guard of that header leaves it out. The plugin uses nothing of it.
if(MINGW)
    target_compile_definitions(motech_jolt PRIVATE _MM3DNOW_H_INCLUDED)
endif()
