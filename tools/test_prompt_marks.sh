#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify prompt-mark rules and rendering via the native gen_prompt_marks tool
# and confirm code/ui/n64c_prompt_marks_table.c lists carts ending in NULL.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
TOOL="${1:-}"

if [ -n "$TOOL" ] && [ -x "$TOOL" ]; then
    "$TOOL" --self-test
else
    TMP=$(mktemp -d "${TMPDIR:-/tmp}/prompt-marks.XXXXXX")
    trap 'rm -rf "$TMP"' EXIT
    "${CC:-cc}" -std=c11 -Wall -Wextra -Werror "$ROOT/tools/gen_prompt_marks.c" -o "$TMP/gen_prompt_marks"
    "$TMP/gen_prompt_marks" --self-test
fi

TABLE="$ROOT/code/ui/n64c_prompt_marks_table.c"
grep -Fq '{"us-rev1", ' "$TABLE" || { echo "missing us-rev1 in $TABLE" >&2; exit 1; }
grep -Fq '{NULL, NULL, 0}' "$TABLE" || { echo "missing NULL sentinel in $TABLE" >&2; exit 1; }

echo "prompt marks ok"
