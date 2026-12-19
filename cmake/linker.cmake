# SPDX-License-Identifier: GPL-3.0-or-later
# Linker choice for ELF, mingw and Android hosts. RAGE_LINKER names the linker the compiler driver passes as
# -fuse-ld=NAME (lld, mold, gold, bfd). Empty keeps the toolchain default. RAGE_THIN_LTO adds Clang ThinLTO to Release
# builds and needs lld. Neither touches Debug builds, so incremental debug links keep the default linker and no LTO pass.
# Included after project(): the compiler identity is known and the flags reach every target made later.
# Sets RAGE_LINKER_LLD when the link goes through lld (the game image base flag differs between GNU ld and lld) and
# RAGE_GUEST_TRAP_FLAGS, the compile flags of every unit that runs on a guest thread with FPU traps unmasked.
include_guard(GLOBAL)
set(RAGE_LINKER "" CACHE STRING "Linker the compiler driver uses (-fuse-ld=NAME), empty for the toolchain default")
option(RAGE_THIN_LTO "Build Release with Clang ThinLTO linked by lld" OFF)
set(RAGE_LINKER_LLD FALSE)
set(RAGE_GUEST_TRAP_FLAGS)
# The guest runs with invalid-operation traps on (osSetFpcCsr). Clang vectorizes loops and adjacent scalar ops with
# divides over lanes the scalar code never reaches (0/0 there), which traps. These units keep vectorization off and stay
# out of ThinLTO, whose link time backend would otherwise vectorize them again.
if(CMAKE_C_COMPILER_ID STREQUAL "Clang")
    set(RAGE_GUEST_TRAP_FLAGS -fno-vectorize -fno-slp-vectorize -fno-lto)
endif()
if(NOT MSVC AND NOT APPLE)
    set(rage_linker "${RAGE_LINKER}")
    if(RAGE_THIN_LTO)
        if(CMAKE_C_COMPILER_ID STREQUAL "Clang" AND CMAKE_BUILD_TYPE STREQUAL "Release")
            if(rage_linker AND NOT rage_linker STREQUAL "lld")
                message(FATAL_ERROR "RAGE_THIN_LTO links with lld but RAGE_LINKER is ${RAGE_LINKER}")
            endif()
            set(rage_linker lld)
            add_compile_options(-flto=thin)
            add_link_options(-flto=thin)
            if(NOT ANDROID AND NOT RAGE_ANDROID)
                # Bitcode objects need an archiver that writes their symbol table: the LLVM one beside the compiler.
                get_filename_component(rage_clang_dir "${CMAKE_C_COMPILER}" DIRECTORY)
                find_program(RAGE_LLVM_AR NAMES llvm-ar HINTS "${rage_clang_dir}" REQUIRED)
                find_program(RAGE_LLVM_RANLIB NAMES llvm-ranlib HINTS "${rage_clang_dir}" REQUIRED)
                set(CMAKE_AR "${RAGE_LLVM_AR}")
                set(CMAKE_RANLIB "${RAGE_LLVM_RANLIB}")
            endif()
        else()
            message(WARNING "RAGE_THIN_LTO needs the Clang compiler and a Release build: ignored")
        endif()
    endif()
    if(rage_linker)
        if(rage_linker STREQUAL "lld")
            set(RAGE_LINKER_LLD TRUE)
        endif()
        foreach(kind EXE SHARED MODULE)
            string(APPEND CMAKE_${kind}_LINKER_FLAGS " -fuse-ld=${rage_linker}")
        endforeach()
    endif()
endif()
