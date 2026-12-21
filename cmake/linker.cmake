# SPDX-License-Identifier: GPL-3.0-or-later
# Linker choice for ELF, mingw and Android hosts. RAGE_LINKER names the linker the compiler driver passes as
# -fuse-ld=NAME (lld, mold, gold, bfd). Empty keeps the toolchain default. RAGE_THIN_LTO adds Clang ThinLTO to Release
# builds and needs lld. On ELF only the shipped programs link through it (rage_release_lto), tests link the native half
# of the fat objects. Neither touches Debug builds, so incremental debug links keep the default linker and no LTO pass.
# A box without ld.lld falls back to the default linker and no LTO. RAGE_REQUIRE_LLD=ON (CI) makes a missing ld.lld an error.
# Included after project(): the compiler identity is known and the flags reach every target made later.
# Sets RAGE_LINKER_LLD when the link goes through lld (the game image base flag differs between GNU ld and lld) and
# RAGE_GUEST_TRAP_FLAGS, the compile flags of every unit that runs on a guest thread with FPU traps unmasked.
include_guard(GLOBAL)
set(RAGE_LINKER "" CACHE STRING "Linker the compiler driver uses (-fuse-ld=NAME), empty for the toolchain default")
option(RAGE_THIN_LTO "Build Release with Clang ThinLTO linked by lld" OFF)
option(RAGE_REQUIRE_LLD "Fail the configure when lld is wanted and ld.lld is missing, instead of using the default linker" OFF)
set(RAGE_THINLTO_CACHE_DIR "${CMAKE_BINARY_DIR}/thinlto-cache" CACHE PATH
    "Directory for lld ThinLTO incremental object cache")
set(RAGE_THINLTO_JOBS "" CACHE STRING "Optional --thinlto-jobs limit passed to ld.lld (empty uses lld default)")
set(RAGE_LINKER_LLD FALSE)
set(RAGE_IMAGE_BASE_LINK_FLAG -Wl,-Ttext-segment=0x08048000) # GNU ld, the default linker
set(RAGE_GUEST_TRAP_FLAGS)
set(RAGE_RELEASE_LTO_LINK_OPTIONS)
# The guest runs with invalid-operation traps on (osSetFpcCsr). Clang vectorizes loops and adjacent scalar ops with
# divides over lanes the scalar code never reaches (0/0 there), which traps. These units keep vectorization off and stay
# out of ThinLTO, whose link time backend would otherwise vectorize them again.
if(CMAKE_C_COMPILER_ID STREQUAL "Clang")
    set(RAGE_GUEST_TRAP_FLAGS -fno-vectorize -fno-slp-vectorize -fno-lto)
endif()
if(NOT MSVC AND NOT APPLE)
    set(rage_linker "${RAGE_LINKER}")
    set(rage_thin_lto "${RAGE_THIN_LTO}")
    if(rage_thin_lto AND rage_linker AND NOT rage_linker STREQUAL "lld")
        message(FATAL_ERROR "RAGE_THIN_LTO links with lld but RAGE_LINKER is ${RAGE_LINKER}")
    endif()
    if(rage_thin_lto OR rage_linker STREQUAL "lld")
        # The NDK always ships lld. Elsewhere the compiler driver finds ld.lld beside itself or on PATH.
        set(rage_have_lld TRUE)
        if(NOT ANDROID AND NOT RAGE_ANDROID)
            get_filename_component(rage_clang_dir "${CMAKE_C_COMPILER}" DIRECTORY)
            find_program(RAGE_LD_LLD NAMES ld.lld HINTS "${rage_clang_dir}")
            if(NOT RAGE_LD_LLD)
                set(rage_have_lld FALSE)
            endif()
        endif()
        if(NOT rage_have_lld)
            if(RAGE_REQUIRE_LLD)
                message(FATAL_ERROR "lld is required (RAGE_REQUIRE_LLD) but ld.lld is not on PATH or beside ${CMAKE_C_COMPILER}")
            endif()
            message(STATUS "ld.lld not found: using the default linker and no ThinLTO")
            set(rage_linker "")
            set(rage_thin_lto OFF)
        endif()
    endif()
    if(rage_thin_lto)
        if(CMAKE_C_COMPILER_ID STREQUAL "Clang" AND CMAKE_BUILD_TYPE STREQUAL "Release")
            set(rage_linker lld)
            if(WIN32 OR MINGW)
                # COFF has no fat LTO objects: every target links through ThinLTO.
                add_compile_options(-flto=thin)
                add_link_options(-flto=thin)
            else()
                # ELF objects carry ThinLTO bitcode and native code (-ffat-lto-objects). Only the shipped programs
                # (rage_release_lto) link the bitcode. Test programs and test game variants link the native code, so
                # each of the hundreds of test links skips the ThinLTO backend.
                add_compile_options(-flto=thin -ffat-lto-objects)
                set(RAGE_RELEASE_LTO_LINK_OPTIONS -flto=thin -ffat-lto-objects)
                if(RAGE_THINLTO_CACHE_DIR)
                    file(MAKE_DIRECTORY "${RAGE_THINLTO_CACHE_DIR}")
                    list(APPEND RAGE_RELEASE_LTO_LINK_OPTIONS
                        "-Wl,--thinlto-cache-dir=${RAGE_THINLTO_CACHE_DIR}"
                        "-Wl,--thinlto-cache-policy=cache_size_bytes=2g")
                endif()
                if(RAGE_THINLTO_JOBS)
                    list(APPEND RAGE_RELEASE_LTO_LINK_OPTIONS "-Wl,--thinlto-jobs=${RAGE_THINLTO_JOBS}")
                endif()
            endif()
            if(NOT ANDROID AND NOT RAGE_ANDROID)
                # Bitcode objects need an archiver that writes their symbol table: the LLVM one beside the compiler.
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
            # lld has no -Ttext-segment. Its --image-base is the same first load address, headers included.
            set(RAGE_IMAGE_BASE_LINK_FLAG -Wl,--image-base=0x08048000)
        endif()
        foreach(kind EXE SHARED MODULE)
            string(APPEND CMAKE_${kind}_LINKER_FLAGS " -fuse-ld=${rage_linker}")
        endforeach()
    endif()
endif()
# The ThinLTO link of a shipped program (the game and the setup program). It adds nothing without RAGE_THIN_LTO, and
# nothing on COFF, where every target already links through ThinLTO.
function(rage_release_lto target)
    if(RAGE_RELEASE_LTO_LINK_OPTIONS)
        target_link_options(${target} PRIVATE ${RAGE_RELEASE_LTO_LINK_OPTIONS})
    endif()
endfunction()
