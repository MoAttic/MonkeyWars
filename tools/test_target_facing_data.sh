#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# One name, one type at 800CF230-800CF2B7 (us-rev1, ROM 0xCFE30): compile the
# real definitions and verify object bytes, pins, and declarations match the cartridge.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SOURCE="$ROOT"
WORK=""
CC="${CC:-clang}"

while [ $# -gt 0 ]; do
    case "$1" in
        --work) WORK="$2"; shift 2 ;;
        --source) SOURCE="$2"; shift 2 ;;
        --compiler) CC="$2"; shift 2 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done
[ -n "$WORK" ] || WORK=$(mktemp -d "${TMPDIR:-/tmp}/target-facing.XXXXXX")
mkdir -p "$WORK"
GAME="$SOURCE/code/game"

UNIT="$GAME/src/AI/PLAYERAI/OPTIONENABLED/PLAYERAI_INITIALIZEPLAYERHEALTH_DATA.c"
if grep -Fq 'PlayerWeightedAnimationData g_playerTargetFacingEaseRate' "$UNIT"; then
    echo "legacy combined struct g_playerTargetFacingEaseRate found" >&2; exit 1
fi

grep -Fq 'extern float g_playerTargetFacingEaseRate;' \
    "$GAME/include/DATA/WEAPON_CALLBACKS/PLAYERAI_INITIALIZEPLAYERHEALTH.H" || { echo "missing header decl" >&2; exit 1; }
grep -Fq 'extern float g_playerReactionReserveApproachRate;' \
    "$GAME/include/COMMON/RUNTIME_DECLARATIONS.H" || { echo "missing runtime decl" >&2; exit 1; }
grep -Fq 'extern char g_weaponFireStateCallbackTable[];' \
    "$GAME/include/COMMON/RUNTIME_DECLARATIONS.H" || { echo "missing table decl" >&2; exit 1; }
grep -Fq 'f32 Graphu64_ApproachValue(f32, f32, f32);' \
    "$GAME/src/AI/PLAYER/PLAYER_DRAWTINTEDPLAYER_DATA.c" || { echo "missing ApproachValue decl" >&2; exit 1; }

# Extract the VERSION_US_REV1 block at 800CF230.CPP.
BLOCK="$WORK/block.inc"
awk '
/\/\* 800CF230\.CPP \*\// { mark = 1; next }
mark && /^#if defined\(VERSION_US_REV1\)/ { on = 1; mark = 0; next }
on && /^#endif/ { on = 0; exit }
on { print }
' "$UNIT" > "$BLOCK"

# Check symbol_addrs.txt pins and single typed definition per object.
awk -v syms="$GAME/versions/us-rev1/symbol_addrs.txt" -v blk="$BLOCK" '
function hex2dec(h,    i, c, v, n) {
    sub(/^0[xX]/, "", h); v = 0; h = tolower(h); n = length(h)
    for (i = 1; i <= n; i++) v = v * 16 + index("0123456789abcdef", substr(h, i, 1)) - 1
    return v
}
BEGIN {
    while ((getline line < syms) > 0) {
        if (match(line, /^[A-Za-z0-9_]+ = 0x[0-9A-Fa-f]+; \/\/ rom:0x[0-9A-Fa-f]+$/)) {
            split(line, p, /[ \t]+/)
            nm = p[1]
            ra = p[3]; sub(/;$/, "", ra)
            ro = p[5]; sub(/^rom:/, "", ro)
            pin_ram[nm] = hex2dec(ra)
            pin_rom[nm] = hex2dec(ro)
        }
    }
    close(syms)
    nblk = 0
    while ((getline line < blk) > 0) blines[++nblk] = line
    close(blk)

    split("g_playerTargetFacingEaseRate|float|0\n" \
          "g_playerReactionReserveApproachRate|float|4\n" \
          "g_playerWeightedAnimationChoices|struct PlayerWeightedAnimationData|8\n" \
          "g_weaponHandMirrorX|int|80\n" \
          "g_weaponHandMirrorY|int|84\n" \
          "g_weaponHandMirrorZ|int|88\n" \
          "g_PlayeraiInitializeplayerhealthUnreadFloats|float|92\n" \
          "g_weaponFireStateCallbackTable|char|104", objs, "\n")
    base_ram = hex2dec("800CF230")
    base_rom = hex2dec("CFE30")
    for (i = 1; i <= 8; i++) {
        split(objs[i], f, "|")
        nm = f[1]; kd = f[2]; off = f[3] + 0
        if (pin_ram[nm] != base_ram + off || pin_rom[nm] != base_rom + off) {
            print nm " pinned off cartridge place" > "/dev/stderr"; exit 1
        }
        hits = 0
        for (j = 1; j <= nblk; j++) {
            if (blines[j] ~ ("^" kd " " nm "([^A-Za-z0-9_]|$)") && blines[j] ~ /=/) hits++
        }
        if (hits != 1) {
            print nm " must be defined once as " kd " (got " hits ")" > "/dev/stderr"; exit 1
        }
    }
}
'

