#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Check port build pins, blob facts, cart profiles, and Windows address-space guards.
set -eu

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd -P)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd -P)
GAME="$ROOT/code/game"
MANIFEST="$ROOT/code/sys/n64/manifest.json"
BOOT="$ROOT/shim/boot/game_main.c"
WIN32="$ROOT/shim/os/os_win32.c"

# 1. Owned blob facts exist and name resource.intelligence at 0x5f8720..0x5f8f28 (rnc1).
[ -f "$GAME/blobs.toml" ]
grep -Fq '[blob."resource.intelligence"]' "$GAME/blobs.toml"
grep -Fq '0x5f8720' "$GAME/blobs.toml"
grep -Fq '0x5f8f28' "$GAME/blobs.toml"

# 2. Every dump in manifest.json has a profile row in shim/boot/game_main.c, and no strcmp on dump ids.
manifest_ids=$(jq -r '.dumps[].id' "$MANIFEST" | LC_ALL=C sort)
boot_ids=$(grep -Eo '\{\.id="[a-z0-9-]+",\.label=' "$BOOT" | sed 's/{\.id="//;s/",\.label=//' | LC_ALL=C sort)
[ "$manifest_ids" = "$boot_ids" ] || {
    echo "FAIL: dump ids in manifest.json and game_main.c differ" >&2
    exit 1
}
if grep -Eq 'strcmp\([^;]*"(us-rev1|us|eu|eu-x|de)"' "$BOOT"; then
    echo "FAIL: game_main.c branches on a dump id string" >&2
    exit 1
fi

# 3. Windows launcher stops on failed reservation rather than continuing half-reserved.
! grep -Fq 'osMapTLB may fail' "$WIN32"
! grep -Fq 'reserving in this process' "$WIN32"
stops=$(grep -Ec 'address_space_stop\("|address_space_stop\(why\)' "$WIN32")
[ "$stops" -eq 4 ] || { echo "FAIL: expected 4 address_space_stop calls in os_win32.c, got $stops" >&2; exit 1; }

echo "test_boot_pins: ok"
