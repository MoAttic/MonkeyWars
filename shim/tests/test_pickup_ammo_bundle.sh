#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify Pickup_ApplyAmmoBundle and its 4 in-range libultra-address functions are pinned and declared game code in manifest.json.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd -P)
UNIT="$ROOT/code/game/src/PICKUP/PICKUP_APPLYAMMOBUNDLE.c"
PINS="$ROOT/code/game/versions/us-rev1/symbol_addrs.txt"
MANIFEST="$ROOT/code/sys/n64/manifest.json"

# 1. Verify pinned addresses in symbol_addrs.txt.
for pair in \
    "Pickup_ApplyAmmoBundle:0x802ADFA0" \
    "Pickup_FindBonusEntry:0x802AE0A0" \
    "Pickup_ShowFeedback:0x802AE0D4" \
    "Pickup_ToggleEffectAndFlash:0x802AE1A4" \
    "Pickup_HandleItemUpdate:0x802AE254"; do
    fn=${pair%%:*}
    addr=${pair#*:}
    grep -Eiq "^[[:space:]]*${fn}[[:space:]]*=[[:space:]]*${addr}[[:space:]]*;.*type:func" "$PINS" || {
        echo "FAIL: $fn not pinned at $addr in symbol_addrs.txt" >&2
        exit 1
    }
    grep -Eq "^[A-Za-z_][A-Za-z0-9_ \*]*[[:space:]\*]${fn}[[:space:]]*\(" "$UNIT" || {
        echo "FAIL: $fn not defined in PICKUP_APPLYAMMOBUNDLE.c" >&2
        exit 1
    }
done

# 2. Verify all 4 in-range functions (0x802AE000+) are listed in manifest.json game_in_sdk_range.
for fn in Pickup_FindBonusEntry Pickup_ShowFeedback Pickup_ToggleEffectAndFlash Pickup_HandleItemUpdate; do
    jq -e --arg fn "$fn" '(.game_in_sdk_range // {}) | has($fn)' "$MANIFEST" >/dev/null || {
        echo "FAIL: $fn missing from manifest.json game_in_sdk_range" >&2
        exit 1
    }
done

echo "test_pickup_ammo_bundle: ok"
