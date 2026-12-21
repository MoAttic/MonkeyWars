#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify the debug flavour is isolated to its paired units and never leaks into product code.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd -P)

# 1. Game sources exist (>1000) and never name the debug rig.
count=$(find "$ROOT/code/game" -type f \( -name '*.c' -o -name '*.h' -o -name '*.H' -o -name '*.C' -o -name '*.cpp' -o -name '*.inc' \) | wc -l | tr -d '[:space:]')
[ "$count" -gt 1000 ] || { echo "FAIL: expected >1000 game sources, got $count" >&2; exit 1; }

rig_hits=$(find "$ROOT/code/game" -type f \( -name '*.c' -o -name '*.h' -o -name '*.H' -o -name '*.C' -o -name '*.cpp' -o -name '*.inc' \) -print0 |
    xargs -0 grep -En 'n64c_tas_|n64c_debug_env|n64c_match_log_ammo|RAGE_DEBUG_SWITCHES|N64cDebug' || true)
if [ -n "$rig_hits" ]; then
    printf 'FAIL: game source names the test rig:\n%s\n' "$rig_hits" >&2
    exit 1
fi

# 2. No product source reads a debug switch.
UNITS="code/debug/native_debug_boot code/debug/native_tas code/input/native_input_rig shim/os/os_crash_hang shim/os/os_fault_frame shim/boot/frame_rig shim/boot/replay_boot"

is_allowed_switch_file() {
    rel=$1
    case "$rel" in
        */tests/*|tests/*) return 0 ;;
        */debug_boot.c|*/debug_boot_off.c) return 0 ;;
        code/debug/native_debug_switches.c|code/debug/native_debug_switches.h) return 0 ;;
        shim/boot/trace.c|shim/boot/runon.c) return 0 ;;
    esac
    for u in $UNITS; do
        case "$rel" in
            "$u.c"|"${u}_off.c") return 0 ;;
        esac
    done
    return 1
}

switch_fail=0
tmp_sw=$(mktemp)
trap 'rm -f -- "$tmp_sw"' EXIT
find "$ROOT/shim" "$ROOT/code" -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' \) -print0 |
    xargs -0 grep -El 'N64cDebug[A-Z][A-Za-z0-9_]*|n64c_debug_env' > "$tmp_sw" || true
while IFS= read -r f; do
    [ -n "$f" ] || continue
    rel=${f#"$ROOT/"}
    if ! is_allowed_switch_file "$rel"; then
        printf 'FAIL: product source reads debug switch: %s\n' "$rel" >&2
        switch_fail=1
    fi
done < "$tmp_sw"
[ "$switch_fail" -eq 0 ] || exit 1

# 3. Trace set and replay are gated by RAGE_DECOMP_TRACE / RAGE_DEBUG_SWITCHES in cmake/decomp.cmake.
decomp="$ROOT/cmake/decomp.cmake"
awk '
/if\(RAGE_DECOMP_TRACE AND NOT RAGE_DEBUG_SWITCHES\)/ { saw_guard = 1 }
/target_sources\(\$\{target\} PRIVATE "\$\{decomp_adapter\}\/trace\.c"/ { saw_trace = 1 }
/frame_rig\.c" "[^"]*replay\.c"/ { saw_replay = 1 }
END {
    if (!saw_guard) { print "FAIL: missing RAGE_DECOMP_TRACE guard" > "/dev/stderr"; exit 1 }
    if (!saw_trace) { print "FAIL: missing RAGE_DECOMP_TRACE trace.c gate" > "/dev/stderr"; exit 1 }
    if (!saw_replay) { print "FAIL: missing RAGE_DEBUG_SWITCHES replay.c gate" > "/dev/stderr"; exit 1 }
}' "$decomp"
[ "$(grep -Fc 'replay.c' "$decomp")" -eq 1 ]

# 4. Product files hold no rig code.
for rel in \
    shim/mixer/release_audio_runtime.c shim/mixer/mixer_reverb.c shim/mixer/mixer_reverb.h \
    code/input/native_input.c code/input/native_input_native.c \
    code/assets/ui_archive_host.c; do
    if grep -Eq 'N64cDebugReleaseAudio|TAP_LEAD_MS|dry_capture|mute_output|fopen\(|NativeDebugKeyScript|now_ms\(' "$ROOT/$rel"; then
        echo "FAIL: $rel holds banned rig token" >&2
        exit 1
    fi
done

if grep -Eq 'N64cDebug|n64c_debug_env|fps_trace|menu_script|view_write|TAS_SHOT_WIDTH|unlock\.check' "$ROOT/shim/boot/frame.c"; then
    echo "FAIL: shim/boot/frame.c holds banned rig token" >&2
    exit 1
fi

for name in sys_crash.c; do
    if grep -Eq 'n64c_crash_force|unwind_fault_test|N64cDebug|n64c_debug_env' "$ROOT/code/sys/$name"; then
        echo "FAIL: code/sys/$name holds fault injection or a debug switch" >&2
        exit 1
    fi
done

# 5. Each debug unit has both real and _off stand-in, and CMake references them.
for u in $UNITS; do
    [ -f "$ROOT/$u.c" ] || { echo "FAIL: missing $u.c" >&2; exit 1; }
    [ -f "$ROOT/${u}_off.c" ] || { echo "FAIL: missing ${u}_off.c" >&2; exit 1; }
    case "$u" in
        shim/boot/*) ;;
        *) grep -Fq "${u#*/}" "$ROOT/shim/cmake/n64compat.cmake" || { echo "FAIL: n64compat.cmake missing $u" >&2; exit 1; } ;;
    esac
done
grep -Fq "RAGE_DEBUG_SWITCHES" "$ROOT/shim/cmake/n64compat.cmake"
for name in frame_rig.c frame_rig_off.c replay_boot_off.c debug_boot.c debug_boot_off.c; do
    grep -Fq "$name" "$decomp" || { echo "FAIL: decomp.cmake missing $name" >&2; exit 1; }
done

echo "test_debug_flavour: ok"
