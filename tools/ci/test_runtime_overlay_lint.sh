#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Unit tests for tools/ci/runtime-overlay-lint.sh: the clean fixture passes, each bad fixture fails on its own rule only.
set -eu
cd "$(dirname "$0")/../.."
F=tests/runtime_overlay_lint
WIRE=$F/wire_records.txt
tmp=$(mktemp)
trap 'rm -f -- "$tmp"' EXIT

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
echo "test_runtime_overlay_lint: ok"
