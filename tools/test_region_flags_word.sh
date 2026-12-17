#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Player_UpdateViewAngles must read CROMRegionSet_t m_wFlags2 (0x52) as u16,
# matching the manifest u16 fields at 0x50 and 0x52 and the cartridge lw + andi 0x6000.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SOURCE="$ROOT"
while [ $# -gt 0 ]; do
    case "$1" in
        --source) SOURCE="$2"; shift 2 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done

MANIFEST="$SOURCE/code/sys/n64/manifest.json"
CAM_SRC="$SOURCE/code/game/src/AI/PLAYER_UPDATEPLAYERCAMERA/PLAYER_UPDATEPLAYERCAMERA.c"

FIELDS=$(jq -r '
  (.blob_layouts[] | select(.types | has("CROMRegionSet_t")) | .types.CROMRegionSet_t.fields)
' "$MANIFEST" | head -n 1)
[ -n "$FIELDS" ] || { echo "CROMRegionSet_t not found in manifest" >&2; exit 1; }

# Verify SurfaceView struct and flags2 check in PLAYER_UPDATEPLAYERCAMERA.c
awk '
/typedef struct SurfaceView \{/ { in_s = 1; sub(/^.*\{/, "") }
in_s {
    if (index($0, "} SurfaceView;")) { sub(/\} SurfaceView;.*$/, ""); buf = buf " " $0; in_s = 0 }
    else { buf = buf " " $0 }
}
index($0, "(surface->flags2 & 0x6000) != 0x2000") { saw_check = 1 }
END {
    gsub(/[ \t\r\n]+/, " ", buf)
    sub(/^ /, "", buf); sub(/ $/, "", buf)
    want = "u8 pad0[0x52]; u16 flags2; /* 0x52 m_wFlags2 */"
    if (buf != want) {
        print "SurfaceView mismatch: got [" buf "], want [" want "]" > "/dev/stderr"
        exit 1
    }
    if (!saw_check) {
        print "missing (surface->flags2 & 0x6000) != 0x2000 check" > "/dev/stderr"
        exit 1
    }
}
' "$CAM_SRC"

# Verify CROMRegionSet_t field widths, halfword conversion equivalence, and poll 10280 slice.
awk -v spec="$FIELDS" '
function rev_bytes(hex,    out, i, n) {
    n = length(hex); out = ""
    for (i = n - 1; i >= 1; i -= 2) out = out substr(hex, i, 2)
    return out
}
function hex2dec(h,    i, c, v, n) {
    v = 0; h = tolower(h); n = length(h)
    for (i = 1; i <= n; i++) {
        c = substr(h, i, 1)
        v = v * 16 + index("0123456789abcdef", c) - 1
    }
    return v
}
function bit_and_6000(val,    b13, b14) {
    b13 = int(val / 8192) % 2
    b14 = int(val / 16384) % 2
    return b13 * 8192 + b14 * 16384
}
function convert_rec(be_hex,    out, i, chunk) {
    out = ""
    for (i = 1; i <= nw; i++) {
        chunk = substr(be_hex, starts[i] * 2 + 1, w[i] * 2)
        out = out rev_bytes(chunk)
    }
    return out
}
BEGIN {
    n = split(spec, toks, /[ \t]+/)
    nw = 0
    for (i = 1; i <= n; i++) {
        tok = toks[i]
        if (tok == "") continue
        if (index(tok, "*") > 0) {
            split(tok, p, "*")
            for (j = 1; j <= p[2] + 0; j++) w[++nw] = p[1] + 0
        } else {
            w[++nw] = tok + 0
        }
    }
    sum = 0; ok50 = 0; ok52 = 0
    for (i = 1; i <= nw; i++) {
        starts[i] = sum
        if (sum == 80 && w[i] == 2) ok50 = 1
        if (sum == 82 && w[i] == 2) ok52 = 1
        sum += w[i]
    }
    if (sum != 100) { print "CROMRegionSet_t size " sum " != 100" > "/dev/stderr"; exit 1 }
    if (!ok50 || !ok52) { print "0x50 and 0x52 must be u16 fields" > "/dev/stderr"; exit 1 }

    # Every halfword pair (death, flags2) gives the same result under cartridge lw+andi and host u16 flags2.
    vals[1] = 0; vals[2] = 8192; vals[3] = 10000; vals[4] = 16384; vals[5] = 24576; vals[6] = 65535
    pad50 = ""; for (k = 0; k < 80; k++) pad50 = pad50 "00"
    pad1c = ""; for (k = 0; k < 16; k++) pad1c = pad1c "00"
    for (a = 1; a <= 6; a++) {
        for (b = 1; b <= 6; b++) {
            be = pad50 sprintf("%04x%04x", vals[a], vals[b]) pad1c
            host = convert_rec(be)
            # Cartridge lw at 0x50 has flags2 in its low 16 bits.
            cart_stop = (bit_and_6000(vals[b]) == 8192)
            # Port reads LE u16 at 0x52.
            host_flags2 = hex2dec(rev_bytes(substr(host, 82 * 2 + 1, 4)))
            port_stop = (bit_and_6000(host_flags2) == 8192)
            if (cart_stop != port_stop) {
                print "mismatch for " vals[a] "," vals[b] > "/dev/stderr"; exit 1
            }
        }
    }

    # Regression slice: pp-1p-match poll 10280, record 0 of level pack section 0.
    cart_w = "000002ff 002abe7f 000003e6 000003e6 456ccccc 423e0000 44c00000 423e0000 00000000 3f800000 3f800000 00000000 3f800000 434ccccc 00000000 00000000 42cccccc 40100040 00000000 0096a103 27100000 00000000 00030000 0001057f 00000000"
    port_w = "ff020000 7fbe2a00 000003e6 000003e6 456ccccc 423e0000 44c00000 423e0000 00000000 3f800000 3f800000 00000000 3f800000 434ccccc 00000000 00000000 42cccccc 40100040 00000000 a1030096 00002710 00000000 00000300 7f050100 00000000"
    be_slice = cart_w; gsub(/ /, "", be_slice)
    np = split(port_w, pw, / /)
    host_slice = ""
    for (i = 1; i <= np; i++) host_slice = host_slice rev_bytes(pw[i])

    got_host = convert_rec(be_slice)
    if (got_host != host_slice) {
        print "manifest layout does not give the port record" > "/dev/stderr"; exit 1
    }
    death_h = hex2dec(rev_bytes(substr(host_slice, 80 * 2 + 1, 4)))
    flags_h = hex2dec(rev_bytes(substr(host_slice, 82 * 2 + 1, 4)))
    if (death_h != 10000 || flags_h != 0) {
        print "host halfwords mismatch: " death_h "," flags_h > "/dev/stderr"; exit 1
    }
    if (bit_and_6000(flags_h) == 8192) { print "port should not stop" > "/dev/stderr"; exit 1 }
    if (bit_and_6000(death_h) != 8192) { print "old u32 read regression check failed" > "/dev/stderr"; exit 1 }
    print "region flags word: ok"
}
'
