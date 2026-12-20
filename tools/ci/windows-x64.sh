#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# windows-x64 job (ubuntu with mingw-w64 + wine, offline against RAGE_DEPS_DIR): x86_64 cross build of the game and of
# MonkeyWars Setup (Shimmy's installer with the game embedded), the hosted MonkeyWars-VERSION-windows-x86_64.exe and
# SHA256SUMS in $CI_OUT/windows-x64, PE32+ and asInvoker manifest verification, the install tests, the native FPU
# boundary and guest stack word tests, the OpenGL import thunk tests, the check that the game imports no opengl32.dll
# and carries Mesa's software OpenGL, and wine runs of ragewars.exe --version and Setup --version. Each stage's wall
# seconds are printed and appended to $CI_OUT/windows-x64/stage-seconds.txt.
set -eu
. "$(dirname "$0")/common.sh"
stage_log=$CI_OUT/windows-x64/stage-seconds.txt
mkdir -p "$CI_OUT/windows-x64"
: >"$stage_log"
stage_name=
stage_start=0
stage_begin() {
    stage_name=$1
    stage_start=$(date +%s)
}
stage_end() {
    stage_secs=$(($(date +%s) - stage_start))
    echo "stage $stage_name wall_seconds=$stage_secs" | tee -a "$stage_log"
}
stage_begin configure
b=${CI_BUILD_DIR:-$ROOT/build/ci}/win64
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
cmake --preset windows-x86_64-release -B "$b" -DRAGE_THIN_LTO=ON -DRAGE_REQUIRE_LLD=ON -DBUILD_TESTING="$install_tests" \
    -DRAGE_INSTALL_TEST="$install_tests" $offline $extra
stage_end
stage_begin build
nice cmake --build "$b" --parallel "$JOBS" --target ragewars MonkeyWarsInstaller
stage_end
stage_begin verify-pe
# PE32+ (optional header magic 0x20b) for x86-64, not a PE32 i686 image.
for exe in ragewars.exe MonkeyWarsInstaller.exe; do
    x86_64-w64-mingw32-objdump -f "$b/$exe" | grep -q "file format pei-x86-64"
    x86_64-w64-mingw32-objdump -p "$b/$exe" | grep -Eq '^Magic[[:space:]].*020b'
done
# The exe version identity is the first four numbers of the package version (1.0.18 reads 1.0.18.0).
pkg_version=$(cat "$b/package-version.txt")
exe_version=$(printf '%s\n' "$pkg_version" | awk '{ n = split($0, p, /[^0-9]+/); k = 0
    for (i = 1; i <= n; i++) if (p[i] != "") v[++k] = p[i]
    while (k < 4) v[++k] = 0
    print v[1] "." v[2] "." v[3] "." v[4] }')
"$b/host-tools/check_pe_manifest" --expect-level asInvoker --expect-version "$exe_version" "$b/ragewars.exe"
# The game imports no opengl32.dll: SDL loads the system one or, when it cannot run the game, Mesa's from the software
# folder (shim/fast3d/f3d_gl_import.h). A static import would bind GL to System32 before the fallback could choose.
if x86_64-w64-mingw32-objdump -p "$b/ragewars.exe" | grep -qi 'DLL Name: opengl32'; then
    echo "windows-x64: ragewars.exe imports opengl32.dll" >&2
    exit 1
fi
for dll in opengl32.dll libgallium_wgl.dll; do
    x86_64-w64-mingw32-objdump -f "$b/software/$dll" | grep -q "file format pei-x86-64"
done
# Shimmy installs per user and never elevates: Setup runs asInvoker like the game.
"$b/host-tools/check_pe_manifest" --expect-level asInvoker --expect-version "$exe_version" --expect-icon "$b/MonkeyWarsInstaller.exe"
audit_release_link "$b" ragewars.exe windows-x64
"$b/host-tools/release_audit" sdk "$b/MonkeyWarsInstaller.exe" tools/ci/sdk-deny.txt --nm x86_64-w64-mingw32-nm
stage_end
if [ "$install_tests" = ON ]; then
    stage_begin install-tests
    nice cmake --build "$b" --parallel "$JOBS" --target test_install test_game2 test_vfs
    ctest --test-dir "$b" -R '^install_(module|game2|vfs)(_clean)?$' --no-tests=error --output-on-failure
    stage_end
    stage_begin shim-tests
    # The guest FCSR boundary the game crosses at osInitialize, the guest words of guest thread locals, the guest stacks
    # placed around a taken 0x60000000, RDRAM's KSEG0 and KSEG1 windows over the launcher's placeholders, and the OpenGL
    # import thunks with the software OpenGL fallback rules, run under wine (the toolchain's crossing emulator).
    nice cmake --build "$b" --parallel "$JOBS" --target n64c_test_fpu_native n64c_test_fpcr n64c_test_guest_stack_word \
        n64c_test_guest_stack n64c_test_stack_place n64c_test_kseg_win n64c_test_win_space n64c_test_gl_import_win \
        n64c_test_gl_caps n64c_test_mesa_bundle n64c_test_f3d_tracked_gl_state
    ctest --test-dir "$b" \
        -R '^n64c_(fpu_native|fpcr|guest_stack_word|guest_stack|stack_place|kseg_win|win_space|gl_import_win|gl_caps|mesa_bundle|f3d_tracked_gl_state)$' \
        --no-tests=error --output-on-failure
    stage_end
fi
stage_begin package
out=$CI_OUT/windows-x64
# The hosted Setup carries the package version cmake/package_win.cmake wrote.
version=$(cat "$b/package-version.txt")
[ -n "$version" ] || { echo "windows-x64: no package version in $b/package-version.txt" >&2; exit 1; }
installer=MonkeyWars-$version-windows-x86_64.exe
cp -- "$b/MonkeyWarsInstaller.exe" "$out/$installer.tmp"
mv -- "$out/$installer.tmp" "$out/$installer"
(cd "$out" && sha256sum "$installer" > SHA256SUMS && sha256sum -c SHA256SUMS && cat SHA256SUMS)
stage_end
if [ "$install_tests" = ON ]; then
    stage_begin wine-version
    timeout 90 tools/win/wine-run.sh "$b/ragewars.exe" --version
    timeout 90 tools/win/wine-run.sh "$out/$installer" --version
    stage_end
fi
