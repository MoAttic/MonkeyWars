#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Refuses runtime overlays: a runtime record is read only through the named field of its one owner struct.
# Usage: sh tools/ci/runtime-overlay-lint.sh [scan-dir wire-list]
# With no argument it scans the tracked C sources under code/game against tools/ci/wire_records.txt.
# wire-list lines are "<struct> <file>": a fixed record read from pack bytes, which may keep unread pad bytes.
# L1 a pad*, padding*, reserved*, unk* or unknown* array member in a struct that is not a wire record.
# L2 a wire record with a pointer member, with no sizeof _Static_assert, or missing from its file.
# L3 STORAGE_VIEW. L4 a view<hex>_<n> member. L5 a byte or uintptr_t cast plus a literal outside a wire record body.
# L6 (unsigned int) or (u32) of an address: a cast of &expr, or of a global that is a whole initializer element. L7 a five digit 0x1XXXX literal used as an offset (after +, - or [) in a
# file naming Shared_World or g_world. A flag constant such as 0x10000 in a mask stays legal.
set -eu
cd "$(dirname "$0")/../.."

if [ "$#" -eq 0 ]; then
    scan=code/game
    wire=tools/ci/wire_records.txt
elif [ "$#" -eq 2 ]; then
    scan=$1
    wire=$2
else
    echo "usage: tools/ci/runtime-overlay-lint.sh [scan-dir wire-list]" >&2
    exit 2
fi
[ -d "$scan" ] || { echo "runtime-overlay-lint: scan directory $scan does not exist" >&2; exit 2; }
[ -f "$wire" ] || { echo "runtime-overlay-lint: wire list $wire does not exist" >&2; exit 2; }

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

if [ "$#" -eq 0 ]; then
    git ls-files -z -- "$scan" > "$tmp/tracked"
    # A tracked file that is deleted in the work tree has nothing to scan.
    tr '\0' '\n' < "$tmp/tracked" | grep -E '\.(c|h|C|H|inc)$' |
        while IFS= read -r f; do
            if [ -f "$f" ]; then printf '%s\n' "$f"; fi
        done > "$tmp/files" || true
else
    find "$scan" -type f \( -name '*.c' -o -name '*.h' -o -name '*.C' -o -name '*.H' -o -name '*.inc' \) | sort > "$tmp/files"
fi
[ -s "$tmp/files" ] || { echo "runtime-overlay-lint: no C source under $scan" >&2; exit 2; }

grep -vE '^[[:space:]]*(#|$)' "$wire" > "$tmp/wire" || true
while read -r name path rest; do
    if [ -z "${path:-}" ] || [ -n "${rest:-}" ]; then
        echo "runtime-overlay-lint: $wire: malformed line '$name ${path:-} ${rest:-}'" >&2
        exit 2
    fi
done < "$tmp/wire"
awk '{print $1}' "$tmp/wire" | sort -u > "$tmp/wire_names"
awk '{print $2}' "$tmp/wire" | sort -u > "$tmp/wire_files"

: > "$tmp/hits"
: > "$tmp/wire_ranges"
hit() {
    # hit RULE: reads "path:line:text" lines and records them under RULE.
    sed "s|^|$1 |" >> "$tmp/hits"
}

scan_files() {
    # scan_files LIST COMMAND...: runs COMMAND over the files named one per line in LIST, spaces included.
    list=$1
    shift
    tr '\n' '\0' < "$list" | xargs -0 "$@"
}

