#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/runtime-overlay-lint.sh: the clean fixture passes, each bad fixture fails on its own rule only.
set -eu
cd "$(dirname "$0")/../.."
F=tests/runtime_overlay_lint
WIRE=$F/wire_records.txt
tmp=$(mktemp)
work=$(mktemp -d)
trap 'rm -rf -- "$tmp" "$work"' EXIT

sh tools/ci/runtime-overlay-lint.sh "$F/clean" "$WIRE" >/dev/null 2>"$tmp" || {
    echo "FAIL: the clean fixture was refused:" >&2
    cat "$tmp" >&2
    exit 1
}

for rule in L1 L2 L3 L4 L5 L6 L7; do
    dir=$F/$(echo "$rule" | tr L l)
    if sh tools/ci/runtime-overlay-lint.sh "$dir" "$WIRE" >/dev/null 2>"$tmp"; then
        echo "FAIL: $dir passed, $rule must refuse it" >&2
        exit 1
    fi
    grep -q "^runtime-overlay-lint: $rule $dir/" "$tmp" || {
        echo "FAIL: $dir was not refused by $rule:" >&2
        cat "$tmp" >&2
        exit 1
    }
    others=$(grep -E '^runtime-overlay-lint: L[0-9] ' "$tmp" | grep -v "^runtime-overlay-lint: $rule " || true)
    if [ -n "$others" ]; then
        echo "FAIL: $dir hit rules other than $rule:" >&2
        printf '%s\n' "$others" >&2
        exit 1
    fi
done

if sh tools/ci/runtime-overlay-lint.sh "$F/clean" "$F/missing.txt" >/dev/null 2>&1; then
    echo "FAIL: a missing wire list was accepted" >&2
    exit 1
fi
refused() { # expected-text, command...
    want=$1
    shift
    if "$@" >"$tmp" 2>&1; then
        echo "FAIL: passed, '$want' was expected" >&2
        exit 1
    fi
    grep -q -- "$want" "$tmp" || {
        echo "FAIL: no '$want':" >&2
        cat "$tmp" >&2
        exit 1
    }
}

# A path with a space is still scanned, by the file walk rule and by the line rules.
mkdir -p "$work/a dir"
cat -- "$F/l1/l1.c" >"$work/a dir/my view.c"
refused "L1 $work/a dir/my view.c" sh tools/ci/runtime-overlay-lint.sh "$work" "$WIRE"
printf 'int x = STORAGE_VIEW;\n' >"$work/a dir/my view.c"
refused "L3 $work/a dir/my view.c" sh tools/ci/runtime-overlay-lint.sh "$work" "$WIRE"

# The tracked scan of a throwaway repository.
repo=$work/repo
mkdir -p "$repo/tools/ci" "$repo/code/game"
cat tools/ci/runtime-overlay-lint.sh >"$repo/tools/ci/runtime-overlay-lint.sh"
git -C "$repo" init -q
printf '# none\n' >"$repo/tools/ci/wire_records.txt"
printf 'int a;\n' >"$repo/code/game/a.c"
cat -- "$F/l1/l1.c" >"$repo/code/game/vué.c"
git -C "$repo" add -A
refused "L1 code/game/vué.c" sh "$repo/tools/ci/runtime-overlay-lint.sh"
# A tracked file that is deleted or renamed away does not stop the scan of the files after it.
rm -- "$repo/code/game/a.c"
refused "L1 code/game/vué.c" sh "$repo/tools/ci/runtime-overlay-lint.sh"
# A wire record that names no file of the scan is refused, not skipped.
printf 'Lost code/gmae/lost.h\n' >"$repo/tools/ci/wire_records.txt"
refused "wire record Lost" sh "$repo/tools/ci/runtime-overlay-lint.sh"
echo "test_runtime_overlay_lint: ok"
