#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the two DLLs Mesa's Windows lavapipe (vulkan_lvp.dll) imports and the mesa-dist-win archive does not ship:
# zlib1.dll (zlib licence) and libzstd.dll (BSD), with mingw-w64.   tools/win/build-runtime-deps.sh <out-dir>
set -eu
out=$1
work=${RAGE_WIN_WORK:-$HOME/.cache/rage-win-rtdeps}
here=$(cd "$(dirname "$0")/../.." && pwd)
mkdir -p "$work" "$out"
[ -d "$work/zlib" ] || git clone -q --depth 1 -b v1.3.1 https://github.com/madler/zlib.git "$work/zlib"
[ -d "$work/zstd" ] || git clone -q --depth 1 -b v1.5.7 https://github.com/facebook/zstd.git "$work/zstd"
make -C "$work/zlib" -f win32/Makefile.gcc PREFIX=x86_64-w64-mingw32- SHARED_MODE=1 zlib1.dll >/dev/null
cmake -S "$work/zstd/build/cmake" -B "$work/zstd-build" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$here/cmake/toolchains/mingw-w64-x86_64.cmake" \
    -DZSTD_BUILD_PROGRAMS=OFF -DZSTD_BUILD_TESTS=OFF -DZSTD_BUILD_STATIC=OFF -DZSTD_BUILD_SHARED=ON >/dev/null
cmake --build "$work/zstd-build" >/dev/null
cp "$work/zlib/zlib1.dll" "$out/"
# find succeeds without a match, and an earlier run's DLL must not stand in for this one.
rm -f "$out/libzstd.dll"
find "$work/zstd-build" -name 'libzstd*.dll' -exec cp {} "$out/libzstd.dll" ';'
[ -f "$out/libzstd.dll" ] || { echo "build-runtime-deps: the zstd build made no libzstd DLL" >&2; exit 1; }
cp "$work/zlib/LICENSE" "$out/ZLIB-LICENSE.txt"
cp "$work/zstd/LICENSE" "$out/ZSTD-LICENSE.txt"
