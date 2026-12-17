# SPDX-License-Identifier: GPL-3.0-or-later
# Native Linux x86_64 builds of the Fast3D renderer's C++ libraries from the pinned offline sources in N64C_DEPS_DIR.
# All MIT/zlib/BSD-3-Clause licences; recorded in SOURCES.md.
n64c_dep(win_zlib https://github.com/madler/zlib.git v1.3.1
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR fetch-only)
n64c_dep(win_nlohmann_json https://github.com/nlohmann/json.git v3.11.3
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR fetch-only)
n64c_dep(win_tinyxml2 https://github.com/leethomason/tinyxml2.git 11.0.0
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR fetch-only)
n64c_dep(win_spdlog https://github.com/gabime/spdlog.git v1.15.2
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR fetch-only)
n64c_dep(win_libzip https://github.com/nih-at/libzip.git v1.11.3
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(win_zlib win_nlohmann_json win_tinyxml2 win_spdlog)

add_library(nlohmann_json INTERFACE)
add_library(nlohmann_json::nlohmann_json ALIAS nlohmann_json)
target_include_directories(nlohmann_json SYSTEM INTERFACE "${win_nlohmann_json_SOURCE_DIR}/include")

add_library(tinyxml2 STATIC "${win_tinyxml2_SOURCE_DIR}/tinyxml2.cpp")
add_library(tinyxml2::tinyxml2 ALIAS tinyxml2)
target_include_directories(tinyxml2 SYSTEM PUBLIC "${win_tinyxml2_SOURCE_DIR}")

add_library(spdlog INTERFACE)
add_library(spdlog::spdlog ALIAS spdlog)
target_include_directories(spdlog SYSTEM INTERFACE "${win_spdlog_SOURCE_DIR}/include")
target_compile_definitions(spdlog INTERFACE SPDLOG_HEADER_ONLY)

file(GLOB linux64_zlib_sources "${win_zlib_SOURCE_DIR}/*.c")
list(FILTER linux64_zlib_sources EXCLUDE REGEX "/(gzclose|gzlib|gzread|gzwrite)\\.c$")
add_library(rage_win_zlib STATIC ${linux64_zlib_sources}
    "${win_zlib_SOURCE_DIR}/gzclose.c" "${win_zlib_SOURCE_DIR}/gzlib.c" "${win_zlib_SOURCE_DIR}/gzread.c"
    "${win_zlib_SOURCE_DIR}/gzwrite.c")
target_include_directories(rage_win_zlib SYSTEM PUBLIC "${win_zlib_SOURCE_DIR}")
target_compile_definitions(rage_win_zlib PRIVATE Z_HAVE_UNISTD_H=1 _LARGEFILE64_SOURCE=1)
target_compile_options(rage_win_zlib PRIVATE -w)

set(ENABLE_COMMONCRYPTO OFF CACHE BOOL "" FORCE)
set(ENABLE_GNUTLS OFF CACHE BOOL "" FORCE)
set(ENABLE_MBEDTLS OFF CACHE BOOL "" FORCE)
set(ENABLE_OPENSSL OFF CACHE BOOL "" FORCE)
set(ENABLE_WINDOWS_CRYPTO OFF CACHE BOOL "" FORCE)
set(ENABLE_BZIP2 OFF CACHE BOOL "" FORCE)
set(ENABLE_LZMA OFF CACHE BOOL "" FORCE)
set(ENABLE_ZSTD OFF CACHE BOOL "" FORCE)
set(BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(BUILD_REGRESS OFF CACHE BOOL "" FORCE)
set(BUILD_OSSFUZZ OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_DOC OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(LIBZIP_DO_INSTALL OFF CACHE BOOL "" FORCE)
list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/win")
FetchContent_MakeAvailable(win_libzip)
if(NOT TARGET libzip::zip)
    add_library(libzip::zip ALIAS zip)
endif()
