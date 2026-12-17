#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Compile-time _Static_assert verification of all 312 RDRAM headers against recorded 32-bit layouts.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
TABLE="$HERE/rdram_layout_table.json"
COMPILER=""
SOURCE_DIR=""
WORK=""
FLAGS=""

while [ "$#" -gt 0 ]; do
    case "$1" in
        --compiler) COMPILER=$2; shift 2 ;;
        --source-dir) SOURCE_DIR=$2; shift 2 ;;
        --work) WORK=$2; shift 2 ;;
        --table) TABLE=$2; shift 2 ;;
        --flag=*) FLAGS="$FLAGS ${1#--flag=}"; shift ;;
        --flag) FLAGS="$FLAGS $2"; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done
[ -n "$COMPILER" ] && [ -n "$SOURCE_DIR" ] && [ -n "$WORK" ] || {
    echo "usage: test_all_rdram_layouts.sh --compiler CC --source-dir ROOT --work DIR [--flag=...]" >&2
    exit 2
}

mkdir -p "$WORK"
rm -f "$WORK"/layout_*.c "$WORK"/fail_*.log

# Emit one .c file per entry in rdram_layout_table.json using jq + awk.
jq -r '
    to_entries[] |
    "===FILE:\(.key)===\(.value.header)",
    ((.value.prefix + [.value.header]) | unique[] | "#include \"\(.)\""),
    (.value.structs[] |
        .[0] as $s | .[1] as $sz |
        "_Static_assert(sizeof(\($s)) == \($sz), \"sizeof(\($s)) != \($sz)\");",
        (.[2][] | "_Static_assert(__builtin_offsetof(\($s), \(.[0])) == \(.[1]), \"offsetof(\($s), \(.[0])) != \(.[1])\");")
    )
' "$TABLE" | awk -v work="$WORK" '
/^===FILE:/ {
    if (cur != "") close(cur)
    s = substr($0, 9)
    idx = s; sub(/===.*$/, "", idx)
    cur = sprintf("%s/layout_%04d.c", work, idx + 0)
    printf "" > cur
    next
}
{ print >> cur }
END { if (cur != "") close(cur) }
'

jobs="${JOBS:-2}"
find "$WORK" -maxdepth 1 -name 'layout_*.c' | LC_ALL=C sort |
    xargs -P "$jobs" -n 1 sh -c '
        cc=$1; root=$2; flags=$3; src=$4
        # shellcheck disable=SC2086
        if ! "$cc" $flags -fsyntax-only -w \
            -Wno-incompatible-pointer-types -Wno-implicit-function-declaration -Wno-int-conversion \
            -DRAGE_NATIVE_SETTINGS=0 -DNON_MATCHING -DVERSION_US_REV1 -D_LANGUAGE_C -DF3DEX_GBI_2 \
            -include "$root/shim/boot/native.h" \
            -I"$root/shim/boot" -I"$root/code/game/include" -I"$root/shim" -I"$root/code" \
            "$src" 2>"$src.err"; then
            cat "$src.err" >&2
            exit 1
        fi
        rm -f -- "$src.err"
    ' check "$COMPILER" "$SOURCE_DIR" "$FLAGS"

counts=$(jq -r '[length, ([.[].structs | length] | add), ([.[].structs[][2] | length] | add)] | "\(.[0]) headers, \(.[1]) structs, \(.[2]) field offsets"' "$TABLE")
echo "RDRAM layout check passed: $counts verified at compile time."
