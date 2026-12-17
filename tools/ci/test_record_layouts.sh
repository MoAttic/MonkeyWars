#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/record_layouts.sh and tools/ci/gen_guest_checks.sh.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
RL="$HERE/record_layouts.sh"
GEN="$HERE/gen_guest_checks.sh"

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

# 1. Synthetic TSV comparisons: equal, diff, host-only, stale host-only, bad host-only line.
printf 'R\tstruct\tFoo\tFoo\t\tcode/game/include/COMMON/A.H\t10\t1\t8\tnext:0:0;count:4:0\n' > "$tmp/a32.tsv"
printf 'R\tstruct\tFoo\tFoo\t\tcode/game/include/COMMON/A.H\t10\t1\t16\tnext:0:0;count:8:0\n' > "$tmp/a64.tsv"
: > "$tmp/empty_ho.txt"

sh "$RL" compare --i386 "$tmp/a32.tsv" --x86_64 "$tmp/a32.tsv" --host-only "$tmp/empty_ho.txt" | grep -q 'records that differ: 0'

rc=0
out=$(sh "$RL" compare --i386 "$tmp/a32.tsv" --x86_64 "$tmp/a64.tsv" --host-only "$tmp/empty_ho.txt") || rc=$?
[ "$rc" -eq 1 ]
printf '%s\n' "$out" | grep -Fq 'DIFF struct Foo code/game/include/COMMON/A.H'
printf '%s\n' "$out" | grep -Fq 'size 8 -> 16'
printf '%s\n' "$out" | grep -Fq 'count offset 4 -> 8'

printf 'Foo\tholds a host handle\n' > "$tmp/ho.txt"
out=$(sh "$RL" compare --i386 "$tmp/a32.tsv" --x86_64 "$tmp/a64.tsv" --host-only "$tmp/ho.txt")
printf '%s\n' "$out" | grep -Fq 'records that differ: 0'
printf '%s\n' "$out" | grep -Fq 'host only records that differ: 1'

# Stale host-only entry fails when records match.
rc=0
out=$(sh "$RL" compare --i386 "$tmp/a32.tsv" --x86_64 "$tmp/a32.tsv" --host-only "$tmp/ho.txt") || rc=$?
[ "$rc" -eq 1 ]
printf '%s\n' "$out" | grep -Fq 'STALE host only entry Foo'

# Host-only line without a reason fails.
printf 'Foo\n' > "$tmp/bad_ho.txt"
! sh "$RL" compare --i386 "$tmp/a32.tsv" --x86_64 "$tmp/a64.tsv" --host-only "$tmp/bad_ho.txt" 2>/dev/null

# 2. Generator produces valid _Static_assert checks and skips bitfields/host-only/local records.
cat > "$tmp/gen.tsv" <<'EOF'
R	struct	Foo	Foo		code/game/include/COMMON/A.H	10	1	8	next:0:0;count:4:0;-:4:0;flag:4:3
R	struct	Local	Local		code/game/src/Y/Y.c	10	0	4	x:0:0
R	struct	Host	Host		code/game/include/COMMON/A.H	20	1	4	x:0:0
EOF
printf 'Host\thost only\n' > "$tmp/gen_ho.txt"
mkdir -p "$tmp/repo/code/game/include/PORT"
sh "$GEN" "$tmp/gen.tsv" --root "$tmp/repo" --host-only "$tmp/gen_ho.txt"
sec="$tmp/repo/code/game/include/PORT/GUEST_CHECKS/INCLUDE_COMMON_A_H.H"
[ -f "$sec" ]
grep -Fq 'GUEST_RECORD_SIZE(struct Foo, 8)' "$sec"
grep -Fq 'GUEST_RECORD_AT(struct Foo, count, 4)' "$sec"
! grep -Fq 'flag' "$sec"
! grep -Fq 'Host' "$sec"
[ ! -e "$tmp/repo/code/game/include/PORT/GUEST_CHECKS/SRC_Y_Y_C.H" ]

# 3. End-to-end DWARF dump with real gcc when -m32 is available.
if command -v gcc >/dev/null 2>&1 && gcc -m32 -fsyntax-only -x c /dev/null 2>/dev/null; then
    mkdir -p "$tmp/src/code/game/include" "$tmp/b32/decomp" "$tmp/b64/decomp"
    cat > "$tmp/src/code/game/include/sample.h" <<'EOF'
struct SampleRec { void *ptr; int count; };
EOF
    cat > "$tmp/src/unit.c" <<'EOF'
#include "code/game/include/sample.h"
struct SampleRec g_sample;
EOF
    gcc -m32 -g -I"$tmp/src" -c "$tmp/src/unit.c" -o "$tmp/b32/decomp/unit.o"
    gcc -m64 -g -I"$tmp/src" -c "$tmp/src/unit.c" -o "$tmp/b64/decomp/unit.o"
    rc=0
    out=$(sh "$RL" compare --i386 "$tmp/b32" --x86_64 "$tmp/b64" --host-only "$tmp/empty_ho.txt") || rc=$?
    [ "$rc" -eq 1 ]
    printf '%s\n' "$out" | grep -Fq 'DIFF struct SampleRec code/game/include/sample.h'
    printf '%s\n' "$out" | grep -Fq 'size 8 -> 16'
fi

echo "test_record_layouts: ok"
