#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/tidy-gate.sh with a faked clang-tidy: it logs the unit it was given and prints the findings listed in
# $FAKE_FINDINGS for that unit as "<unit> <count>" lines. No real clang-tidy runs.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
GATE="$HERE/tidy-gate.sh"
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

repo="$tmp/repo"
mkdir -p "$repo/tools/ci" "$repo/code/a" "$repo/tests/b" "$repo/build"
cp -- "$GATE" "$repo/tools/ci/tidy-gate.sh"
printf 'int a;\n' > "$repo/code/a/a.c"
printf '#include "a.h"\n' > "$repo/code/a/user.c"
printf '#define A 1\n' > "$repo/code/a/a.h"
printf 'int b;\n' > "$repo/tests/b/b.c"
printf 'Checks: x\n' > "$repo/.clang-tidy"
# The layout CMake writes: one key per line.
entry() { printf '{\n  "directory": "%s",\n  "command": "cc",\n  "file": "%s/%s",\n  "output": "x.o"\n}' "$repo/build" "$repo" "$1"; }
{
    printf '[\n'
    entry code/a/a.c; printf ',\n'
    entry code/a/user.c; printf ',\n'
    entry tests/b/b.c; printf '\n]\n'
} > "$repo/build/compile_commands.json"
git -C "$repo" init -q
git -C "$repo" config user.name mo
git -C "$repo" config user.email me@itsmo.me
git -C "$repo" add -A
git -C "$repo" commit -q -m base
base=$(git -C "$repo" rev-parse HEAD)

cat > "$tmp/fake-tidy" <<'EOF'
#!/bin/sh
for last; do :; done
echo "$last" >> "$FAKE_LOG"
# FAKE_FINDINGS lines: "<unit> <count>". Each finding is one line of the clang-tidy format, at a distinct line number.
while read -r unit n; do
    [ "$unit" = "$last" ] || continue
    i=1
    while [ "$i" -le "$n" ]; do
        printf '%s/%s:%d:1: warning: a finding [bugprone-fake]\n' "$FAKE_ROOT" "$unit" "$i"
        i=$((i + 1))
    done
done < "$FAKE_FINDINGS"
exit 1
EOF
chmod +x "$tmp/fake-tidy"
FAKE_LOG="$tmp/log"
FAKE_FINDINGS="$tmp/findings"
FAKE_ROOT=$(cd "$repo" && pwd -P)
export FAKE_LOG FAKE_FINDINGS FAKE_ROOT
CLANG_TIDY="$tmp/fake-tidy"
export CLANG_TIDY
: > "$FAKE_FINDINGS"
run() { : > "$FAKE_LOG"; (cd "$repo" && sh tools/ci/tidy-gate.sh build "$@") > "$tmp/out" 2>&1; }
die() { cat "$tmp/out"; echo "FAIL: $1" >&2; exit 1; }

# 1. Nothing changed: skipped, the program never runs.
run "$base" 2 || die "no change must pass"
[ ! -s "$FAKE_LOG" ] || die "clang-tidy ran with no change"
grep -q skipped "$tmp/out"

# 2. A changed header selects the unit that includes it, a changed .c selects itself, and nothing else runs.
printf '#define A 2\n' > "$repo/code/a/a.h"
printf 'int b2;\n' > "$repo/tests/b/b.c"
run "$base" 2 || die "clean units failed"
sort "$FAKE_LOG" > "$tmp/ran"
printf 'code/a/user.c\ntests/b/b.c\n' | cmp -s - "$tmp/ran" || { cat "$tmp/ran"; die "wrong incremental selection"; }

# 2b. Several changed headers select each of their units once, by the whole file name and also behind a folder.
printf '#define C 1\n' > "$repo/code/a/c.h"
printf '#include "a/c.h"\n#include "a.h"\n' > "$repo/code/a/a.c"
printf '#include "xa.h"\n#include "a_h"\n' > "$repo/tests/b/b.c"
git -C "$repo" add -A
git -C "$repo" commit -q -m headers
headers=$(git -C "$repo" rev-parse HEAD)
printf '#define A 3\n' > "$repo/code/a/a.h"
printf '#define C 2\n' > "$repo/code/a/c.h"
run "$headers" 2 || die "clean header units failed"
sort "$FAKE_LOG" > "$tmp/ran"
printf 'code/a/a.c\ncode/a/user.c\n' | cmp -s - "$tmp/ran" || { cat "$tmp/ran"; die "wrong header selection"; }

