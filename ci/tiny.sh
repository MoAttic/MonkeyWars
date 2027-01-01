#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Tiny benchmark for 64-bit ARM Linux, which draws on the processor alone. This cross builds it, checks that it is an ARM
# program which needs no graphics driver, starts it under an emulator at both measured sizes and holds its peak memory under
# the 256 MiB of the target. The rate an emulator reaches says nothing about a board.
#
#   sh ci/tiny.sh
#
# Optional environment:
#   RAGE_ARM64_SYSROOT  folder with the unpacked arm64 packages, when the host has none installed
#   QEMU_AARCH64        the emulator (default: qemu-aarch64)
#   JOBS                how many compilers run at once (default: 2)

set -eu
cd "$(dirname -- "$0")/.."
. tools/ci/require-llvm.sh

build=${CI_BUILD_DIR:-build/ci-arm64/tiny}
sysroot=${RAGE_ARM64_SYSROOT:-}
limit=256
cmake --preset linux-arm64-tiny-release -B "$build" "-DRAGE_ARM64_SYSROOT=$sysroot"
cmake --build "$build" --parallel "${JOBS:-2}" --target monkeywars_tiny_bench

program=$build/monkeywars_tiny_bench
readelf -h "$program" | grep -q 'Machine:[[:space:]]*AArch64' || {
    echo "ci/tiny.sh: $program is no ARM program" >&2
    exit 1
}
if readelf -d "$program" | grep -E 'NEEDED.*\[lib(GL|EGL|vulkan|gbm|drm|SDL)' ||
    grep -a -o -m 1 -E 'lib(GLESv2|EGL|GL|vulkan)\.so[.0-9]*' "$program"; then
    echo "ci/tiny.sh: $program needs or can open a graphics driver" >&2
    exit 1
fi

# A few frames reach the peak of the memory, and an emulator takes long for each.
for size in "640 360" "1920 1080"; do
    report=$("${QEMU_AARCH64:-qemu-aarch64}" -L "${sysroot:-/}" "$program" --frames 8 --warm 2 \
        --width "${size% *}" --height "${size#* }")
    printf '%s\n' "$report"
    peak=$(printf '%s\n' "$report" | sed -n 's/.*peak_ram_mib=\([0-9]*\).*/\1/p')
    if [ -z "$peak" ] || [ "$peak" -ge "$limit" ]; then
        echo "ci/tiny.sh: the benchmark holds ${peak:-an unknown number of} MiB, the target has $limit" >&2
        exit 1
    fi
done
echo "Tiny target passed"
