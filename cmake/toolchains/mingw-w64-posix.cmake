# SPDX-License-Identifier: GPL-3.0-or-later
# Included by the mingw-w64 toolchain files, which set RAGE_MINGW_TRIPLE first: Clang and lld against the posix threads
# variant of the mingw gcc. The mingw gcc packages ship a win32 and a posix variant side by side, and Clang's MinGW
# driver picks the win32 one and ignores --gcc-install-dir. So every path into the posix one is named here: its start
# files (-B), its libraries (-L, searched before the driver's own), its C++ headers (-stdlib++-isystem replaces the
# driver's) and winpthreads (-pthread).
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET ${RAGE_MINGW_TRIPLE})
set(CMAKE_CXX_COMPILER_TARGET ${RAGE_MINGW_TRIPLE})
set(CMAKE_RC_COMPILER ${RAGE_MINGW_TRIPLE}-windres)
file(GLOB rage_mingw_gcc_dirs "/usr/lib/gcc/${RAGE_MINGW_TRIPLE}/*-posix")
if(NOT rage_mingw_gcc_dirs)
    message(FATAL_ERROR "no posix threads ${RAGE_MINGW_TRIPLE} gcc under /usr/lib/gcc: install its g++ posix package")
endif()
list(SORT rage_mingw_gcc_dirs COMPARE NATURAL)
list(GET rage_mingw_gcc_dirs -1 rage_mingw_gcc_dir)
set(rage_mingw_cxx_dir "${rage_mingw_gcc_dir}/include/c++")
if(NOT EXISTS "${rage_mingw_cxx_dir}/${RAGE_MINGW_TRIPLE}/bits/c++config.h")
    message(FATAL_ERROR "${rage_mingw_gcc_dir} has no C++ headers: install the g++ posix package of ${RAGE_MINGW_TRIPLE}")
endif()
set(rage_mingw_flags "-pthread -static-libgcc -B${rage_mingw_gcc_dir} -L${rage_mingw_gcc_dir}")
set(rage_mingw_cxx_flags "-static-libstdc++")
foreach(rage_mingw_include IN ITEMS "" "/${RAGE_MINGW_TRIPLE}" "/backward")
    string(APPEND rage_mingw_cxx_flags " -stdlib++-isystem ${rage_mingw_cxx_dir}${rage_mingw_include}")
endforeach()
set(CMAKE_FIND_ROOT_PATH /usr/${RAGE_MINGW_TRIPLE})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
# -Qunused-arguments: Clang 23 reports the link-only flags here on compile-only commands, and a dependency's -Werror
# would turn that into an error.
set(CMAKE_C_FLAGS_INIT "-Qunused-arguments ${rage_mingw_flags}")
set(CMAKE_CXX_FLAGS_INIT "-Qunused-arguments ${rage_mingw_flags} ${rage_mingw_cxx_flags}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static -static-libgcc")
