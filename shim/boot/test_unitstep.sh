#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
runner=$1
cc=$2
work=$(mktemp -d "$PWD/unitstep.XXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"
mkdir a longer
printf 'compiler one' > tool
for tree in a longer; do
    echo 1 > "$tree/header"
    echo other > "$tree/second"
done

# Each step records a real execution, independently of the outputs being restored.
cat > compile.sh <<'SCRIPT'
set -eu
echo ran >> runs
cat "$1/header" > "$1/$2.o"
printf 'old: %s/header \\\n %s/second\n' "$1" "$1" > "$1/$2.d"
echo body > "$1/$2.i"
echo stub > "$1/$2.stubs.o"
echo inventory > "$1/$2.json"
SCRIPT
words() {
    base="$1/$2"
    printf '%s\n' @unit --base "$base" --source "$2" --root "$1" --map "$1=src" \
        --compiler "$work/tool" --objcache "$work/cache" --out "$base.o" --out "$base.i" \
        --out "$base.stubs.o" --out "$base.json" --out "$base.failed" --drop "$base.old" \
        --depfile "$base.d" --dep-target "$base.o" -- sh compile.sh "$1" "$2"
}
group() {
    words "$work/$1" u > args
    words "$work/$1" v >> args
    "$runner" --group-depfile group.d --group-target first @args
    test "$(cat group.d)" = "first: $work/$1/header $work/$1/second"
    for unit in u v; do
        test "$(cat "$1/$unit.d")" = "$work/$1/$unit.o: $work/$1/header $work/$1/second"
        cmp "$1/header" "$1/$unit.o"
    done
    test "$(wc -l < runs)" -eq "$2"
}
group a 2
touch tool longer/u.failed longer/v.old
group longer 2
test ! -e longer/u.failed
test ! -e longer/v.old
for ext in o i stubs.o json; do cmp "a/u.$ext" "longer/u.$ext"; done
echo 2 > longer/header
group longer 4
printf 'compiler two' > tool
group longer 6
echo '# changed' >> compile.sh
group longer 8
for entry in cache/native/*/*.unit; do printf 'broken' > "$entry"; done
group longer 10

# Refusals never enter the cache. Stop just this unit, run its peers and return the first error.
for mode in enabled disabled; do
    set --
    if test "$mode" = enabled; then set -- --objcache failures; fi
    for pass in first second; do
        rc=0
        "$runner" --group-target bad --group-depfile bad.d \
            @unit --base bad "$@" --out bad.o --out bad.failed --depfile bad.dep -- \
            sh -c 'echo bad >> attempts; echo "bad: tool" >bad.dep; echo "duplicate member team" >bad.failed; cat bad.failed; exit 7' \
            --- touch never @unit --base next -- sh -c 'echo peer >&2; exit 9' \
            @unit --base last -- touch "$pass" 2>err || rc=$?
        test "$rc" = 7
        grep -q 'duplicate member team' err
        grep -q peer err
        test -e "$pass"
        test ! -e never
        test ! -e bad.d
        test ! -e bad.o
        test ! -e failures
    done
done
test "$(wc -l <attempts)" = 4
"$runner" --base bad -- touch bad.o --- touch bad.stubs.o
test ! -e bad.failed
test -e bad.stubs.o
for pass in first second; do
    "$runner" --base empty --objcache empty-cache --depfile empty.d --out empty.o -- \
        sh -c 'echo empty: >empty.d; echo ran >>empty.o'
done
test "$(wc -l <empty.o)" = 2
test ! -e empty-cache
if "$runner" --base malformed -- touch unexpected ---; then exit 1; fi
test ! -e unexpected
if "$runner" --base broken --depfile malformed.d -- sh -c 'echo bad >malformed.d'; then exit 1; fi
if "$runner" --unknown x -- true; then exit 1; fi
if "$runner" @missing; then exit 1; fi

# A coverage hit must name the canonical destination, even through a symlink. Clang notes carry no compile directory, so
# they must come back byte for byte; notes that do carry it (GCC 12 and later) must name the canonical directory.
ln -s longer alias
for tree in a alias; do
    (
        cd "$tree"
        echo 'int f(void) {return 1;}' > f.c
        "$runner" --base f --compiler "$cc" --objcache "$work/coverage" --out f.o --out f.gcno \
            --depfile f.d -- sh -c 'echo compile >> ../counts' --- "$cc" --coverage -MD -c f.c -o f.o
        grep -aFq "$(pwd -P)" f.gcno || "$cc" --version | grep -q clang
    )
done
cmp a/f.gcno longer/f.gcno
cmp a/f.o longer/f.o
test "$(wc -l <counts)" = 1

# Neither an image refusal nor a damaged coverage record can restore an empty object.
for pass in first second; do
    "$runner" --base image --objcache images --depfile image.d --out image.o --out image.err -- \
        sh -c 'echo image: tool > image.d; : >image.o; echo refused >image.err; echo ran >>image-runs'
    "$runner" --base damaged --objcache notes --depfile damaged.d --out damaged.gcno -- \
        sh -c 'echo damaged: tool >damaged.d; echo bad >damaged.gcno; echo ran >>notes-runs'
done
test "$(wc -l <image-runs)" = 2
test "$(wc -l <notes-runs)" = 2
test ! -e images
# A bad block or missing tool cannot suppress its peers.
rc=0
"$runner" @unit --base missing -- ./no-such-compiler @unit --base peer -- touch survived || rc=$?
test "$rc" = 127
test -e survived
rc=0
"$runner" @unit --bogus value -- false @unit --base peer -- touch continued || rc=$?
test "$rc" = 1
test -e continued
# A read-only cache is a miss, not a compile failure.
touch not-a-directory
"$runner" --base writable --depfile writable.d --objcache not-a-directory --out writable.o -- \
    sh -c 'echo writable: tool >writable.d; echo output >writable.o'
test "$(cat writable.o)" = output

# Never cache a step which wrote a refusal despite exiting successfully.
for dep in empty full; do
    if "$runner" --base "$dep" --depfile "$dep.d" --out "$dep.o" --out "$dep.failed" \
        --objcache refusals -- sh -c '
            echo "shared.h:181 duplicate member team" > "$1.failed"
            : > "$1.o"
            if test "$1" = full; then echo "full.o: tool"; else echo "empty.o:"; fi > "$1.d"
        ' sh "$dep"; then exit 1; fi
    test -s "$dep.failed"
    test ! -e refusals
done
