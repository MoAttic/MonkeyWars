#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# linux-arm64 job: the Tiny target, a cross build of the game for 64-bit ARM Linux with the OpenGL ES 2.0 device, the check
# that it is an ARM program which needs OpenGL ES and no Vulkan loader, and its start under an emulator.
# Usage: sh tools/ci/linux-arm64.sh. RAGE_ARM64_SYSROOT names a folder with the unpacked arm64 packages, when the host has none.
set -eu
. "$(dirname "$0")/common.sh"
b=$ROOT/build/ci-arm64/game
sysroot=${RAGE_ARM64_SYSROOT:-}
set --
if [ -n "${RAGE_PACKAGE_VERSION:-}" ]; then
    set -- "-DRAGE_PACKAGE_VERSION=$RAGE_PACKAGE_VERSION"
fi
cmake --preset linux-arm64-tiny-release -B "$b" -DRAGE_REQUIRE_LLD=ON "-DRAGE_ARM64_SYSROOT=$sysroot" "$@"
nice cmake --build "$b" --parallel "$JOBS" --target monkeywars
readelf -h "$b/monkeywars" | grep -q "Machine:[[:space:]]*AArch64" || { echo "linux-arm64: monkeywars is no ARM program" >&2; exit 1; }
needed=$(readelf -d "$b/monkeywars" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p')
echo "$needed" | grep -q '^libGLESv2\.so' || { echo "linux-arm64: monkeywars does not link OpenGL ES" >&2; exit 1; }
if echo "$needed" | grep -q '^libvulkan'; then echo "linux-arm64: monkeywars needs a Vulkan loader" >&2; exit 1; fi
audit_release_link "$b" monkeywars linux-arm64
"${QEMU_AARCH64:-qemu-aarch64}" -L "${sysroot:-/}" "$b/monkeywars" --version
mkdir -p "$CI_OUT/linux-arm64"
cp "$b/monkeywars" "$CI_OUT/linux-arm64/"
