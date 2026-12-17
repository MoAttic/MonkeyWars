# SPDX-License-Identifier: GPL-3.0-or-later
# One compiler-cache rule for every preset, toolchain (linux, i686, mingw, NDK) and packaging script: any worktree or
# build path is warm. The launcher is ccache whenever it is installed (RAGE_CCACHE=OFF opts out). Paths stay out of the
# objects with -ffile-prefix-map (__FILE__ and debug info name /src/monkeywars/..., not the worktree), which ccache
# does not hash, so the same commit at a new path hits. The rest of the rule travels in the launcher itself (ccache 4.8+
# takes KEY=VALUE before the compiler). base_dir covers both source and binary paths so generated headers and
# FetchContent sources in a sibling build directory also have relative cache keys.
# Included before project(): the launcher reaches every language and FetchContent dependency, the prefix maps every
# directory (kept out of CMAKE_C_FLAGS, which the original-game unit command lines are derived from).
include_guard(GLOBAL)
set(RAGE_BUILD_ENV sh "${CMAKE_SOURCE_DIR}/tools/build_env.sh")
# RULE_LAUNCH_COMPILE covers normal targets without changing ccache's compiler identity.
set_property(GLOBAL PROPERTY RULE_LAUNCH_COMPILE "sh \"${CMAKE_SOURCE_DIR}/tools/build_env.sh\"")
option(RAGE_CCACHE "Use ccache as the compiler launcher when installed" ON)
if(RAGE_CCACHE AND NOT MSVC)
    find_program(RAGE_CCACHE_PROGRAM ccache)
endif()
if(RAGE_CCACHE_PROGRAM)
    set(rage_cache_base "${CMAKE_SOURCE_DIR}")
    cmake_path(GET rage_cache_base ROOT_PATH rage_cache_root)
    while(NOT rage_cache_base STREQUAL rage_cache_root)
        cmake_path(IS_PREFIX rage_cache_base "${CMAKE_BINARY_DIR}" NORMALIZE rage_contains_binary)
        if(rage_contains_binary)
            break()
        endif()
        cmake_path(GET rage_cache_base PARENT_PATH rage_cache_base)
    endwhile()
    # Do not relativize system include paths when the trees share only the filesystem root or use separate drives.
    if(rage_cache_base STREQUAL rage_cache_root)
        set(rage_cache_base "${CMAKE_SOURCE_DIR}")
    endif()
    set(RAGE_CCACHE_LAUNCHER "${RAGE_CCACHE_PROGRAM}" "base_dir=${rage_cache_base}" "hash_dir=false")
    if(RAGE_CCACHE AND NOT MSVC)
        foreach(lang C CXX)
            if(NOT CMAKE_${lang}_COMPILER_LAUNCHER AND NOT DEFINED ENV{CMAKE_${lang}_COMPILER_LAUNCHER})
                set(CMAKE_${lang}_COMPILER_LAUNCHER "${RAGE_CCACHE_LAUNCHER}" CACHE STRING "${lang} compiler launcher")
            endif()
        endforeach()
        if(NOT RAGE_NO_SDK_AUDIO OR NOT CMAKE_BUILD_TYPE STREQUAL "Release")
            # Source first, build second: a build dir inside the source tree is the more specific map and must win.
            add_compile_options(
                "$<$<COMPILE_LANGUAGE:C,CXX>:-ffile-prefix-map=${CMAKE_SOURCE_DIR}=/src/monkeywars>"
                "$<$<COMPILE_LANGUAGE:C,CXX>:-ffile-prefix-map=${CMAKE_BINARY_DIR}=/build>")
        endif()
    endif()
endif()

# ccache excludes prefix-map options from its key. Isolate release objects
# built under the new maps from entries holding old source or build paths.
macro(rage_release_ccache_namespace)
    if(RAGE_CCACHE_LAUNCHER)
        foreach(lang C CXX)
            set(launcher_var CMAKE_${lang}_COMPILER_LAUNCHER)
            get_property(launcher_help CACHE "${launcher_var}" PROPERTY HELPSTRING)
            if(launcher_help STREQUAL "${lang} compiler launcher"
               AND "${${launcher_var}}" STREQUAL "${RAGE_CCACHE_LAUNCHER}")
                # Shadow the stored launcher for this configure. A tree
                # switched back to seat/parity uses the previous launcher.
                if(RAGE_CCACHE)
                    set(${launcher_var} ${RAGE_CCACHE_LAUNCHER} "namespace=rage-sdk-free-release-paths-v1")
                else()
                    set(${launcher_var} "")
                endif()
            endif()
        endforeach()
        unset(launcher_var)
        unset(launcher_help)
    endif()
endmacro()