# L1: walk each file once and name the top level struct or union holding a pad like array member.
scan_files "$tmp/files" awk '
    FNR == 1 { depth = 0; name = ""; pending = "" }
    {
        line = $0
        sub(/\/\/.*$/, "", line)
        if (depth == 0 && match(line, /(struct|union)[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*\{/)) {
            head = substr(line, RSTART, RLENGTH)
            sub(/^(struct|union)[ \t]+/, "", head)
            sub(/[ \t]*\{$/, "", head)
            name = head
        } else if (depth == 0 && line ~ /(struct|union)[ \t]*\{/) {
            name = ""
        }
        opens = gsub(/\{/, "{", line)
        closes = gsub(/\}/, "}", line)
        if ((depth > 0 || opens > 0) && line ~ /[^A-Za-z0-9_](pad|padding|reserved|unk|unknown)[A-Za-z0-9_]*[ \t]*\[/) {
            pending = pending FILENAME ":" FNR ":" $0 "\n"
        }
        depth += opens - closes
        if (depth == 0 && (opens > 0 || closes > 0) && pending != "") {
            tail = line
            if (name == "" && match(tail, /\}[ \t]*[A-Za-z_][A-Za-z0-9_]*[ \t]*;/)) {
                t = substr(tail, RSTART + 1, RLENGTH - 2)
                gsub(/[ \t]/, "", t)
                name = t
            }
            n = split(pending, rows, "\n")
            for (i = 1; i < n; i++) print (name == "" ? "(anonymous)" : name) "\t" rows[i]
            pending = ""
        }
        if (depth == 0) name = ""
    }
' > "$tmp/l1"
awk -F '\t' -v names="$tmp/wire_names" '
    BEGIN { while ((getline n < names) > 0) wire[n] = 1 }
    !($1 in wire) { print $2 " [struct " $1 "]" }
' "$tmp/l1" | hit L1

# L2: every wire record exists in its file, holds no pointer member and asserts its size.
while read -r name path; do
    case "$path" in
        "$scan"/*) ;;
        *)
            # The fixtures share one wire list across their directories. The tracked scan must hold every record.
            if [ "$#" -eq 0 ]; then
                echo "$path:0: wire record $name: file is not under $scan" | hit L2
            fi
            continue ;;
    esac
    if [ ! -f "$path" ]; then
        echo "$path:0: wire record $name: file does not exist" | hit L2
        continue
    fi
    body=$(awk -v n="$name" '
        !found && ($0 ~ "(struct|union)[ \t]+" n "[ \t]*\\{" || ($0 ~ /typedef[ \t]+(struct|union)[ \t]*\{/ && pend == 0)) {
            if ($0 ~ "(struct|union)[ \t]+" n "[ \t]*\\{") { found = 1 } else { cand = 1; buf = ""; start = FNR }
        }
        found || cand {
            row = FNR ":" $0
            if (found) print row; else buf = buf row "\n"
            o = gsub(/\{/, "{"); c = gsub(/\}/, "}"); depth += o - c
            if (depth == 0 && (o > 0 || c > 0)) {
                if (cand && $0 ~ "\\}[ \t]*" n "[ \t]*;") { printf "%s", buf; found = 1 }
                if (found) exit
                cand = 0
            }
        }
    ' "$path")
    if [ -z "$body" ]; then
        echo "$path:0: wire record $name: no definition in this file" | hit L2
        continue
    fi
    printf '%s\n' "$body" | awk -F: -v p="$path" 'NR == 1 { first = $1 } { last = $1 } END { print p, first, last }' >> "$tmp/wire_ranges"
    printf '%s\n' "$body" | grep -E '(\*[[:space:]]*[A-Za-z_][A-Za-z0-9_]*[[:space:]]*(\[[^]]*\])*[[:space:]]*;|\(\*)' |
        sed "s|^|$path:|; s|\$| [wire record $name has a pointer member]|" | hit L2
    if ! grep -qE "_Static_assert[[:space:]]*\([[:space:]]*sizeof[[:space:]]*\([[:space:]]*((struct|union)[[:space:]]+)?$name[[:space:]]*\)" "$path"; then
        echo "$path:0: wire record $name: no _Static_assert(sizeof($name))" | hit L2
    fi
done < "$tmp/wire"

# L3 to L7 are line rules.
scan_files "$tmp/files" grep -nH -E 'STORAGE_VIEW' | hit L3 || true
scan_files "$tmp/files" grep -nH -E '\bview[0-9A-Fa-f]+_[0-9]+\b' | hit L4 || true
# L5 checks every file, including a wire file, and exempts only the lines inside a wire record body.
l5='\(((const|unsigned)[[:space:]]+)?(char|u8|s8)[[:space:]]*\*[[:space:]]*\)|\(uintptr_t\)'
l5="($l5)[[:space:]]*([A-Za-z_][A-Za-z0-9_]*((->|\.)[A-Za-z_][A-Za-z0-9_]*)*|\([^()]*\))[[:space:]]*\+[[:space:]]*(0[xX][0-9A-Fa-f]+|[0-9]+)\b"
scan_files "$tmp/files" grep -nH -E "$l5" |
    awk -F: -v ranges="$tmp/wire_ranges" '
        BEGIN { while ((getline r < ranges) > 0) { split(r, f, " "); n++; rp[n] = f[1]; ra[n] = f[2]; rb[n] = f[3] } }
        { for (i = 1; i <= n; i++) if ($1 == rp[i] && $2 + 0 >= ra[i] + 0 && $2 + 0 <= rb[i] + 0) next; print }
    ' | hit L5 || true
# L6 refuses an address stored as a 32 bit word. Pattern A is a cast of an address of expression. Pattern B is a cast of
# a global that is an initializer element, optionally plus a literal. A value cast such as a stamp age stays legal.
l6a='\((unsigned int|u32)\)[[:space:]]*\(?[[:space:]]*&'
l6b='(^|[{,])[[:space:]]*\((unsigned int|u32)\)[[:space:]]*\(?[[:space:]]*g_[A-Za-z0-9_]+[[:space:]]*(\+[[:space:]]*(0[xX][0-9A-Fa-f]+|[0-9]+)[[:space:]]*)?\)?[[:space:]]*([,}]|$)'
scan_files "$tmp/files" grep -nH -E "$l6a|$l6b" | hit L6 || true
scan_files "$tmp/files" grep -lE '\b(Shared_World|g_world)\b' > "$tmp/l7files" || true
if [ -s "$tmp/l7files" ]; then
    scan_files "$tmp/l7files" grep -nH -E '[-+[][[:space:]]*0[xX]1[0-9A-Fa-f]{4}[uUlL]*\b' | hit L7 || true
fi

if [ -s "$tmp/hits" ]; then
    sed 's|^|runtime-overlay-lint: |' "$tmp/hits" >&2
    echo "runtime-overlay-lint: $(wc -l < "$tmp/hits") finding(s). Read a runtime record through its owner field, keep pads only in wire records." >&2
    exit 1
fi
echo "runtime-overlay-lint: ok"
