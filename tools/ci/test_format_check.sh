#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/format-check.sh.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd -P)
SCRIPT="$HERE/format-check.sh"

tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

make_repo() {
    dir=$1
    mkdir -p "$dir"
    git -C "$dir" init -q
    git -C "$dir" config user.name "mo"
    git -C "$dir" config user.email "me@itsmo.me"
    for rel in \
        port.json code/sys/keep code/qcommon/keep code/sys/keep \
        code/renderer/keep code/client/keep code/ui/keep code/game/g_public.h \
        packaging/keep tests/install/keep \
        cmake/game.cmake tools/ci/check.sh; do
        mkdir -p "$dir/$(dirname "$rel")"
        if [ "$rel" = "port.json" ]; then
            printf '{"format": 1}\n' > "$dir/$rel"
        else
            printf 'x\n' > "$dir/$rel"
        fi
    done
    cp -- "$SCRIPT" "$dir/tools/ci/format-check.sh"
}

# 1. Rejects undeclared root entry while allowing examples and recomplauncher.json.
r1="$tmp/r1"
make_repo "$r1"
mkdir -p "$r1/examples/mods" "$r1/rogue_dir"
printf 'x\n' > "$r1/examples/mods/keep"
printf '{"format": 1}\n' > "$r1/recomplauncher.json"
printf 'x\n' > "$r1/rogue_dir/file.txt"
git -C "$r1" add .
git -C "$r1" commit -q -m "init"
rc=0
err=$(cd "$r1" && sh tools/ci/format-check.sh --strict 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -Fq "unexpected top-level entry rogue_dir"
for allowed in examples recomplauncher.json; do
    if printf '%s\n' "$err" | grep -Fq "unexpected top-level entry $allowed"; then
        echo "FAIL: rejected the allowed entry $allowed" >&2
        exit 1
    fi
done

# 2. Accepts standard GitHub workflows, rejects extra workflow.
r2="$tmp/r2"
make_repo "$r2"
mkdir -p "$r2/.github/workflows"
printf 'name: ci\n' > "$r2/.github/workflows/ci.yml"
printf 'name: rel\n' > "$r2/.github/workflows/release.yml"
printf 'name: wiki\n' > "$r2/.github/workflows/wiki.yml"
mkdir -p "$r2/wiki"
printf 'x\n' > "$r2/wiki/Home.md"
git -C "$r2" add .
git -C "$r2" commit -q -m "init"
(cd "$r2" && sh tools/ci/format-check.sh --strict) | grep -Fq "format: ok"

printf 'name: extra\n' > "$r2/.github/workflows/extra.yml"
rc=0
err=$(cd "$r2" && sh tools/ci/format-check.sh --strict 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -Fq "extra workflow .github/workflows/extra.yml"

# 3. Rejects tracked .py files and python shebangs.
r3="$tmp/r3"
make_repo "$r3"
printf 'print(1)\n' > "$r3/tools/stray.py"
git -C "$r3" add .
git -C "$r3" commit -q -m "init"
rc=0
err=$(cd "$r3" && sh tools/ci/format-check.sh --strict 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -iq "python"

rm -f -- "$r3/tools/stray.py"
printf '#!/usr/bin/env %s3\nprint(1)\n' python > "$r3/tools/stray"
git -C "$r3" add -A
git -C "$r3" commit -q -m "shebang"
rc=0
err=$(cd "$r3" && sh tools/ci/format-check.sh --strict 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -iq "python"

# 4. Rejects a second language beside C, C++, CMake and shell. A shell script passes.
r4="$tmp/r4"
make_repo "$r4"
printf '#!/bin/sh\nexit 0\n' > "$r4/tools/helper.sh"
git -C "$r4" add .
git -C "$r4" commit -q -m "init"
(cd "$r4" && sh tools/ci/format-check.sh --strict >/dev/null 2>&1)
printf 'class Stray {}\n' > "$r4/tools/Stray.java"
git -C "$r4" add -A
git -C "$r4" commit -q -m "java"
rc=0
err=$(cd "$r4" && sh tools/ci/format-check.sh --strict 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -Fq "foreign language file tracked: tools/Stray.java"
rm -f -- "$r4/tools/Stray.java"
printf '#!/usr/bin/env %s\nprint 1;\n' perl > "$r4/tools/stray"
git -C "$r4" add -A
git -C "$r4" commit -q -m "shebang"
rc=0
err=$(cd "$r4" && sh tools/ci/format-check.sh --strict 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -Fq "foreign language shebang tracked: tools/stray"

# 5. Rejects every Python pattern in .gitignore. A clean .gitignore passes.
r5="$tmp/r5"
make_repo "$r5"
printf '/build/\n*.o\n' > "$r5/.gitignore"
git -C "$r5" add .
git -C "$r5" commit -q -m "init"
(cd "$r5" && sh tools/ci/format-check.sh --strict >/dev/null 2>&1)
for pat in '__pycache__/' '*.pyc' '*.pyo' '.venv/' '.pytest_cache/' '.ruff_cache/' 'python'; do
    printf '/build/\n%s\n' "$pat" > "$r5/.gitignore"
    git -C "$r5" add -A
    git -C "$r5" commit -q -m "ignore $pat"
    rc=0
    err=$(cd "$r5" && sh tools/ci/format-check.sh --strict 2>&1) || rc=$?
    [ "$rc" -ne 0 ] || { echo "accepted .gitignore pattern $pat" >&2; exit 1; }
    printf '%s\n' "$err" | grep -Fq "Python pattern in .gitignore: .gitignore"
done

# 6. Rejects Python3 in CMake or workflows.
r6="$tmp/r6"
make_repo "$r6"
mkdir -p "$r6/.github/workflows"
printf 'name: ci\n' > "$r6/.github/workflows/ci.yml"
git -C "$r6" add .
git -C "$r6" commit -q -m "init"
(cd "$r6" && sh tools/ci/format-check.sh --strict >/dev/null 2>&1)
printf 'find_package(%s3 COMPONENTS Interpreter)\n' Python > "$r6/cmake/game.cmake"
git -C "$r6" add -A
git -C "$r6" commit -q -m "cmake"
rc=0
err=$(cd "$r6" && sh tools/ci/format-check.sh --strict 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -Fq "Python3 in CMake or workflows: cmake/game.cmake"
printf 'x\n' > "$r6/cmake/game.cmake"
printf 'name: ci\n  run: apt-get install -y %s3\n' python > "$r6/.github/workflows/ci.yml"
git -C "$r6" add -A
git -C "$r6" commit -q -m "workflow"
rc=0
err=$(cd "$r6" && sh tools/ci/format-check.sh --strict 2>&1) || rc=$?
[ "$rc" -ne 0 ]
printf '%s\n' "$err" | grep -Fq "Python3 in CMake or workflows: .github/workflows/ci.yml"

echo "test_format_check: ok"
