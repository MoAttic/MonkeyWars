# SPDX-License-Identifier: GPL-3.0-or-later
# Cross-compile for Windows x64 with Clang and lld against the mingw-w64 runtime (posix threads variant), static SDL3,
# from Linux. Clang, lld and llvm-ar come from the LLVM release on PATH (tools/ci/install-llvm.sh):
#   cmake -S . -B build/winx64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/mingw-w64-x86_64.cmake
set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(RAGE_MINGW_TRIPLE x86_64-w64-mingw32)
include("${CMAKE_CURRENT_LIST_DIR}/mingw-w64-posix.cmake")
