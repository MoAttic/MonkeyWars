# SPDX-License-Identifier: GPL-3.0-or-later
# One compiler-cache rule for every preset, toolchain (linux, i686, mingw, NDK) and packaging script: any worktree or
# build path is warm. The launcher is ccache whenever it is installed (RAGE_CCACHE=OFF opts out), and a caller's bare
# "ccache" launcher gets the same settings. ccache does not hash the values of -ffile-prefix-map, but it does hash the
# compile paths. So source paths go through the <build>/.src link and build paths are relative (tools/build_env.c), which
# keeps the worktree name out of the command for ccache and for any other launcher, and base_dir makes the rest relative.
# The maps name both forms /src/monkeywars in __FILE__ and debug info. The settings travel in the launcher itself (ccache 4.8+ takes KEY=VALUE before the
# compiler), above any CCACHE_* variable of the caller.
# Included before project(): the launcher reaches every language and FetchContent dependency, the prefix maps every
# directory (kept out of CMAKE_C_FLAGS, which the original-game unit command lines are derived from).
include_guard(GLOBAL)
# RULE_LAUNCH_COMPILE covers normal targets without changing ccache's compiler identity.
# The launcher is built after project(), by cmake/build_env.cmake.
set(rage_launch_compile "\"${CMAKE_BINARY_DIR}/host-tools/build_env\"")
set(RAGE_SOURCE_VIEW_MAPS)
option(RAGE_CCACHE "Use ccache as the compiler launcher when installed" ON)
if(RAGE_CCACHE AND NOT MSVC)
    find_program(RAGE_CCACHE_PROGRAM ccache)
endif()
if(RAGE_CCACHE AND RAGE_CCACHE_PROGRAM AND NOT MSVC)
    # The base is the nearest directory holding both the source and the build tree.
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
    # __FILE__ and __DATE__ need not split the cache: the prefix maps name every path the same in each tree.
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
    foreach(lang C CXX)
        set(rage_launcher "${CMAKE_${lang}_COMPILER_LAUNCHER}")
        if(NOT rage_launcher)
            set(rage_launcher "$ENV{CMAKE_${lang}_COMPILER_LAUNCHER}")
        endif()
        get_property(rage_launcher_help CACHE "CMAKE_${lang}_COMPILER_LAUNCHER" PROPERTY HELPSTRING)
        cmake_path(GET rage_launcher FILENAME rage_launcher_name)
        # Unset, a bare ccache, or the value an earlier configure stored here. Any other launcher is the caller's.
        if(NOT rage_launcher OR rage_launcher_name STREQUAL "ccache"
           OR rage_launcher_help STREQUAL "${lang} compiler launcher")
            set(CMAKE_${lang}_COMPILER_LAUNCHER "${RAGE_CCACHE_LAUNCHER}" CACHE STRING "${lang} compiler launcher"
                FORCE)
        endif()
    endforeach()
endif()
# The source view serves every launcher, the caller's own too, and a compile with none.
if(CMAKE_HOST_UNIX AND NOT MSVC)
    set(rage_source_view "${CMAKE_BINARY_DIR}/.src")
    file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}")
    file(CREATE_LINK "${CMAKE_SOURCE_DIR}" "${rage_source_view}" SYMBOLIC)
    string(APPEND rage_launch_compile " --source-view \"${CMAKE_SOURCE_DIR}\" \"${CMAKE_BINARY_DIR}\"")
    # A compile in the build folder reads the relative name, any other the absolute one.
    set(RAGE_SOURCE_VIEW_MAPS "-ffile-prefix-map=${rage_source_view}=/src/monkeywars"
        "-ffile-prefix-map=.src=/src/monkeywars")
endif()
# Opting out of a configured tree drops the launcher an earlier configure stored. A caller's launcher stays.
if(NOT RAGE_CCACHE)
    foreach(lang C CXX)
        get_property(rage_launcher_help CACHE "CMAKE_${lang}_COMPILER_LAUNCHER" PROPERTY HELPSTRING)
        if(rage_launcher_help STREQUAL "${lang} compiler launcher"
           AND "$CACHE{CMAKE_${lang}_COMPILER_LAUNCHER}" MATCHES ";base_dir=")
            unset(CMAKE_${lang}_COMPILER_LAUNCHER CACHE)
        endif()
    endforeach()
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

# ccache excludes prefix-map values from its key. Isolate release objects
# built under the current maps from entries holding old source or build paths.
macro(rage_release_ccache_namespace)
    if(RAGE_CCACHE_LAUNCHER)
        foreach(lang C CXX)
            set(launcher_var CMAKE_${lang}_COMPILER_LAUNCHER)
            get_property(launcher_help CACHE "${launcher_var}" PROPERTY HELPSTRING)
            if(launcher_help STREQUAL "${lang} compiler launcher"
               AND "${${launcher_var}}" STREQUAL "${RAGE_CCACHE_LAUNCHER}")
                set(${launcher_var} ${RAGE_CCACHE_LAUNCHER} "namespace=rage-sdk-free-release-paths-v2")
            endif()
        endforeach()
        unset(launcher_var)
        unset(launcher_help)
    endif()
endmacro()
