# SPDX-License-Identifier: GPL-3.0-or-later
# One source view for every preset, toolchain (linux, i686, mingw, NDK) and packaging script: any worktree or build
# path is warm in a compiler cache. No launcher is chosen here: CMAKE_<LANG>_COMPILER_LAUNCHER is the caller's, and a
# build without one compiles with no cache. Source paths go through the <build>/.src link and build paths are relative
# (tools/build_env.c), which keeps the worktree name out of the command for any launcher. The maps name both forms
# /src/monkeywars in __FILE__ and debug info.
# Included before project(): the prefix maps reach every language, FetchContent dependency and directory (kept out of
# CMAKE_C_FLAGS, which the original-game unit command lines are derived from).
include_guard(GLOBAL)
# RULE_LAUNCH_COMPILE covers normal targets without changing a compiler cache's compiler identity.
# The launcher is built after project(), by cmake/build_env.cmake.
set(rage_launch_compile "\"${CMAKE_BINARY_DIR}/host-tools/build_env\"")
set(RAGE_SOURCE_VIEW_MAPS)
# The source view serves every launcher and a compile with none.
if(CMAKE_HOST_UNIX AND NOT MSVC)
    set(rage_source_view "${CMAKE_BINARY_DIR}/.src")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}")
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}" "${rage_source_view}" SYMBOLIC)
    string(APPEND rage_launch_compile " --source-view \"${CMAKE_SOURCE_DIR}\" \"${CMAKE_BINARY_DIR}\"")
    # A compile in the build folder reads the relative name, any other the absolute one.
    set(RAGE_SOURCE_VIEW_MAPS "-ffile-prefix-map=${rage_source_view}=/src/monkeywars"
        "-ffile-prefix-map=.src=/src/monkeywars")
endif()
if(NOT CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT MSVC)
    # Source first, build second: a build dir inside the source tree is the more specific map and must win.
    foreach(map "-ffile-prefix-map=${CMAKE_SOURCE_DIR}=/src/monkeywars" "-ffile-prefix-map=${CMAKE_BINARY_DIR}=/build"
            ${RAGE_SOURCE_VIEW_MAPS})
        add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:${map}>")
    endforeach()
    # llvm-cov reads only sources that exist, so the counters of a fuzz tree keep the real names. The last map wins.
    if(MOTECH_FUZZ)
        foreach(map "${CMAKE_BINARY_DIR}=${CMAKE_BINARY_DIR}" "${CMAKE_BINARY_DIR}/.src=${CMAKE_SOURCE_DIR}"
                ".src=${CMAKE_SOURCE_DIR}")
            add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:-fcoverage-prefix-map=${map}>")
        endforeach()
    endif()
endif()
