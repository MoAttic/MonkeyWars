# SPDX-License-Identifier: GPL-3.0-or-later
# Keeps what a pinned dependency asked the compiler and the system at configure time ("Looking for", "Performing Test"),
# so a fresh build tree does not ask it all again. The answers lie in the shared source folder beside the pinned sources, one file
# per key, and are shared by every worktree of the machine. Each build tree still has its own cache and outputs.
# The key holds everything an answer depends on: CMake, the compilers, their flags, the toolchain file, the installed
# packages, the pin and the options of the dependency. Another value of any of them is another file.
# A machine without a dpkg database cannot name its packages, so it keeps nothing and asks each time.
include_guard(GLOBAL)

# Answers the names of the INTERNAL cache entries, where CMake and its modules store such answers.
function(rage_internal_entries out)
    get_directory_property(names CACHE_VARIABLES)
    set(found "")
    foreach(name IN LISTS names)
        get_property(type CACHE "${name}" PROPERTY TYPE)
        # CMake writes these itself for each tree, and the others hold a path of the tree.
        if(type STREQUAL "INTERNAL"
           AND NOT name MATCHES "^CMAKE_|^FIND_PACKAGE_MESSAGE_DETAILS_|_(SOURCE|BINARY)_DIR$|-ADVANCED$")
            list(APPEND found "${name}")
        endif()
    endforeach()
    set(${out} "${found}" PARENT_SCOPE)
endfunction()

# rage_answers_begin(<name> <file>...): loads the kept answers of a dependency whose options start with <NAME>_. The
# files are those that name its pin and set its options. Call it right before FetchContent_MakeAvailable and
# rage_answers_end right after.
function(rage_answers_begin name)
    set(rage_answers_file "" PARENT_SCOPE)
    # This tree has its answers since an earlier configure.
    if(DEFINED CACHE{RAGE_ANSWERS_${name}})
        return()
    endif()
    set(RAGE_ANSWERS_${name} ON CACHE INTERNAL "${name} was configured in this tree")
    set(packages /var/lib/dpkg/status)
    if(NOT RAGE_SOURCES_DIR OR NOT EXISTS "${packages}")
        return()
    endif()
    file(SHA256 "${packages}" packages_hash)
    # Libraries laid by hand are in no package.
    file(GLOB local_files /usr/local/include/* /usr/local/lib/*.a /usr/local/lib/*.so* /usr/local/lib/pkgconfig/*
        /usr/local/share/pkgconfig/*)
    set(key "${name}\n${packages_hash}\n${local_files}\n")
    foreach(file IN LISTS ARGN CMAKE_CURRENT_FUNCTION_LIST_FILE CMAKE_TOOLCHAIN_FILE)
        if(file)
            file(SHA256 "${file}" hash)
            string(APPEND key "${hash}\n")
        endif()
    endforeach()
    string(TOUPPER "${CMAKE_BUILD_TYPE}" config)
    set(read CMAKE_VERSION CMAKE_BUILD_TYPE CMAKE_SYSTEM_NAME CMAKE_SYSTEM_PROCESSOR CMAKE_SIZEOF_VOID_P CMAKE_SYSROOT
        CMAKE_PREFIX_PATH CMAKE_FIND_ROOT_PATH CMAKE_LIBRARY_ARCHITECTURE CMAKE_POSITION_INDEPENDENT_CODE
        CMAKE_EXE_LINKER_FLAGS CMAKE_EXE_LINKER_FLAGS_${config} CMAKE_SHARED_LINKER_FLAGS CMAKE_REQUIRED_FLAGS
        CMAKE_REQUIRED_DEFINITIONS CMAKE_REQUIRED_INCLUDES CMAKE_REQUIRED_LIBRARIES CMAKE_REQUIRED_LINK_OPTIONS
        CMAKE_TRY_COMPILE_TARGET_TYPE CMAKE_TRY_COMPILE_CONFIGURATION ANDROID_ABI ANDROID_PLATFORM)
    foreach(lang C CXX)
        list(APPEND read CMAKE_${lang}_COMPILER CMAKE_${lang}_COMPILER_ID CMAKE_${lang}_COMPILER_VERSION
            CMAKE_${lang}_COMPILER_TARGET CMAKE_${lang}_FLAGS CMAKE_${lang}_FLAGS_${config} CMAKE_${lang}_STANDARD
            CMAKE_${lang}_EXTENSIONS)
    endforeach()
    string(TOUPPER "${name}" upper)
    string(REGEX REPLACE "[0-9]+$" "" upper "${upper}")
    get_directory_property(entries CACHE_VARIABLES)
    list(FILTER entries INCLUDE REGEX "^${upper}_")
    list(SORT entries)
    foreach(variable IN LISTS read entries)
        string(APPEND key "${variable}=${${variable}}\n")
    endforeach()
    foreach(variable PKG_CONFIG_PATH PKG_CONFIG_LIBDIR PKG_CONFIG_SYSROOT_DIR CPATH C_INCLUDE_PATH LIBRARY_PATH
            CMAKE_PREFIX_PATH)
        string(APPEND key "env ${variable}=$ENV{${variable}}\n")
    endforeach()
    # A key with a path of this tree would be of use to no other tree.
    string(REPLACE "${CMAKE_BINARY_DIR}" "<build>" key "${key}")
    string(REPLACE "${CMAKE_SOURCE_DIR}" "<source>" key "${key}")
    string(SHA256 key "${key}")
    string(TOLOWER "${name}" lower)
    set(kept "${RAGE_SOURCES_DIR}/${lower}-answers-${key}.cmake")
    if(EXISTS "${kept}")
        include("${kept}")
        message(STATUS "${name}: configure answers from ${kept}")
        return()
    endif()
    rage_internal_entries(before)
    set(rage_answers_before "${before}" PARENT_SCOPE)
    set(rage_answers_file "${kept}" PARENT_SCOPE)
endfunction()

# Keeps the answers that came since rage_answers_begin when it found none.
function(rage_answers_end)
    # An offline source folder is given to the build and may be read only.
    if(NOT rage_answers_file OR RAGE_DEPS_OFFLINE)
        return()
    endif()
    rage_internal_entries(names)
    if(rage_answers_before)
        list(REMOVE_ITEM names ${rage_answers_before})
    endif()
    list(SORT names)
    set(content "")
    foreach(name IN LISTS names)
        set(value "$CACHE{${name}}")
        # An answer with a path of this tree is wrong in another tree, which then asks for that one itself.
        string(FIND "${value}" "${CMAKE_BINARY_DIR}" in_build)
        string(FIND "${value}" "${CMAKE_SOURCE_DIR}" in_source)
        if(in_build EQUAL -1 AND in_source EQUAL -1)
            string(APPEND content "if(NOT DEFINED CACHE{${name}})\n"
                "    set(${name} [==[${value}]==] CACHE INTERNAL \"\")\nendif()\n")
        endif()
    endforeach()
    # Written beside the target and renamed: another configure sees no file or a whole one.
    string(RANDOM LENGTH 8 suffix)
    file(WRITE "${rage_answers_file}.${suffix}" "${content}")
    file(RENAME "${rage_answers_file}.${suffix}" "${rage_answers_file}")
    message(STATUS "Kept configure answers in ${rage_answers_file}")
endfunction()
