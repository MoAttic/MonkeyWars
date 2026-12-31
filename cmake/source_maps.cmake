# SPDX-License-Identifier: GPL-3.0-or-later
# One name for the sources in every preset, toolchain (linux, i686, mingw, NDK) and packaging script: /src/monkeywars in
# __FILE__ and debug info. No launcher is chosen here: CMAKE_<LANG>_COMPILER_LAUNCHER is the caller's, and a build
# without one compiles with no cache.
# Included before project(): the prefix maps reach every language, FetchContent dependency and directory (kept out of
# CMAKE_C_FLAGS, which the original-game unit command lines are derived from).
include_guard(GLOBAL)
# A compiler cache with a base_dir names the sources from the build folder, so that form maps to the same place.
cmake_path(RELATIVE_PATH CMAKE_SOURCE_DIR BASE_DIRECTORY "${CMAKE_BINARY_DIR}" OUTPUT_VARIABLE rage_relative_source)
if(NOT CMAKE_BUILD_TYPE STREQUAL "Release" AND NOT MSVC)
    # The last map wins: the relative name, the source, then the build folder, which may lie inside the source tree.
    foreach(map "${rage_relative_source}=/src/monkeywars" "${CMAKE_SOURCE_DIR}=/src/monkeywars"
            "${CMAKE_BINARY_DIR}=/build")
        add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:-ffile-prefix-map=${map}>")
    endforeach()
    # llvm-cov reads only sources that exist, so the counters of a fuzz tree keep the real names. The last map wins.
    if(MOTECH_FUZZ)
        foreach(map "${rage_relative_source}=${CMAKE_SOURCE_DIR}" "${CMAKE_SOURCE_DIR}=${CMAKE_SOURCE_DIR}"
                "${CMAKE_BINARY_DIR}=${CMAKE_BINARY_DIR}")
            add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:-fcoverage-prefix-map=${map}>")
        endforeach()
    endif()
endif()
