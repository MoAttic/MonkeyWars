#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# windows-i686 job (ubuntu with mingw-w64 + wine): i686 cross build of the game (static SDL3), its manifest check, the
# install tests and a wine run of monkeywars.exe --version. Video/audio need a real Windows VM (no Vulkan headless under
# wine), so only the console path runs here. No archive is packed: MonkeyWars Setup is the Windows release.
set -eu
. "$(dirname "$0")/common.sh"
b=${CI_BUILD_DIR:-$ROOT/build/ci}/win32
# One isolated prefix for all executable tests and the packaged smoke check.
export RAGE_WINEPREFIX="$b/wine"
extra=
[ -z "${RAGE_PACKAGE_VERSION:-}" ] || extra=-DRAGE_PACKAGE_VERSION=$RAGE_PACKAGE_VERSION
install_tests=ON
[ "${RAGE_PACKAGE_ONLY:-0}" != 1 ] || install_tests=OFF
cmake --preset windows-i686-release -B "$b" -DRAGE_THIN_LTO=ON -DRAGE_REQUIRE_LLD=ON -DBUILD_TESTING="$install_tests" \
    -DRAGE_INSTALL_TEST="$install_tests" \
    -DRAGE_DEPS_DIR="${RAGE_DEPS_DIR:-}" $extra
nice cmake --build "$b" --parallel "$JOBS" --target monkeywars
"$b/host-tools/check_pe_manifest" --expect-level asInvoker "$b/monkeywars.exe"
audit_release_link "$b" monkeywars.exe windows
if [ "$install_tests" = ON ]; then
    nice cmake --build "$b" --parallel "$JOBS" --target test_install test_game2 test_vfs
    ctest --test-dir "$b" -R '^install_(module|game2|vfs)(_clean)?$' --no-tests=error --output-on-failure
fi
if [ "$install_tests" = ON ]; then
    timeout 90 tools/win/wine-run.sh "$b/monkeywars.exe" --version
fi
