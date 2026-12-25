# SPDX-License-Identifier: GPL-3.0-or-later
# Cross-compile for Windows x86 (32-bit, the original-C game build) with Clang and lld against the mingw-w64 runtime
# (posix threads variant), static SDL3, from Linux. Clang, lld and llvm-ar come from the LLVM release on PATH
# (tools/ci/install-llvm.sh):
#   cmake -S . -B build/win32-G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64-i686.cmake
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)
set(RAGE_MINGW_TRIPLE i686-w64-mingw32)
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)
set(CMAKE_C_COMPILER_TARGET ${RAGE_MINGW_TRIPLE})
set(CMAKE_CXX_COMPILER_TARGET ${RAGE_MINGW_TRIPLE})
set(CMAKE_RC_COMPILER ${RAGE_MINGW_TRIPLE}-windres)
# The mingw gcc packages ship a win32 and a posix threads variant side by side. Clang takes the newest directory, the
# win32 one, unless told which gcc installation to use: the game needs the posix runtime (std::thread, winpthreads).
file(GLOB rage_mingw_gcc_dirs "/usr/lib/gcc/${RAGE_MINGW_TRIPLE}/*-posix")
list(SORT rage_mingw_gcc_dirs COMPARE NATURAL)
file(GLOB rage_mingw_win32_dirs "/usr/lib/gcc/${RAGE_MINGW_TRIPLE}/*-win32")
set(rage_mingw_flags)
if(rage_mingw_gcc_dirs)
    list(GET rage_mingw_gcc_dirs -1 rage_mingw_gcc_dir)
    set(rage_mingw_flags "--gcc-install-dir=${rage_mingw_gcc_dir}")
elseif(rage_mingw_win32_dirs)
    message(FATAL_ERROR "only the win32 threads variant of ${RAGE_MINGW_TRIPLE} gcc is installed: install the posix one")
endif()
set(CMAKE_FIND_ROOT_PATH /usr/${RAGE_MINGW_TRIPLE})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
# -Qunused-arguments: Clang 23 reports the link-only flags below on compile-only commands, and a dependency's -Werror
# would turn that into an error.
set(CMAKE_C_FLAGS_INIT "-Qunused-arguments -static-libgcc ${rage_mingw_flags}")
set(CMAKE_CXX_FLAGS_INIT "-Qunused-arguments -static-libgcc -static-libstdc++ ${rage_mingw_flags}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static -static-libgcc")
# Console programs (the tests) run under wine when it is installed.
if(EXISTS /usr/lib/wine/wine64)
    set(CMAKE_CROSSCOMPILING_EMULATOR "${CMAKE_CURRENT_LIST_DIR}/../../tools/win/wine-run.sh")
endif()
