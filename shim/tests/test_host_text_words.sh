#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Fail if any function-local static array in code/game/src is stored via GUEST_SET/GUEST_WORD/GUEST_STORE_AT without n64c_guest_pin.
set -eu

[ "$#" -eq 1 ] || { echo "usage: test_host_text_words.sh SOURCE_ROOT" >&2; exit 2; }
ROOT=$1

bad=0
tmp_list=$(mktemp)
trap 'rm -f -- "$tmp_list"' EXIT

find "$ROOT/code/game/src" -type f -name '*.c' | LC_ALL=C sort > "$tmp_list"

while IFS= read -r path; do
    [ -n "$path" ] || continue
    if ! awk -v path="$path" '
    {
        lines[NR] = $0
        if ($0 ~ /^[ \t]+static[ \t]+(const[ \t]+)?(u8|char|unsigned[ \t]+char|s8|u16|s16|u32|s32)[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*\[[^\]]*\][ \t]*=/) {
            s = $0
            sub(/\[.*$/, "", s)
            sub(/[ \t]+$/, "", s)
            sub(/^.*[ \t]/, "", s)
            arrays[s] = 1
            has_arr = 1
        }
    }
    END {
        if (!has_arr) exit 0
        fail = 0
        for (i = 1; i <= NR; i++) {
            line = lines[i]
            if (line !~ /GUEST_(SET|WORD|STORE_AT)[ \t]*\(/) continue
            if (index(line, "n64c_guest_pin") > 0) continue
            for (nm in arrays) {
                pat = "(^|[^A-Za-z0-9_])" nm "([^A-Za-z0-9_]|$)"
                if (line ~ pat) {
                    printf "%s:%d stores the host array %s without n64c_guest_pin\n", path, i, nm
                    fail = 1
                }
            }
        }
        exit fail
    }' "$path"; then
        bad=1
    fi
done < "$tmp_list"

[ "$bad" -eq 0 ] || exit 1
echo "host text words: 0 problem(s)"