# 3. A finding in a unit with no baseline line fails and is printed.
printf 'tests/b/b.c 1\n' > "$FAKE_FINDINGS"
if run "$base" 2; then die "a new finding passed"; fi
grep -q 'tests/b/b.c has 1 finding' "$tmp/out" || die "the file is not named"
grep -q 'bugprone-fake' "$tmp/out" || die "the finding is not printed"

# 4. The baseline allows the findings it counts, and not one more.
printf 'tests/b/b.c 1\n' > "$repo/tools/ci/tidy-baseline.txt"
run "$base" 2 || die "a baseline finding failed"
printf 'tests/b/b.c 2\n' > "$FAKE_FINDINGS"
if run "$base" 2; then die "a finding above the baseline passed"; fi

# 5. A change to .clang-tidy scans every unit.
: > "$FAKE_FINDINGS"
printf 'Checks: y\n' > "$repo/.clang-tidy"
run "$base" 2 || die "clean full scan failed"
[ "$(wc -l < "$FAKE_LOG" | tr -d ' ')" = 3 ] || { cat "$FAKE_LOG"; die ".clang-tidy change did not scan all units"; }

# 6. TIDY_UPDATE rewrites the baseline from a full scan.
printf 'code/a/a.c 3\n' > "$FAKE_FINDINGS"
(cd "$repo" && TIDY_UPDATE=1 sh tools/ci/tidy-gate.sh build FULL 2) > "$tmp/out" 2>&1 || die "update failed"
[ "$(cat "$repo/tools/ci/tidy-baseline.txt")" = "code/a/a.c 3" ] || { cat "$repo/tools/ci/tidy-baseline.txt"; die "wrong baseline"; }

# 7. A path with the retired console text is listed with an at sign (tools/ci/n64_gate.sh searches tracked text for it).
d=n6$(printf 4)
mkdir -p "$repo/code/$d"
printf 'int z;\n' > "$repo/code/$d/z.c"
{ printf '[\n'; entry "code/$d/z.c"; printf '\n]\n'; } > "$repo/build/compile_commands.json"
printf 'code/%s/z.c 1\n' "$d" > "$FAKE_FINDINGS"
printf 'code/@/z.c 1\n' > "$repo/tools/ci/tidy-baseline.txt"
run FULL 2 || die "an at sign baseline row did not match"
printf 'code/%s/z.c 2\n' "$d" > "$FAKE_FINDINGS"
if run FULL 2; then die "a second finding above the at sign row passed"; fi
grep -q 'code/@/z.c has 2' "$tmp/out" || die "the at sign path is not reported"

# 8. A changed header with an uppercase suffix selects the unit that includes it.
printf '#define UP 1\n' > "$repo/code/a/UP.H"
printf '#include "a/UP.H"\n' > "$repo/code/a/upper.c"
{ printf '[\n'; entry code/a/a.c; printf ',\n'; entry code/a/upper.c; printf '\n]\n'; } > "$repo/build/compile_commands.json"
git -C "$repo" add -A
git -C "$repo" commit -q -m upper
printf '#define UP 2\n' > "$repo/code/a/UP.H"
: > "$FAKE_FINDINGS"
run HEAD 2 || die "clean uppercase header run failed"
[ "$(cat "$FAKE_LOG")" = code/a/upper.c ] || { cat "$FAKE_LOG"; die "an uppercase header did not select its unit"; }

# 9. A launcher stands before the program and may leave out a unit it knows. A space in one of its words stays in that word.
cat > "$tmp/a launcher" <<'EOF'
#!/bin/sh
[ "$1" = first ] && [ "$2" = --tally ] || exit 9
tally=$3
shift 3
for last; do :; done
if [ "$last" = code/a/a.c ]; then echo stored >> "$tally"; else echo ran >> "$tally"; "$@"; fi
EOF
chmod +x "$tmp/a launcher"
printf 'code/a/upper.c 1\n' > "$FAKE_FINDINGS"
: > "$FAKE_LOG"
if (cd "$repo" && CLANG_TIDY_LAUNCHER="$tmp/a launcher;first" sh tools/ci/tidy-gate.sh build FULL 2) > "$tmp/out" 2>&1; then
    die "a finding behind the launcher passed"
fi
grep -q '1 unit(s) ran, 1 came from the store' "$tmp/out" || die "the units left out are not counted"
[ "$(cat "$FAKE_LOG")" = code/a/upper.c ] || { cat "$FAKE_LOG"; die "the unit the launcher knew ran"; }
grep -q 'code/a/upper.c has 1 finding' "$tmp/out" || die "the finding behind the launcher is not named"
: > "$FAKE_FINDINGS"

# 10. A missing database stops the run.
rm -f -- "$repo/build/compile_commands.json"
if run FULL 2; then die "a missing database passed"; fi
echo "tidy-gate: ok"
