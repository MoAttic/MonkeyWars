#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# install-smoke job body, as root inside a clean container (debian:trixie or ubuntu:24.04):
# install the i386 GL runtime, install the deb from PACKAGE_DIR, and run tests/install/smoke.sh against the shipped
# game with generated fake dumps (--version, refused ROMs exit 3 and create no assets).
# --extract-only runs those CLI checks on the extracted deb without apt or root.
# Usage: tools/ci/install-smoke.sh [--extract-only] PACKAGE_DIR [WORK_DIR]
set -eu
extract_only=0
if [ "${1:-}" = --extract-only ]; then
    extract_only=1
    shift
fi
pkgs=$(cd "$1" && pwd)
work=${2:-${TMPDIR:-/var/tmp}/install-smoke}
here=$(cd "$(dirname "$0")/../.." && pwd)
if [ -f "$pkgs"/monkeywars_*_amd64.deb ]; then
    deb_arch=amd64
else
    deb_arch=i386
fi
if [ "$extract_only" = 0 ]; then
    if [ "$deb_arch" = i386 ]; then
        dpkg --add-architecture i386
    fi
    apt-get update -qq
    DEBIAN_FRONTEND=noninteractive apt-get install -y -q gcc libc6-dev zlib1g-dev "libc6:$deb_arch" "libopengl0:$deb_arch" "libgl1:$deb_arch" "libegl1:$deb_arch" "libgl1-mesa-dri:$deb_arch"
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
