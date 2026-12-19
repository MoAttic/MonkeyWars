# SPDX-License-Identifier: GPL-3.0-or-later
# Linker choice for ELF hosts. RAGE_LINKER names the linker the compiler driver passes as -fuse-ld=NAME (lld, mold,
# gold, bfd). Empty keeps the toolchain default. RAGE_THIN_LTO adds Clang ThinLTO to Release builds and needs lld.
# Neither touches Debug builds, so incremental debug links keep the default linker and no LTO pass.
# Included after project(): the compiler identity is known and the flags reach every target made later.
include_guard(GLOBAL)
set(RAGE_LINKER "" CACHE STRING "Linker the compiler driver uses (-fuse-ld=NAME), empty for the toolchain default")
option(RAGE_THIN_LTO "Build Release with Clang ThinLTO linked by lld" OFF)
if(NOT MSVC AND NOT ANDROID AND NOT RAGE_ANDROID AND NOT WIN32 AND NOT APPLE)
    set(rage_linker "${RAGE_LINKER}")
    if(RAGE_THIN_LTO)
        if(CMAKE_C_COMPILER_ID STREQUAL "Clang" AND CMAKE_BUILD_TYPE STREQUAL "Release")
            if(rage_linker AND NOT rage_linker STREQUAL "lld")
                message(FATAL_ERROR "RAGE_THIN_LTO links with lld but RAGE_LINKER is ${RAGE_LINKER}")
            endif()
            set(rage_linker lld)
            add_compile_options(-flto=thin)
            add_link_options(-flto=thin)
        else()
            message(WARNING "RAGE_THIN_LTO needs the Clang compiler and a Release build: ignored")
        endif()
    endif()
    if(rage_linker)
        foreach(kind EXE SHARED MODULE)
            string(APPEND CMAKE_${kind}_LINKER_FLAGS " -fuse-ld=${rage_linker}")
        endforeach()
    endif()
endif()
