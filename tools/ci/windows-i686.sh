#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# windows-i686 job (debian:trixie with mingw-w64 + wine): 32-bit i686 cross build of the game and of MonkeyWars Setup
# (Shimmy's installer with the game embedded), PE32 and asInvoker manifest verification, install tests, and hosted
# MonkeyWars-VERSION-windows-x86.exe with SHA256SUMS in $CI_OUT/windows-x86.
set -eu
. "$(dirname "$0")/common.sh"
b=${CI_BUILD_DIR:-$ROOT/build/ci}/win32
# One isolated prefix for all executable tests and the packaged smoke check.
export RAGE_WINEPREFIX="$b/wine"
extra=
[ -z "${RAGE_PACKAGE_VERSION:-}" ] || extra=-DRAGE_PACKAGE_VERSION=$RAGE_PACKAGE_VERSION
offline=
if [ -n "${RAGE_DEPS_DIR:-}" ]; then
    case "${RAGE_DEPS_OFFLINE:-1}" in
        0|OFF|off|false|FALSE) offline="-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR -DRAGE_DEPS_OFFLINE=OFF" ;;
        *) offline="-DRAGE_DEPS_DIR=$RAGE_DEPS_DIR -DRAGE_DEPS_OFFLINE=ON -DFETCHCONTENT_FULLY_DISCONNECTED=ON" ;;
    esac
fi
install_tests=ON
[ "${RAGE_PACKAGE_ONLY:-0}" != 1 ] || install_tests=OFF
# shellcheck disable=SC2086
cmake --preset windows-i686-release -B "$b" -DRAGE_THIN_LTO=ON -DRAGE_REQUIRE_LLD=ON -DBUILD_TESTING="$install_tests" \
    -DRAGE_INSTALL_TEST="$install_tests" $offline $extra
nice cmake --build "$b" --parallel "$JOBS" --target monkeywars MonkeyWarsInstaller
# PE32 (optional header magic 0x10b) for i686, not a PE32+ x86-64 image.
for exe in monkeywars.exe MonkeyWarsInstaller.exe; do
    i686-w64-mingw32-objdump -f "$b/$exe" | grep -q "file format pei-i386"
    i686-w64-mingw32-objdump -p "$b/$exe" | grep -Eq '^Magic[[:space:]].*010b'
done
# Direct3D 12's WARP overflows a thread stack under 1 MiB (cmake/game.cmake).
i686-w64-mingw32-objdump -p "$b/monkeywars.exe" | grep -Eq '^SizeOfStackReserve[[:space:]]+00100000$'
pkg_version=$(cat "$b/package-version.txt")
exe_version=$(printf '%s\n' "$pkg_version" | awk '{ n = split($0, p, /[^0-9]+/); k = 0
    for (i = 1; i <= n; i++) if (p[i] != "") v[++k] = p[i]
    while (k < 4) v[++k] = 0
    print v[1] "." v[2] "." v[3] "." v[4] }')
"$b/host-tools/check_pe_manifest" --expect-level asInvoker --expect-version "$exe_version" "$b/monkeywars.exe"
"$b/host-tools/check_pe_manifest" --expect-level asInvoker --expect-version "$exe_version" --expect-icon "$b/MonkeyWarsInstaller.exe"
audit_release_link "$b" monkeywars.exe windows
"$b/host-tools/release_audit" sdk "$b/MonkeyWarsInstaller.exe" tools/ci/sdk-deny.txt --nm i686-w64-mingw32-nm
if [ "$install_tests" = ON ]; then
    nice cmake --build "$b" --parallel "$JOBS" --target test_install test_game2
    ctest --test-dir "$b" -R '^install_(module|game2)(_clean)?$' --no-tests=error --output-on-failure
fi
out=$CI_OUT/windows-x86
mkdir -p "$out"
version=$(cat "$b/package-version.txt")
[ -n "$version" ] || { echo "windows-i686: no package version in $b/package-version.txt" >&2; exit 1; }
installer=MonkeyWars-$version-windows-x86.exe
cp -- "$b/MonkeyWarsInstaller.exe" "$out/$installer.tmp"
mv -- "$out/$installer.tmp" "$out/$installer"
(cd "$out" && sha256sum "$installer" > SHA256SUMS && sha256sum -c SHA256SUMS && cat SHA256SUMS)
if [ "$install_tests" = ON ]; then
    timeout 90 tools/win/wine-run.sh "$b/monkeywars.exe" --version
    timeout 90 tools/win/wine-run.sh "$out/$installer" --version
fi
