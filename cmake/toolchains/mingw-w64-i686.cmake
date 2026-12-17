# SPDX-License-Identifier: GPL-3.0-or-later
# Cross-compile for Windows x86 (32-bit, the original-C game build) with mingw-w64 (posix threads variant), static SDL3, from Linux:
#   cmake -S . -B build/win64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64-i686.cmake
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR i686)
set(RAGE_MINGW_TRIPLE i686-w64-mingw32)
set(CMAKE_C_COMPILER ${RAGE_MINGW_TRIPLE}-gcc-posix)
set(CMAKE_CXX_COMPILER ${RAGE_MINGW_TRIPLE}-g++-posix)
set(CMAKE_RC_COMPILER ${RAGE_MINGW_TRIPLE}-windres)
set(CMAKE_FIND_ROOT_PATH /usr/${RAGE_MINGW_TRIPLE})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_C_FLAGS_INIT "-static-libgcc")
set(CMAKE_CXX_FLAGS_INIT "-static-libgcc -static-libstdc++")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static -static-libgcc")
# Console programs (n64lint, tests) run under wine when it is installed.
if(EXISTS /usr/lib/wine/wine64)
    set(CMAKE_CROSSCOMPILING_EMULATOR "${CMAKE_CURRENT_LIST_DIR}/../../tools/win/wine-run.sh")
endif()
