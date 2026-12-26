#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The clang-tidy gate. .clang-tidy holds the checks (bugprone, clang-analyzer, cert, portability) and makes each one an error.
# Usage: sh tools/ci/tidy-gate.sh <build dir> <base commit | FULL> <jobs>
# The gate is incremental. A base commit scans the translation units that changed since it: a changed .c file, and the units
# that include a changed header by its file name. A change to .clang-tidy or to this script, or the word FULL, scans every
# unit under code and tests. The units come from the compile_commands.json of the build dir, so each is checked with the
# flags it builds with.
# The code that exists today carries findings, listed per file in tools/ci/tidy-baseline.txt ("<path> <count>"). The gate
# fails when a file has more findings than its line (no line means none): new code is clean, and a count only goes down.
# TIDY_UPDATE=1 with FULL rewrites the baseline from a scan: lower it when a file gets cleaner, never to admit new findings.
# CLANG_TIDY names the program (default clang-tidy). A missing program or database stops the run.
# CLANG_TIDY_LAUNCHER names a program that is started before it, its words parted by semicolons as in
# CMAKE_C_COMPILER_LAUNCHER. It may leave out a unit that it knows to be clean. It takes --tally and a file, and adds the
# line stored there for each unit it left out.
set -eu
[ "$#" -eq 3 ] || { echo "usage: tidy-gate.sh <build dir> <base commit | FULL> <jobs>" >&2; exit 2; }
build=$1
base=$2
jobs=$3
cd "$(dirname "$0")/../.."
root=$(pwd -P)
tidy=${CLANG_TIDY:-clang-tidy}
baseline=tools/ci/tidy-baseline.txt
command -v "$tidy" > /dev/null 2>&1 || { echo "tidy: $tidy is not on PATH: run tools/ci/install-llvm.sh" >&2; exit 1; }
db="$build/compile_commands.json"
[ -f "$db" ] || { echo "tidy: $db is missing: configure with CMAKE_EXPORT_COMPILE_COMMANDS=ON" >&2; exit 1; }

work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
# Every unit of the database that lives under code or tests, as a path relative to the repository root.
sed -n 's/^[[:space:]]*"file":[[:space:]]*"\(.*\)",\{0,1\}$/\1/p' "$db" |
    sed "s|^$root/||" | grep -E '^(code|tests)/.*\.c$' | LC_ALL=C sort -u > "$work/all" || true

if [ "$base" = FULL ] || [ -n "$(git diff --name-only --no-renames "$base" -- .clang-tidy tools/ci/tidy-gate.sh)" ]; then
    cp -- "$work/all" "$work/units"
else
    git diff --name-only --no-renames --diff-filter=d "$base" -- code tests > "$work/changed"
    # The changed headers as one pattern, so every unit is read once however many headers changed.
    names=$(sed -n 's|.*/||; /\.[hH]$/ { s/\./\\./g; p; }' "$work/changed" | LC_ALL=C sort -u | paste -sd'|' -)
    {
        grep '\.c$' "$work/changed" || true
        if [ -n "$names" ]; then
            # grep -s passes over a unit of the database that is gone from the tree, and no match is no error.
            tr '\n' '\0' < "$work/all" | xargs -0 -r grep -lsE -e \
                "^[[:space:]]*#[[:space:]]*include[[:space:]]+[\"<]([^\">]*/)?($names)[\">]" -- || true
        fi
    } | LC_ALL=C sort -u | LC_ALL=C comm -12 - "$work/all" > "$work/units"
fi

count=$(wc -l < "$work/units" | tr -d ' ')
if [ "$count" -eq 0 ] && [ "${TIDY_UPDATE:-0}" != 1 ]; then
    echo "tidy: skipped, no unit under code or tests changed"
    exit 0
fi
echo "tidy: $count unit(s)"
mkdir -p "$work/out"
# One output file per unit. A finding makes the program exit nonzero, so the exit status is not the verdict: the findings are.
: > "$work/tally"
launcher=${CLANG_TIDY_LAUNCHER:+"$CLANG_TIDY_LAUNCHER;--tally;$work/tally"}
export tidy build work launcher
tr '\n' '\0' < "$work/units" | xargs -0 -n 1 -P "$jobs" sh -c \
    'IFS=";"; set -f; $launcher "$tidy" -p "$build" --quiet "$1" > "$work/out/$(printf %s "$1" | tr / _)" 2>&1 || true' sh
stored=$(grep -c '^stored$' "$work/tally" || true)
echo "tidy: $((count - stored)) unit(s) ran, $stored came from the store"

# Each diagnostic once (a header reaches several units), as "path:line:col check", paths relative to the root.
cat "$work"/out/* 2> /dev/null | grep -E '^[^ ]+:[0-9]+:[0-9]+: (error|warning): .*\[[^]]*\]$' |
    sed -e "s|^$root/||" -e ':a' -e 's|[^/]*/\.\./||' -e 'ta' | sed 's/^\([^ ]*\): [a-z]*: .*\[\([^]]*\)\]$/\1 \2/' |
    LC_ALL=C sort -u > "$work/found"
# The baseline names a path with the at sign for the text tools/ci/n64_gate.sh searches for (any case), so listing a path
# there adds no match to that gate.
sed 's/:[0-9]*:[0-9]* .*//;s/:[0-9]*$//' "$work/found" | LC_ALL=C sort | uniq -c | awk '{ print $2, $1 }' |
    sed 's/[nN]6''4/@/g' > "$work/counts"

if [ "${TIDY_UPDATE:-0}" = 1 ]; then
    [ "$base" = FULL ] || { echo "tidy: TIDY_UPDATE needs FULL" >&2; exit 2; }
    cp -- "$work/counts" "$baseline"
    echo "tidy: baseline rewritten, $(wc -l < "$baseline" | tr -d ' ') file(s)"
    exit 0
fi

[ -f "$baseline" ] || : > "$work/base"
[ ! -f "$baseline" ] || cp -- "$baseline" "$work/base"
awk 'FILENAME == ARGV[1] { allowed[$1] = $2; next }
     { n = ($1 in allowed) ? allowed[$1] : 0
       if ($2 > n) { printf "tidy: %s has %d finding(s), the baseline allows %d\n", $1, $2, n; bad = 1 } }
     END { exit bad }' "$work/base" "$work/counts" > "$work/verdict" || {
    cat "$work/verdict" >&2
    for path in $(sed -n 's/^tidy: \([^ ]*\) has .*/\1/p' "$work/verdict" | sed 's/@/[nN]6''4/g'); do
        grep -h "$path:" "$work"/out/* | grep -E ': (error|warning): ' | sort -u | head -20 >&2
    done
    exit 1
}
echo "tidy: no file above its baseline"
