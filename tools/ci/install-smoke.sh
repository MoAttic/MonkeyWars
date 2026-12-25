#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# install-smoke job body, as root inside a clean debian:trixie container:
# install the pinned Clang and the smoke role of tools/ci/requirements.txt, install the deb from PACKAGE_DIR with the
# runtime packages its own Depends names, and run tests/install/smoke.sh against the shipped game with generated fake
# dumps (--version, refused ROMs exit 3 and create no assets).
# --unpack runs those CLI checks on the unpacked deb without apt or root.
# Usage: tools/ci/install-smoke.sh [--unpack] PACKAGE_DIR [WORK_DIR]
set -eu
extract_only=0
if [ "${1:-}" = --unpack ]; then
    extract_only=1
    shift
fi
pkgs=$(cd "$1" && pwd)
work=${2:-${TMPDIR:-/var/tmp}/install-smoke}
here=$(cd "$(dirname "$0")/../.." && pwd)
deb_arch=i386
for deb in "$pkgs"/monkeywars_*_amd64.deb; do
    [ ! -f "$deb" ] || deb_arch=amd64
done
if [ "$extract_only" = 0 ]; then
    if [ "$deb_arch" = i386 ]; then
        dpkg --add-architecture i386
    fi
    sh "$here/tools/ci/install-llvm.sh"
    CC=/usr/lib/llvm-$(sh "$here/tools/ci/requirements.sh" toolchain llvm)/bin/clang
    export CC
    packages=$(sh "$here/tools/ci/requirements.sh" apt smoke)
    # shellcheck disable=SC2086
    DEBIAN_FRONTEND=noninteractive apt-get install -y -q --no-install-recommends $packages
fi
if [ "$extract_only" = 1 ]; then
    set -- "$pkgs"/monkeywars_*_"$deb_arch".deb
    [ "$#" -eq 1 ] && [ -s "$1" ] || { echo "install-smoke: expected exactly one DEB" >&2; exit 1; }
    mkdir -p "$work/deb"
    dpkg-deb -x "$1" "$work/deb"
    deb_exe="$work/deb/usr/lib/games/monkeywars/monkeywars"
else
    DEBIAN_FRONTEND=noninteractive apt-get install -y -q "$pkgs"/monkeywars_*_"$deb_arch".deb
    deb_exe=/usr/games/monkeywars
fi
sh "$here/tests/install/smoke.sh" "$deb_exe" "$work/smoke-deb"
echo "install-smoke: ok"
