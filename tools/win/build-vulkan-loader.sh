#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds the Khronos Vulkan loader (vulkan-1.dll, Apache-2.0) with mingw-w64 for the Windows package/test VM.
# Windows 10 has no Vulkan loader of its own unless a GPU driver installed one.
#   tools/win/build-vulkan-loader.sh <out-dir> [x86_64|i686]
set -eu
out=$1
arch=${2:-x86_64}
case $arch in
    x86_64 | i686) ;;
    *) echo "build-vulkan-loader: arch is x86_64 or i686, not $arch" >&2; exit 2 ;;
esac
tag=v1.4.309
# The tag names the folder, so a new tag never builds the sources an older one cloned.
work=${RAGE_WIN_WORK:-$HOME/.cache/rage-win-vkloader}/$tag
mkdir -p "$work" "$out"
[ -d "$work/headers" ] || git clone -q --depth 1 -b "$tag" https://github.com/KhronosGroup/Vulkan-Headers.git "$work/headers"
[ -d "$work/loader" ] || git clone -q --depth 1 -b "$tag" https://github.com/KhronosGroup/Vulkan-Loader.git "$work/loader"
here=$(cd "$(dirname "$0")/../.." && pwd)
# Run every time: a folder left by a failed install is not a finished one.
cmake -S "$work/headers" -B "$work/hb" -G Ninja -DCMAKE_INSTALL_PREFIX="$work/headers-install-$arch" >/dev/null
cmake --install "$work/hb" >/dev/null
cmake -S "$work/loader" -B "$work/build-$arch" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE="$here/cmake/toolchains/mingw-w64-$arch.cmake" \
    -DVULKAN_HEADERS_INSTALL_DIR="$work/headers-install-$arch" -DBUILD_TESTS=OFF -DUSE_GAS=ON \
    -DCMAKE_EXE_LINKER_FLAGS= -DCMAKE_SHARED_LINKER_FLAGS="-static -static-libgcc"
cmake --build "$work/build-$arch"
cp "$work/build-$arch/loader/vulkan-1.dll" "$out/"
cp "$work/loader/LICENSE.txt" "$out/VULKAN-LOADER-LICENSE.txt"
