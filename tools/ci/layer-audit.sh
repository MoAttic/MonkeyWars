#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The test layer audit. Usage:
#   sh tools/ci/layer-audit.sh compiler <build dir> [sanitizers]
#   sh tools/ci/layer-audit.sh mocking <build dir>
# compiler: the tree was configured with Clang (never gcc), and with sanitizers also with RAGE_SANITIZERS and
#   CMAKE_COMPILE_WARNING_AS_ERROR on.
# mocking: the layers of cmake/test_layers.cmake hold (unit, install, slice, audit):
#   1. A test sits in one layer. A fast layer (unit, install) and a slow one (slice, audit) never meet on one test.
#   2. A test of the fast layers never reaches a real ROM (RAGE_DECOMP_ROM, RAGE_INSTALL_ROM_DIR, or RAGE_TEST_ROM in
#      its add_test statement), real hardware (SDL video or audio, Vulkan, sound devices) or the real disk outside the build
#      tree (system and home paths, SDL preference paths) in its test source. It mocks each external seam.
#   3. No test script defaults to gcc: the compiler is Clang.
# A reviewed exception is one line in tools/ci/mock-audit-allow.txt: "rom <test>", "hardware <path>", "disk <path>".
# LAYER_AUDIT_ROOT names another repository root (the self test uses it).
set -eu
[ "$#" -ge 2 ] || { echo "usage: layer-audit.sh compiler|mocking <build dir> [sanitizers]" >&2; exit 2; }
mode=$1
build=$2
case "$#:${3:-}" in
    2:|3:sanitizers) ;;
    *) echo "usage: layer-audit.sh compiler|mocking <build dir> [sanitizers]" >&2; exit 2 ;;
esac
cd "${LAYER_AUDIT_ROOT:-$(dirname "$0")/../..}"
fail=0
bad() { echo "layer-audit: $*" >&2; fail=1; }

case $mode in
compiler)
    cache="$build/CMakeCache.txt"
    [ -f "$cache" ] || { echo "layer-audit: $cache is missing" >&2; exit 1; }
    id=$(find "$build/CMakeFiles" -name CMakeCCompiler.cmake | sed -n 1p)
    [ -n "$id" ] || { echo "layer-audit: no CMakeCCompiler.cmake under $build" >&2; exit 1; }
    grep -Eq 'set\(CMAKE_C_COMPILER_ID "(Apple)?Clang"\)' "$id" || bad "the C compiler of $build is not Clang"
    if [ "${3:-}" = sanitizers ]; then
        grep -Eq '^RAGE_SANITIZERS:[A-Z]*=ON$' "$cache" || bad "RAGE_SANITIZERS is off in $build"
        grep -Eq '^CMAKE_COMPILE_WARNING_AS_ERROR:[A-Z]*=ON$' "$cache" || bad "CMAKE_COMPILE_WARNING_AS_ERROR is off in $build"
    fi ;;
