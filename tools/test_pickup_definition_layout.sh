#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Pin the mixed-width pickup rows and their cartridge table extents.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
GAME="$ROOT/code/game"
HEADER="$GAME/include/COMMON/PICKUP_DEFINITIONS.H"
[ -f "$HEADER" ] || { echo "missing $HEADER" >&2; exit 1; }

check_row() {
    row=$1
    halves=$2
    trailing=$3
    got=$(awk -v r="struct Pickup${row}Row" '
        index($0, r " {") { in_s = 1; sub(/^.*\{/, "") }
        in_s {
            if (index($0, "}")) { sub(/\}.*$/, ""); buf = buf " " $0; in_s = 0; exit }
            buf = buf " " $0
        }
        END {
            gsub(/[ \t\r\n]+/, " ", buf)
            sub(/^ /, "", buf); sub(/ $/, "", buf)
            print buf
        }
    ' "$HEADER")
    want="unsigned int w0; unsigned short h1[${halves}]; unsigned int ${trailing};"
    if [ "$got" != "$want" ]; then
        echo "Pickup${row}Row mismatch: got [$got], want [$want]" >&2
        exit 1
    fi
}

check_table() {
    kind=$1
    row=$2
    count=$3
    backing=$4
    unit=$5
    want_decl="extern Pickup${row}Row g_pickup${kind}Definitions[${count}];"
    if ! grep -Fq "$want_decl" "$HEADER"; then
        echo "missing declaration in PICKUP_DEFINITIONS.H: $want_decl" >&2
        exit 1
    fi
    cfile="$GAME/src/DATA/COMMON/COMMON/${unit}.c"
    want_def="Pickup${row}Row ${backing}[${count}] = {"
    if ! grep -Fq "$want_def" "$cfile"; then
        echo "missing definition in ${unit}.c: $want_def" >&2
        exit 1
    fi
}

check_row Powerup 8 w2
check_row Weapon  6 w2
check_row Health  4 'w2[3]'
check_row Special 4 w2

check_table Powerup  Powerup 4  g_pickupPowerupDefinitions  G_PICKUPPOWERUPDEFINITIONS
check_table Weapon   Weapon  6  g_pickupWeaponDefinitions   G_PICKUPWEAPONDEFINITIONS
check_table Health   Health  8  g_pickupHealthDefinitions   G_PICKUPHEALTHDEFINITIONS
check_table Single   Weapon  2  g_pickupLifeDefinitionWords PICKUP_DISPATCHHANDLER_DATA
check_table Targeted Special 16 g_targetedPickupDataUsRev1  PICKUP_DATA
check_table Special  Special 3  g_pickupSpecialDefinitions  G_PICKUPSPECIALDEFINITIONS

echo "pickup definition layout: ok"
