#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# g_weaponActionRecords: every record-start definition must write halfwords,
# never unsigned int, and records 0-5 must read back actions 2, 2, 2, 3, 3, 2.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SOURCE="$ROOT"
WORK=""
CC="${CC:-clang}"

while [ $# -gt 0 ]; do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        --source) SOURCE="$2"; shift 2 ;;
        --compiler) CC="$2"; shift 2 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done
[ -n "$WORK" ] || WORK=$(mktemp -d "${TMPDIR:-/tmp}/weapon-action.XXXXXX")
mkdir -p "$WORK"
GAME="$SOURCE/code/game"

# Extract the 94 record names from splat.yaml (FIRST=0xCF4DC, STRIDE=0x18).
awk '
function hex2dec(h,    i, c, v, n) {
    v = 0; h = tolower(h); n = length(h)
    for (i = 1; i <= n; i++) v = v * 16 + index("0123456789abcdef", substr(h, i, 1)) - 1
    return v
}
/^[ \t]*- \[0x[0-9A-Fa-f]+, data, game_data\/[A-Za-z0-9_]+\]/ {
    hx = $0; sub(/^.*\[0x/, "", hx); sub(/,.*$/, "", hx)
    nm = $0; sub(/^.*game_data\//, "", nm); sub(/\].*$/, "", nm)
    syms[hex2dec(hx)] = nm
}
END {
    first = hex2dec("CF4DC")
    for (k = 0; k < 94; k++) {
        addr = first + 24 * k
        if (!(addr in syms)) { print "missing splat symbol for record " k > "/dev/stderr"; exit 1 }
        print k, syms[addr]
    }
}
' "$GAME/versions/us-rev1/splat.yaml" > "$WORK/names.txt"

# Collect candidate DATA / PLAYER_STATE_NORMAL C files.
find "$GAME/src" -type f -name '*.c' | grep -E '/(DATA|PLAYER_STATE_NORMAL)/' | sort > "$WORK/cfiles.txt"

# Verify every record-start definition exists exactly once and does not start with "unsigned int",
# and emit definitions for records 0..5.
awk -v names_file="$WORK/names.txt" -v defs_out="$WORK/first6.inc" '
BEGIN {
    while ((getline line < names_file) > 0) {
        split(line, p, " ")
        idx[p[2]] = p[1] + 0
        rec_name[p[1] + 0] = p[2]
        want[p[2]] = 1
        found[p[2]] = 0
    }
    close(names_file)
}
FNR == 1 { in_def = 0 }
!in_def && /= \{[ \t]*$/ {
    # Check if any wanted name appears as a word on this line
    for (nm in want) {
        if (index($0, nm) > 0 && $0 ~ ("(^|[^A-Za-z0-9_])" nm "([^A-Za-z0-9_]|$)")) {
            in_def = 1
            cur_nm = nm
            buf = $0
            break
        }
    }
    next
}
in_def {
    buf = buf "\n" $0
    if (/^\};/) {
        found[cur_nm]++
        if (buf ~ /^unsigned int/) {
            print "record " cur_nm " written as unsigned int" > "/dev/stderr"
            exit 1
        }
        def_body[cur_nm] = buf
        in_def = 0
    }
}
END {
    for (k = 0; k < 94; k++) {
        nm = rec_name[k]
        if (found[nm] != 1) {
            print "record " nm ": expected 1 definition, got " found[nm] > "/dev/stderr"
            exit 1
        }
    }
    for (k = 0; k < 6; k++) print def_body[rec_name[k]] > defs_out
    close(defs_out)
}
' $(cat "$WORK/cfiles.txt")

SRC="$WORK/weapon_action_record.c"
{
    printf '#include <stdio.h>\n#include "TYPES.H"\n#include "COMMON/VECTOR4F.H"\n'
    cat "$WORK/first6.inc"
    printf 'int main(void) {\n    if (sizeof(struct WeaponActionRecord) != 0x18) return 1;\n'
    awk '
    BEGIN { exp_a[0]=2; exp_a[1]=2; exp_a[2]=2; exp_a[3]=3; exp_a[4]=3; exp_a[5]=2 }
    $1 < 6 {
        printf "    if (((struct WeaponActionRecord *)&%s)->action != %d) { fprintf(stderr, \"record %d\\n\"); return 1; }\n", $2, exp_a[$1], $1
    }
    ' "$WORK/names.txt"
    printf '    puts("ok");\n    return 0;\n}\n'
} > "$SRC"

EXE="$WORK/weapon_action_record"
"$CC" -m32 -Wall -Werror -I "$GAME/include" "$SRC" -o "$EXE"
out=$("$EXE")
[ "$out" = "ok" ] || { echo "unexpected output: $out" >&2; exit 1; }
echo "weapon action record: ok"
