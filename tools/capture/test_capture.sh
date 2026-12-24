#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The scene list of capture.sh: every weapon at original (1) and low (2) detail, one row a name, patterns and refusals.
# Records nothing.
set -eu
CAPTURE=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)/capture.sh
fail() { echo "FAIL: $*" >&2; exit 1; }

sh -n "$CAPTURE"
all=$(sh "$CAPTURE" list)
[ "$(printf '%s\n' "$all" | sort | uniq -d | wc -l)" -eq 0 ] || fail "a scene name is listed twice"
for models in 1 2; do
    [ "$(sh "$CAPTURE" list "weapon_m${models}_*" | wc -l)" -eq 22 ] || fail "detail level $models has not 22 weapons"
    printf '%s\n' "$all" | grep -qx "weapon_m${models}_21_sentry_turret" || fail "weapon 21 is missing at level $models"
done
[ "$(sh "$CAPTURE" list 'flyover_*' 'flyover_map08*' | wc -l)" -eq 4 ] || fail "two patterns list a scene once"
if sh "$CAPTURE" list no_such_scene 2>/dev/null; then fail "an unknown scene is accepted"; fi
if MW_OUT='' sh "$CAPTURE" record 2>/dev/null; then fail "a recording without an output folder starts"; fi
if MW_OUT=/nonexistent MW_EXE=/nonexistent sh "$CAPTURE" record 2>/dev/null; then fail "a recording without a game starts"; fi
echo "capture scenes: ok"
