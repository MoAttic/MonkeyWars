#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# 1:1 edition gate: configures and builds the RAGE_NATIVE_SETTINGS=OFF release binary and verifies its version output.
# Usage: sh tools/ci/linux-1to1.sh [--offline ABSOLUTE_PINNED_DEPENDENCY_SOURCE_DIR BUILD_DIR]
set -eu
offline_deps=
build_dir=
case "$#:${1:-}" in
    0:) ;;
    3:--offline)
        offline_deps=$2
        build_dir=$3
        case "$build_dir" in
            /*) ;;
            *) echo "offline build directory must be absolute" >&2; exit 2 ;;
        esac
        case "$offline_deps" in
            /*) [ -d "$offline_deps" ] || { echo "missing offline dependency source directory: $offline_deps" >&2; exit 2; } ;;
            *) echo "offline dependency source directory must be absolute" >&2; exit 2 ;;
        esac ;;
    *) echo "usage: sh tools/ci/linux-1to1.sh [--offline ABSOLUTE_PINNED_DEPENDENCY_SOURCE_DIR BUILD_DIR]" >&2; exit 2 ;;
esac
. "$(dirname "$0")/common.sh"
b=${build_dir:-$ROOT/build/ci-1to1}/game
set --
if [ -n "$offline_deps" ]; then
    set -- "$@" "-DRAGE_DEPS_DIR=$offline_deps" -DRAGE_DEPS_OFFLINE=ON \
        -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DRAGE_DECOMP_ROM=
fi
cmake --preset linux-x86_64-release -B "$b" -DRAGE_NATIVE_SETTINGS=OFF -DRAGE_INSTALL_TEST=ON -DRAGE_DEBUG_SWITCHES=OFF "$@"
nice cmake --build "$b" --parallel "$JOBS" --target ragewars
readelf -h "$b/ragewars" | grep -q "Class:[[:space:]]*ELF64" || { echo "linux-1to1: ragewars is not ELF64" >&2; exit 1; }
audit_release_link "$b" ragewars linux
"$b/ragewars" --version
