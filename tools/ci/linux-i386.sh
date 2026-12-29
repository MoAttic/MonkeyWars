#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# linux-i386 job (in debian:trixie with the i386 deps): game release build, unit and installer tests, deb and installer with
# SHA256SUMS in $CI_OUT/linux, and the program-tree closure check. RAGE_PACKAGE_VERSION=x.y.z for a tagged build.
# Usage: sh tools/ci/linux-i386.sh [--offline ABSOLUTE_PINNED_DEPENDENCY_SOURCE_DIR BUILD_DIR OUTPUT_DIR]
set -eu
offline_deps=
build_dir=
case "$#:${1:-}" in
    0:) ;;
    4:--offline)
        offline_deps=$2
        build_dir=$3
        CI_OUT=$4
        for directory in "$build_dir" "$CI_OUT"; do
            case "$directory" in
                /*) ;;
                *) echo "offline build and output directories must be absolute" >&2; exit 2 ;;
            esac
        done
        case "$offline_deps" in
            /*) [ -d "$offline_deps" ] || { echo "missing offline dependency source directory: $offline_deps" >&2; exit 2; } ;;
            *) echo "offline dependency source directory must be absolute" >&2; exit 2 ;;
        esac ;;
    *) echo "usage: sh tools/ci/linux-i386.sh [--offline ABSOLUTE_PINNED_DEPENDENCY_SOURCE_DIR BUILD_DIR OUTPUT_DIR]" >&2; exit 2 ;;
esac
. "$(dirname "$0")/common.sh"
b=${build_dir:-$ROOT/build/ci}/game
set --
if [ -n "${RAGE_PACKAGE_VERSION:-}" ]; then
    set -- "-DRAGE_PACKAGE_VERSION=$RAGE_PACKAGE_VERSION"
fi
if [ -n "$offline_deps" ]; then
    set -- "$@" "-DFETCHCONTENT_BASE_DIR=$offline_deps" -DRAGE_DEPS_OFFLINE=ON \
        -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DRAGE_DECOMP_ROM=
fi
cmake --preset linux-i386-release -B "$b" -DRAGE_INSTALL_TEST=ON "$@"
nice cmake --build "$b" --parallel "$JOBS" --target monkeywars
audit_release_link "$b" monkeywars linux
nice cmake --build "$b" --parallel "$JOBS"
audit_release_link "$b" monkeywars_server linux
ctest --test-dir "$b" -L '^(unit|install|audit|slice)$' --no-tests=error --output-on-failure
package_dir="$b/packages"
if [ -n "$offline_deps" ]; then
    package_dir="$CI_OUT/cpack"
    (cd "$b" && cpack -B "$package_dir")
else
    (cd "$b" && cpack)
fi
out=$CI_OUT/linux
mkdir -p "$out"
set -- "$package_dir"/MonkeyWars-*-linux-i386.run
[ "$#" -eq 1 ] && [ -x "$1" ] || { echo "linux-i386: expected exactly one executable installer" >&2; exit 1; }
(cd "$package_dir" && sha256sum --strict -c SHA256SUMS)
rm -f -- "$out"/monkeywars_*_i386.deb "$out"/MonkeyWars-*-linux-i386.run # an earlier run's packages
cp "$package_dir"/monkeywars_*_i386.deb "$1" "$out/"
(cd "$out" && sha256sum monkeywars_*.deb "${1##*/}" > SHA256SUMS && cat SHA256SUMS)
"$b/host-tools/deb_record" . "$out"/monkeywars_*_i386.deb
rm -rf -- "$out/unpacked"
dpkg-deb -x "$out"/monkeywars_*_i386.deb "$out/unpacked"
"$b/host-tools/bundle_check" "$out/unpacked/usr/lib/games/monkeywars" --exe monkeywars
