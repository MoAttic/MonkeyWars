#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Fail when code/game narrows a native pointer through a 32-bit integer cast such as ((s32)((uintptr_t)(p))) or
# (u32)(uintptr_t)p. A 64-bit pointer truncated to 32 bits points at garbage when widened again.
# Usage: sh tools/test_pointer_truncation.sh [SOURCE_ROOT]
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SOURCE=${1:-$ROOT}
PATTERN='\((s32|u32)\)[[:space:]]*\(*[[:space:]]*\(uintptr_t\)'

# The pattern must catch the known bad shapes and pass the clean ones before the tree is trusted.
for bad in '((s32)((uintptr_t)(p)))' '(u32)(uintptr_t)p' '(s32) (uintptr_t) p'; do
    printf '%s\n' "$bad" | grep -Eq "$PATTERN" || { echo "pointer truncation lint: pattern misses: $bad" >&2; exit 2; }
done
for good in '((s64)((uintptr_t)(p)))' '(uintptr_t)(p)' '(s32)(size)'; do
    if printf '%s\n' "$good" | grep -Eq "$PATTERN"; then
        echo "pointer truncation lint: pattern flags clean code: $good" >&2
        exit 2
    fi
done

status=0
for dir in "$SOURCE/code/game/src" "$SOURCE/code/game/include"; do
    [ -d "$dir" ] || { echo "pointer truncation lint: missing $dir" >&2; exit 2; }
    if grep -rnE --include='*.c' --include='*.h' --include='*.H' "$PATTERN" "$dir"; then
        status=1
    fi
done
if [ "$status" -ne 0 ]; then
    echo "pointer truncation lint: native pointers must stay pointers, never (s32)/(u32) through uintptr_t" >&2
fi
exit "$status"