mocking)
    allow=tools/ci/mock-audit-allow.txt
    [ -f "$allow" ] || allow=/dev/null
    work=$(mktemp -d)
    trap 'rm -rf -- "$work"' EXIT
    # The sources come from git: outside a checkout every list is empty and every rule would pass.
    git rev-parse --is-inside-work-tree >/dev/null || { echo "layer-audit: $PWD is not a git checkout" >&2; exit 1; }
    tracked() { git ls-files -z "$@" | tr '\0' '\n'; }
    # One line per test: its name, then its labels.
    ctest --test-dir "$build" -N -V > "$work/listing" || { echo "layer-audit: ctest failed under $build" >&2; exit 1; }
    awk '
        /^Labels: / { sub(/^Labels: /, ""); labels = $0; next }
        /^ *Test +#[0-9]+: / { name = $0; sub(/^ *Test +#[0-9]+: /, "", name); print name " " labels; labels = "" }
    ' "$work/listing" > "$work/tests"
    [ -s "$work/tests" ] || { echo "layer-audit: ctest lists no test under $build" >&2; exit 1; }

    # 1. One layer per test.
    while read -r name labels; do
        fast=0
        slow=0
        case " $labels " in *" unit "*|*" install "*) fast=1 ;; esac
        case " $labels " in *" slice "*|*" audit "*) slow=1 ;; esac
        [ $((fast + slow)) -lt 2 ] || bad "$name is in a fast and a slow layer: $labels"
        if [ $((fast + slow)) -eq 0 ]; then
            case " $labels " in
                *" e2e "*|*" iface "*|*" image "*|*" permutation "*) ;;
                *) bad "$name has no layer (unit, install, slice or audit): $labels" ;;
            esac
        fi
    done < "$work/tests"

    # 2a. The add_test statements that name a ROM belong to a slow layer.
    tracked '*CMakeLists.txt' '*.cmake' > "$work/cmake"
    while IFS= read -r rel; do
        [ -f "$rel" ] || continue
        awk '
            /add_test\(/ { stmt = ""; open = 1 }
            open { stmt = stmt $0 "\n"; if ($0 ~ /\)[[:space:]]*$/) { open = 0
                if (stmt ~ /RAGE_DECOMP_ROM|RAGE_INSTALL_ROM_DIR|RAGE_TEST_ROM/ && match(stmt, /NAME[[:space:]]+[A-Za-z0-9_.+-]+/)) {
                    n = substr(stmt, RSTART, RLENGTH); sub(/NAME[[:space:]]+/, "", n); print n } } }
        ' "./$rel"
    done < "$work/cmake" > "$work/rom.all"
    LC_ALL=C sort -u "$work/rom.all" > "$work/rom"
    while read -r name; do
        row=$(awk -v n="$name" '$1 == n' "$work/tests")
        case " $row " in
            *" unit "*|*" install "*)
                grep -Fqx "rom $name" "$allow" || bad "$name reaches a real ROM and sits in a fast layer ($row): move it to slice in cmake/test_layers.cmake" ;;
        esac
    done < "$work/rom"

    # 2b. Test sources: real hardware and the real disk. Each seam is a fake in a unit test.
    tracked '*.c' '*.h' | grep -E '^(tests/|code/[a-z0-9_]*/tests/)' > "$work/sources" || true
    # Hardware: a video, audio or input subsystem started for real, a window, a GPU instance, a sound or input device node.
    # The events subsystem and /dev/zero and /dev/null are no hardware. Wrapped or faked SDL calls are definitions, not calls.
    hw='SDL_Init(SubSystem)?[[:space:]]*\([^)]*SDL_INIT_(VIDEO|AUDIO|GAMEPAD|JOYSTICK|HAPTIC|SENSOR|CAMERA)|SDL_CreateWindow[[:space:]]*\(|vkCreateInstance[[:space:]]*\(|snd_pcm_open[[:space:]]*\(|"/dev/(dri|snd|input|fb[0-9]|video|tty|hidraw|uinput)'
    # Disk: a call that opens or changes a system or home path, or reads HOME or XDG variables, outside the build tree.
    disk='(fopen|open|opendir|freopen|stat|access|mkdir|unlink|remove|rename)[[:space:]]*\([[:space:]]*"/(etc|home|usr|var|root|opt|mnt|proc|sys)/|getenv[[:space:]]*\("(HOME|XDG_[A-Z_]*)"\)'
    while IFS= read -r f; do
        [ -f "$f" ] || continue
        if grep -Eq "$hw" "./$f"; then
            grep -Fqx "hardware $f" "$allow" || bad "$f touches real hardware: mock the seam, or move its test to slice and list the file in tools/ci/mock-audit-allow.txt"
        fi
        if grep -Eq "$disk" "./$f"; then
            grep -Fqx "disk $f" "$allow" || bad "$f touches the real disk outside the build tree: mock the seam, or list the file in tools/ci/mock-audit-allow.txt"
        fi
    done < "$work/sources"

    # 3. Always Clang: no test script falls back to gcc.
    # This script and its self test spell the pattern out, so they are the one pair left out.
    tracked 'tools/*.sh' 'tests/*.sh' 'cmake/*.sh' |
        grep -v -E '^tools/ci/(layer-audit|test_layer_audit)\.sh$' > "$work/scripts" || true
    while IFS= read -r f; do
        [ -f "$f" ] || continue
        if grep -Eq ':-gcc|CC=gcc|CC="gcc' "./$f"; then bad "$f defaults the compiler to gcc: use clang"; fi
    done < "$work/scripts" ;;
*) echo "layer-audit: unknown mode $mode" >&2; exit 2 ;;
esac
[ "$fail" -eq 0 ] || exit 1
echo "layer-audit: $mode ok"