SRC="$WORK/target_facing_data.c"
{
    printf '#include <stdio.h>\n'
    cat "$BLOCK"
    cat <<'EOF'
static void dump(const char *name, const void *object, unsigned size) {
    const unsigned char *bytes = (const unsigned char *)object;
    unsigned i;
    printf("%s ", name);
    for (i = 0; i < size; i++) printf("%02x", bytes[i]);
    printf("\n");
}
int main(void) {
    dump("g_playerTargetFacingEaseRate", &g_playerTargetFacingEaseRate, sizeof(g_playerTargetFacingEaseRate));
    dump("g_playerReactionReserveApproachRate", &g_playerReactionReserveApproachRate, sizeof(g_playerReactionReserveApproachRate));
    dump("g_playerWeightedAnimationChoices", &g_playerWeightedAnimationChoices, sizeof(g_playerWeightedAnimationChoices));
    dump("g_weaponHandMirrorX", &g_weaponHandMirrorX, sizeof(g_weaponHandMirrorX));
    dump("g_weaponHandMirrorY", &g_weaponHandMirrorY, sizeof(g_weaponHandMirrorY));
    dump("g_weaponHandMirrorZ", &g_weaponHandMirrorZ, sizeof(g_weaponHandMirrorZ));
    dump("g_PlayeraiInitializeplayerhealthUnreadFloats", &g_PlayeraiInitializeplayerhealthUnreadFloats, sizeof(g_PlayeraiInitializeplayerhealthUnreadFloats));
    dump("g_weaponFireStateCallbackTable", &g_weaponFireStateCallbackTable, sizeof(g_weaponFireStateCallbackTable));
    return 0;
}
EOF
} > "$SRC"

EXE="$WORK/target_facing_data"
"$CC" -m32 -Wall -Werror "$SRC" -o "$EXE"
"$EXE" | awk '
function rev_chunks(hex, w,    out, i, n) {
    n = length(hex); out = ""
    for (i = 1; i <= n; i += w * 2) {
        c = substr(hex, i, w * 2)
        r = ""
        for (j = length(c) - 1; j >= 1; j -= 2) r = r substr(c, j, 2)
        out = out r
    }
    return out
}
BEGIN {
    cart = "3eb33333" "3bcccccd" \
           "ffffffff" "ffff0000" "3f800000" \
           "4ef2000a" "4efc000a" "4f06000a" "4f10000a" "ffff0000" \
           "5046000a" "5047000a" "5048000a" "5049000a" "ffff0000" \
           "501e000a" "5028000a" "5032000a" "503c000a" "ffff0000" \
           "00000000" "00000000" "00000000" \
           "00000000" "00000000" "c0400000" \
           "0000000000000000000000000000000000000000000000000000000000000000"
    exp_h["g_playerTargetFacingEaseRate"] = rev_chunks(substr(cart, 1, 8), 4)
    exp_h["g_playerReactionReserveApproachRate"] = rev_chunks(substr(cart, 9, 8), 4)
    exp_h["g_playerWeightedAnimationChoices"] = rev_chunks(substr(cart, 17, 16), 2) rev_chunks(substr(cart, 33, 8), 4) rev_chunks(substr(cart, 41, 120), 2)
    exp_h["g_weaponHandMirrorX"] = rev_chunks(substr(cart, 161, 8), 4)
    exp_h["g_weaponHandMirrorY"] = rev_chunks(substr(cart, 169, 8), 4)
    exp_h["g_weaponHandMirrorZ"] = rev_chunks(substr(cart, 177, 8), 4)
    exp_h["g_PlayeraiInitializeplayerhealthUnreadFloats"] = rev_chunks(substr(cart, 185, 24), 4)
    exp_h["g_weaponFireStateCallbackTable"] = substr(cart, 209, 64)
}
{
    got[$1] = tolower($2)
    cnt++
}
END {
    if (cnt != 8) { print "expected 8 objects, got " cnt > "/dev/stderr"; exit 1 }
    for (k in exp_h) {
        if (got[k] != exp_h[k]) {
            print "object bytes differ for " k ": got=" got[k] " want=" exp_h[k] > "/dev/stderr"
            exit 1
        }
    }
    print "target_facing_data: 8 objects match the cartridge bytes"
}
'
