#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Element 0 of every cue container in cue_sound_records is the voice gain range
# Channel_InitializeVoiceMix reads as bytes (lbu 0 = min, lbu 1 = max).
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
[ -f "$MANIFEST" ] || { echo "missing $MANIFEST" >&2; exit 1; }

# Extract cue_sound_records tag and layouts via jq.
SPEC=$(jq -r '
  (.resources[] | select(.name == "cue_sound_records")) as $r |
  "TAG \($r.tag.offset) \($r.tag.width)",
  ($r.layouts | to_entries[] | "LAYOUT \(.key) \(.value)")
' "$MANIFEST")

[ -n "$SPEC" ] || { echo "cue_sound_records not found in manifest" >&2; exit 1; }

printf '%s\n' "$SPEC" | awk '
function rev_bytes(hex,    out, i, n) {
    n = length(hex)
    out = ""
    for (i = n - 1; i >= 1; i -= 2) out = out substr(hex, i, 2)
    return out
}
function hex2dec(h,    i, c, v, n) {
    v = 0
    h = tolower(h)
    n = length(h)
    for (i = 1; i <= n; i++) {
        c = substr(h, i, 1)
        v = v * 16 + index("0123456789abcdef", c) - 1
    }
    return v
}
function be_u32(hex, byte_off) {
    return hex2dec(substr(hex, byte_off * 2 + 1, 8))
}
function le_u32(hex, byte_off) {
    return hex2dec(rev_bytes(substr(hex, byte_off * 2 + 1, 8)))
}
function byte_at(hex, byte_off) {
    return hex2dec(substr(hex, byte_off * 2 + 1, 2))
}
function expand_widths(spec, out_arr,    n, i, toks, tok, cnt, w, j, m) {
    n = split(spec, toks, /[ \t]+/)
    m = 0
    for (i = 1; i <= n; i++) {
        tok = toks[i]
        if (tok == "") continue
        if (index(tok, "*") > 0) {
            split(tok, parts, "*")
            w = parts[1] + 0
            cnt = parts[2] + 0
            if (w != 1 && w != 2 && w != 4 && w != 8) { print "bad width " tok > "/dev/stderr"; exit 1 }
            for (j = 1; j <= cnt; j++) out_arr[++m] = w
        } else {
            w = tok + 0
            if (w != 1 && w != 2 && w != 4 && w != 8) { print "bad width " tok > "/dev/stderr"; exit 1 }
            out_arr[++m] = w
        }
    }
    return m
}
function convert_hex(hex,    out, at, total, key, n, w, i, chunk) {
    total = length(hex) / 2
    out = ""
    at = 0
    while (at < total) {
        key = "" be_u32(hex, at + tag_off)
        if (!(key in layout_spec)) {
            print "missing layout for tag " key > "/dev/stderr"
            exit 1
        }
        n = expand_widths(layout_spec[key], w)
        for (i = 1; i <= n; i++) {
            chunk = substr(hex, at * 2 + 1, w[i] * 2)
            out = out rev_bytes(chunk)
            at += w[i]
        }
    }
    return out
}
function gain_draws(lo_b, hi_b,    lo, hi) {
    # 0x3c23d70a = 0.009999999776482582f; 100 * 0.01f = 1.0f (identity)
    if (lo_b == 100 && hi_b == 100) return 0
    return (lo_b != 100) && (hi_b != lo_b)
}
$1 == "TAG" { tag_off = $2 + 0; tag_w = $3 + 0; next }
$1 == "LAYOUT" {
    key = $2
    spec = $0
    sub(/^LAYOUT [^ ]+ /, "", spec)
    layout_spec[key] = spec
    layout_keys[++nkeys] = key
    next
}
END {
    if (nkeys < 1) { print "no layouts" > "/dev/stderr"; exit 1 }
    for (k = 1; k <= nkeys; k++) {
        key = layout_keys[k]
        nw = expand_widths(layout_spec[key], w)
        sum = 0
        found10 = 0; found11 = 0; found_tag = 0
        for (i = 1; i <= nw; i++) {
            starts[i] = sum
            if (sum == 16 && w[i] == 1) found10 = 1
            if (sum == 17 && w[i] == 1) found11 = 1
            if (sum == tag_off && w[i] == tag_w) found_tag = 1
            sum += w[i]
        }
        if (!(nw >= 4 && w[1]==4 && w[2]==4 && w[3]==4 && w[4]==4)) {
            print "layout " key ": first 4 fields must be 4-byte words" > "/dev/stderr"; exit 1
        }
        if (!found10 || !found11) {
            print "layout " key ": gain range at 0x10..0x11 must be 1-byte fields" > "/dev/stderr"; exit 1
        }
        if (!found_tag) {
            print "layout " key ": tag offset/width mismatch" > "/dev/stderr"; exit 1
        }
        # Probe: byte values 0..sum-1 with big-endian tag at tag_off
        probe = ""
        for (b = 0; b < sum; b++) probe = probe sprintf("%02x", b % 256)
        tag_hex = sprintf("%08x", key + 0)
        probe = substr(probe, 1, tag_off * 2) tag_hex substr(probe, (tag_off + 4) * 2 + 1)
        out = convert_hex(probe)
        for (i = 1; i <= nw; i++) {
            if (w[i] == 1) {
                if (byte_at(out, starts[i]) != byte_at(probe, starts[i])) {
                    print "byte field moved in layout " key " at " starts[i] > "/dev/stderr"
                    exit 1
                }
            }
        }
    }

    # Regression slices: ROM 0x5079B0 (cue 223, sound 6305) and ROM 0x504888 (entry 0).
    s[1] = "0000000200000010000000180000003864640085000000000000001800000001011b000050644000ffffffffffff00f9fb50ffe700194200"
    exp_lo[1] = 100; exp_hi[1] = 100; exp_draw[1] = 0
    s[2] = "000000020000001000000018000000385964008500000000000000180000000100030000506400040000ffff000002fefe7e000000004200"
    exp_lo[2] = 89;  exp_hi[2] = 100; exp_draw[2] = 1

    for (i = 1; i <= 2; i++) {
        rom = s[i]
        host = convert_hex(rom)
        sec0 = le_u32(host, 4)
        if (sec0 != 16) { print "section0 != 0x10: " sec0 > "/dev/stderr"; exit 1 }
        g0 = byte_at(host, sec0)
        g1 = byte_at(host, sec0 + 1)
        if (g0 != exp_lo[i] || g1 != exp_hi[i]) {
            print "slice " i ": gain range " g0 "," g1 " != " exp_lo[i] "," exp_hi[i] > "/dev/stderr"
            exit 1
        }
        if (gain_draws(g0, g1) != exp_draw[i]) {
            print "slice " i ": gain_draws mismatch" > "/dev/stderr"; exit 1
        }
        if (le_u32(host, 24) != 24 || le_u32(host, 28) != 1) {
            print "slice " i ": sound info header mismatch" > "/dev/stderr"; exit 1
        }
        if (byte_at(host, 36) != byte_at(rom, 36) || byte_at(host, 37) != byte_at(rom, 37)) {
            print "slice " i ": SoundInfo priority/mode bytes moved" > "/dev/stderr"; exit 1
        }
    }
    # Reversed 64640085 -> 85 00 64 64 -> bytes 0,1 are 0x85, 0x00 -> draws
    if (!gain_draws(133, 0)) {
        print "reversed word regression check failed" > "/dev/stderr"; exit 1
    }
    print "cue gain range: ok"
}
'
