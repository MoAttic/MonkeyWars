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
    # A CCACHE_BASEDIR from the environment (tools/ci/ci.sh sets the repository root) wins when it holds the source tree.
    if(DEFINED ENV{CCACHE_BASEDIR} AND NOT "$ENV{CCACHE_BASEDIR}" STREQUAL "")
        file(REAL_PATH "$ENV{CCACHE_BASEDIR}" rage_env_cache_base)
        file(REAL_PATH "${CMAKE_SOURCE_DIR}" rage_real_source)
        cmake_path(IS_PREFIX rage_env_cache_base "${rage_real_source}" NORMALIZE rage_env_holds_source)
        if(rage_env_holds_source)
            set(rage_cache_base "${rage_env_cache_base}")
        endif()
    endif()
    # __FILE__ and __DATE__ need not split the cache: the prefix maps below name every path the same in each tree.
    set(rage_cache_sloppiness time_macros file_macro)
    if(DEFINED ENV{CCACHE_SLOPPINESS})
        string(REPLACE "," ";" rage_env_sloppiness "$ENV{CCACHE_SLOPPINESS}")
        list(APPEND rage_cache_sloppiness ${rage_env_sloppiness})
        list(REMOVE_DUPLICATES rage_cache_sloppiness)
    endif()
    list(JOIN rage_cache_sloppiness "," rage_cache_sloppiness)
    # The cache directory stays ccache's own choice: CCACHE_DIR or its configuration, shared by every worktree.
    set(RAGE_CCACHE_LAUNCHER "${RAGE_CCACHE_PROGRAM}" "base_dir=${rage_cache_base}" "hash_dir=false"
        "sloppiness=${rage_cache_sloppiness}")
    if(RAGE_CCACHE AND NOT MSVC)
        foreach(lang C CXX)
            if(NOT CMAKE_${lang}_COMPILER_LAUNCHER AND NOT DEFINED ENV{CMAKE_${lang}_COMPILER_LAUNCHER})
                set(CMAKE_${lang}_COMPILER_LAUNCHER "${RAGE_CCACHE_LAUNCHER}" CACHE STRING "${lang} compiler launcher")
            elseif(CMAKE_${lang}_COMPILER_LAUNCHER)
                # A launcher this file stored in an earlier configure follows the current rule.
                get_property(rage_launcher_help CACHE "CMAKE_${lang}_COMPILER_LAUNCHER" PROPERTY HELPSTRING)
                list(GET CMAKE_${lang}_COMPILER_LAUNCHER 0 rage_launcher_program)
                if(rage_launcher_help STREQUAL "${lang} compiler launcher"
                   AND rage_launcher_program STREQUAL RAGE_CCACHE_PROGRAM)
                    set(CMAKE_${lang}_COMPILER_LAUNCHER "${RAGE_CCACHE_LAUNCHER}" CACHE STRING "${lang} compiler launcher"
                        FORCE)
                endif()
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
