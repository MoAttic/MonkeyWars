#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Exercise shim seams and audit configured CI test inventories without compilation.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd -P)

GATE_BUILD_ROOT=""
if [ "$#" -eq 2 ] && [ "$1" = "--gate-build-root" ]; then
    GATE_BUILD_ROOT=$(CDPATH= cd -- "$2" && pwd -P)
elif [ "$#" -ne 0 ]; then
    echo "usage: test_shim_source.sh [--gate-build-root DIR]" >&2
    exit 2
fi

# 1. Verify CTest labels across CMake files and (when given) against configured gate inventories.
sh "$HERE/test_test_labels.sh" >/dev/null

if [ -n "$GATE_BUILD_ROOT" ]; then
    tmp_inv=$(mktemp -d)
    trap 'rm -rf -- "$tmp_inv"' EXIT
    # Parse preset->dir and dir->labels from tools/ci/check.sh.
    awk '
    /cmake --preset [^ ]+ -B "\$b\/[^"\/]+"/ {
        line = $0
        sub(/^.*cmake --preset /, "", line)
        preset = line; sub(/ .*$/, "", preset)
        sub(/^.*-B "\$b\//, "", line)
        dir = line; sub(/".*$/, "", dir)
        dirs[dir] = preset
    }
    /ctest --test-dir "\$b\/[^"\/]+" -L [^ ]+/ {
        line = $0
        sub(/^.*ctest --test-dir "\$b\//, "", line)
        dir = line; sub(/".*$/, "", dir)
        sub(/^.* -L /, "", line)
        lbl = line; sub(/ .*$/, "", lbl)
        if (!(dir in dirs)) {
            printf "FAIL: ctest dir %s has no preset\n", dir > "/dev/stderr"
            exit 1
        }
        gates[dir] = (gates[dir] == "" ? lbl : gates[dir] "," lbl)
    }
    END {
        for (d in dirs) printf "%s\t%s\t%s\n", d, dirs[d], gates[d]
    }' "$ROOT/tools/ci/check.sh" > "$tmp_inv/gates.tsv"

    : > "$tmp_inv/declared"
    : > "$tmp_inv/selected"
    while IFS='	' read -r dir preset labels; do
        [ -n "$dir" ] || continue
        bdir="$GATE_BUILD_ROOT/$dir"
        [ -f "$bdir/CMakeCache.txt" ] || { echo "FAIL: missing $preset: $bdir" >&2; exit 1; }
        ctest --test-dir "$bdir" --show-only=json-v1 > "$tmp_inv/$dir.json"
        jq -r '.tests[].name' "$tmp_inv/$dir.json" >> "$tmp_inv/declared"
        if [ -n "$labels" ]; then
            jq -r --arg lbls "$labels" '
                ($lbls | split(",")) as $pats |
                .tests[] |
                select(
                    ([.properties[]? | select(.name == "LABELS") | .value[]?] | flatten) as $t |
                    any($pats[]; . as $p | any($t[]; test($p)))
                ) | .name
            ' "$tmp_inv/$dir.json" >> "$tmp_inv/selected"
        fi
    done < "$tmp_inv/gates.tsv"

    LC_ALL=C sort -u "$tmp_inv/declared" > "$tmp_inv/decl.s"
    LC_ALL=C sort -u "$tmp_inv/selected" > "$tmp_inv/sel.s"
    [ -s "$tmp_inv/decl.s" ] || { echo "FAIL: CTest inventories contain no tests" >&2; exit 1; }
    uncovered=$(LC_ALL=C comm -23 "$tmp_inv/decl.s" "$tmp_inv/sel.s")
    if [ -n "$uncovered" ]; then
        printf 'FAIL: tests never selected in a declaring CI preset:\n%s\n' "$uncovered" >&2
        exit 1
    fi
    exit 0
fi

# 2. Verify cmake/shim.cmake uses owned source on Linux, Windows, and Android with ZERO Python.
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

for platform in linux windows android; do
    win=FALSE; and=FALSE
    [ "$platform" = windows ] && win=TRUE
    [ "$platform" = android ] && and=TRUE
    cat > "$tmp/probe_$platform.cmake" <<EOF
cmake_minimum_required(VERSION 3.28)
function(rage_dep)
    message(FATAL_ERROR "shim attempted to fetch a dependency")
endfunction()
set(CMAKE_CURRENT_SOURCE_DIR "$ROOT")
set(CMAKE_BINARY_DIR "$tmp")
set(WIN32 $win)
set(ANDROID $and)
set(RAGE_N64COMPAT_M32 ON)
set(RAGE_DECOMP_SRC ON)
set(BUILD_TESTING ON)
include("$ROOT/cmake/shim.cmake")
if(DEFINED RAGE_BOOT_PY OR DEFINED RAGE_DECOMP_PY OR DEFINED Python3_EXECUTABLE)
    message(FATAL_ERROR "shim requested a Python interpreter")
endif()
if(NOT N64C_SHIM_DIR STREQUAL "$ROOT/shim")
    message(FATAL_ERROR "shim must build directly from owned source")
endif()
if(NOT N64C_M32)
    message(FATAL_ERROR "32-bit consumer contract lost")
endif()
if(NOT EXISTS "\${N64C_SHIM_DIR}/cmake/n64compat.cmake")
    message(FATAL_ERROR "owned library is missing")
endif()
EOF
    cmake -P "$tmp/probe_$platform.cmake"
done

# 3. port.json has no remote shim declaration.
if jq -e 'has("shim")' "$ROOT/port.json" >/dev/null; then
    echo "FAIL: port.json declares remote shim" >&2
    exit 1
fi

# 4. shim/tests/*.c define no non-static function already defined by shim/core/pack_cart.c.
extract_defs() {
    awk '
    function emit(line,    s) {
        s = line
        sub(/[[:space:]]*\(.*$/, "", s)
        sub(/^.*[[:space:]\*]/, "", s)
        if (s ~ /^[A-Za-z_][A-Za-z0-9_]*$/) print s
    }
    /^\{/ && prev != "" {
        emit(prev)
        prev = ""
        next
    }
    /^[A-Za-z_][A-Za-z0-9_ \*]*[[:space:]\*][A-Za-z_][A-Za-z0-9_]*[[:space:]]*\([^;{]*\)[[:space:]]*\{/ && !/^static/ {
        emit($0)
        prev = ""
        next
    }
    /^[A-Za-z_][A-Za-z0-9_ \*]*[[:space:]\*][A-Za-z_][A-Za-z0-9_]*[[:space:]]*\([^;{]*\)[[:space:]]*$/ && !/^static/ {
        prev = $0
        next
    }
    { prev = "" }
    ' "$1" | LC_ALL=C sort -u
}

pi_funcs=$(extract_defs "$ROOT/shim/core/pack_cart.c")
printf '%s\n' "$pi_funcs" | grep -qx 'osPiReadIo'

for t in "$ROOT"/shim/tests/*.c; do
    [ -f "$t" ] || continue
    own=$(extract_defs "$t")
    if [ -n "$own" ]; then
        overlap=$(printf '%s\n' "$own" | grep -Fxf - <<EOF || true
$pi_funcs
EOF
)
        if [ -n "$overlap" ]; then
            echo "FAIL: $(basename "$t") redefines pack_cart.c symbol(s): $overlap" >&2
            exit 1
        fi
    fi
done

echo "test_shim_source: ok"
