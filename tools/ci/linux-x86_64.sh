#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# linux-x86_64 job: 64-bit native game release build, unit and installer tests, the amd64 deb, the hosted Shimmy
# setup MonkeyWars-VERSION-linux-x86_64.run with SHA256SUMS in $CI_OUT/linux-x86_64, ELF64 verification and the deb's
# program-tree closure check.
# Usage: sh tools/ci/linux-x86_64.sh [--offline ABSOLUTE_PINNED_DEPENDENCY_SOURCE_DIR BUILD_DIR OUTPUT_DIR]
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
    *) echo "usage: sh tools/ci/linux-x86_64.sh [--offline ABSOLUTE_PINNED_DEPENDENCY_SOURCE_DIR BUILD_DIR OUTPUT_DIR]" >&2; exit 2 ;;
esac
. "$(dirname "$0")/common.sh"
b=${build_dir:-$ROOT/build/ci-x86_64}/game
set --
if [ -n "${RAGE_PACKAGE_VERSION:-}" ]; then
    set -- "-DRAGE_PACKAGE_VERSION=$RAGE_PACKAGE_VERSION"
fi
if [ -n "$offline_deps" ]; then
    set -- "$@" "-DRAGE_DEPS_DIR=$offline_deps" -DRAGE_DEPS_OFFLINE=ON \
        -DFETCHCONTENT_FULLY_DISCONNECTED=ON -DRAGE_DECOMP_ROM=
fi
cmake --preset linux-x86_64-release -B "$b" -DRAGE_THIN_LTO=ON -DRAGE_REQUIRE_LLD=ON -DRAGE_INSTALL_TEST=ON -DRAGE_DEBUG_SWITCHES=OFF "$@"
nice cmake --build "$b" --parallel "$JOBS" --target monkeywars
readelf -h "$b/monkeywars" | grep -q "Class:[[:space:]]*ELF64" || { echo "linux-x86_64: monkeywars is not ELF64" >&2; exit 1; }
audit_release_link "$b" monkeywars linux
nice cmake --build "$b" --parallel "$JOBS"
ctest --test-dir "$b" -L '^(unit|install|audit|slice)$' --no-tests=error --output-on-failure -j "$JOBS"
package_dir="$b/packages"
if [ -n "$offline_deps" ]; then
    package_dir="$CI_OUT/cpack"
    (cd "$b" && cpack -B "$package_dir")
else
    (cd "$b" && cpack)
fi
out=$CI_OUT/linux-x86_64
mkdir -p "$out"
set -- "$package_dir"/MonkeyWars-*-linux-x86_64.run
[ "$#" -eq 1 ] && [ -x "$1" ] || { echo "linux-x86_64: expected exactly one executable installer" >&2; exit 1; }
readelf -h "$1" | grep -q "Class:[[:space:]]*ELF64" || { echo "linux-x86_64: installer is not ELF64" >&2; exit 1; }
(cd "$package_dir" && sha256sum --strict -c SHA256SUMS)
rm -f -- "$out"/monkeywars_*_amd64.deb "$out"/MonkeyWars-*-linux-x86_64.run # an earlier run's packages
cp "$package_dir"/monkeywars_*_amd64.deb "$1" "$out/"
(cd "$out" && sha256sum monkeywars_*.deb "${1##*/}" > SHA256SUMS && cat SHA256SUMS)
sh packaging/linux/test_deb_record.sh "$b/host-tools/app_record" "$out"/monkeywars_*_amd64.deb
rm -rf -- "$out/unpacked"
dpkg-deb -x "$out"/monkeywars_*_amd64.deb "$out/unpacked"
"$b/host-tools/bundle_check" "$out/unpacked/usr/lib/games/monkeywars" --exe monkeywars
if command -v Xvfb >/dev/null 2>&1; then
    rm -rf -- "$out/x11-dialogs"
    "$b/host-tools/x11_dialog_check" --require-xvfb --work "$out/x11-dialogs" \
        --deb-game "$out/unpacked/usr/lib/games/monkeywars/monkeywars" \
        --setup-installer "$out/${1##*/}"
    rm -rf -- "$out/x11-dialogs"
fi
