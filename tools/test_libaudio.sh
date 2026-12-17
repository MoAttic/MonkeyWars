#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify the decomp audio library (code/game/src/LIBAUDIO) contracts against
# code/sys/n64/manifest.json, shim/boot/shim-bindings.txt, and us-rev1 pins.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
GAME="$ROOT/code/game"
LIB="$GAME/src/LIBAUDIO"
N64="$ROOT/code/sys/n64"
MANIFEST="$N64/manifest.json"

TMP=$(mktemp -d "${TMPDIR:-/tmp}/test-libaudio.XXXXXX")
trap 'rm -rf "$TMP"' EXIT

# 1. Exact 46 imported units, no INCLUDE_ASM(, only include LIBAUDIO/libaudio.h.
find "$LIB" -type f | sort > "$TMP/units.txt"
unit_count=$(wc -l < "$TMP/units.txt" | tr -d ' ')
[ "$unit_count" -eq 46 ] || { echo "expected 46 LIBAUDIO units, got $unit_count" >&2; exit 1; }

while IFS= read -r f; do
    if grep -Fq 'INCLUDE_ASM(' "$f"; then
        echo "INCLUDE_ASM found in $f" >&2; exit 1
    fi
    incs=$(awk '/^[ \t]*#[ \t]*include[ \t]*[<"]([^>"]+)/ {
        s = $0; sub(/^[ \t]*#[ \t]*include[ \t]*[<"]/, "", s); sub(/[>"].*$/, "", s)
        if (s != "PORT/STORAGE_VIEW.H") print s
    }' "$f")
    if [ "$incs" != "LIBAUDIO/libaudio.h" ]; then
        echo "unexpected includes in $f: $incs" >&2; exit 1
    fi
done < "$TMP/units.txt"

# Extract column-0 function definitions across all 46 units (matching policy.functions).
awk '
function is_kw(w) {
    return (w=="if"||w=="for"||w=="while"||w=="switch"||w=="return"||w=="sizeof"||w=="else"||w=="do"||w=="case"||w=="typedef"||w=="struct"||w=="union"||w=="enum"||w=="default")
}
function flush_buf(    s, fn) {
    s = buf
    if (s ~ /^[ \t]*(extern|typedef)([^A-Za-z0-9_]|$)/) return
    if (s ~ /=/) return
    if (s ~ /\([^;{}]*\)[ \t\r\n]*\{/) {
        sub(/\([^;{}]*\)[ \t\r\n]*\{.*$/, "", s)
        gsub(/[ \t\r\n]+$/, "", s)
        if (match(s, /[A-Za-z_][A-Za-z0-9_]*$/)) {
            fn = substr(s, RSTART, RLENGTH)
            if (!is_kw(fn)) print fn
        }
    }
}
function strip_comments(line,    out, p1, p2) {
    out = ""
    while (length(line) > 0) {
        if (in_comment) {
            p2 = index(line, "*/")
            if (p2 == 0) return out
            in_comment = 0
            line = substr(line, p2 + 2)
        } else {
            p1 = index(line, "/*")
            p2 = index(line, "//")
            if (p2 > 0 && (p1 == 0 || p2 < p1)) {
                return out substr(line, 1, p2 - 1)
            }
            if (p1 == 0) return out line
            out = out substr(line, 1, p1 - 1)
            in_comment = 1
            line = substr(line, p1 + 2)
        }
    }
    return out
}
BEGIN { buf = ""; collecting = 0; in_comment = 0 }
FNR == 1 { buf = ""; collecting = 0; in_comment = 0 }
{
    line = strip_comments($0)
    if (line ~ /^[ \t]*#/) next
    if (line ~ /^[A-Za-z_]/) {
        collecting = 1
        buf = line
    } else if (collecting) {
        if (line ~ /^[ \t]*\}/) { collecting = 0; buf = ""; next }
        buf = buf " " line
    } else {
        next
    }
    if (buf ~ /\{/) {
        sub(/\{.*/, "{", buf)
        flush_buf()
        collecting = 0; buf = ""
    } else if (buf ~ /;/) {
        collecting = 0; buf = ""
    }
}
' $(cat "$TMP/units.txt") | sort -u > "$TMP/lib_funcs.txt"

# 2. manifest.sdk_library.functions equals library_functions, evidence non-empty.
jq -r '.sdk_library.functions[]' "$MANIFEST" | sort -u > "$TMP/manifest_funcs.txt"
if ! diff -u "$TMP/manifest_funcs.txt" "$TMP/lib_funcs.txt"; then
    echo "manifest sdk_library.functions != LIBAUDIO functions" >&2
    exit 1
fi
jq -e '(.sdk_library.evidence | gsub("^\\s+|\\s+$"; "") | length) > 0' "$MANIFEST" >/dev/null

# 3. Every bound entry point is a library function.
for fn in alHeapInit alHeapDBAlloc alUnlink alLink alInit alClose alAudioFrame \
          alSndpNew alSndpAllocate alSndpDeallocate alSndpSetSound alSndpGetState \
          alSndpPlay alSndpSetFXMix alSndpSetVol alSndpSetPriority alSndpStop \
          alSndpSetPan alSndpSetPitch alCSPNew alCSeqNew alCSPSetSeq alCSPSetBank \
          alCSPSetChlFXMix alCSPPlay alCSPStop alCSPSetVol alCSPGetState; do
    grep -Fxq "$fn" "$TMP/lib_funcs.txt" || { echo "missing entry point $fn" >&2; exit 1; }
done

# 4. No shim-bindings.txt row or manifest.bindings entry claims a library function.
awk '
NR == FNR { lib[$1] = 1; next }
/^[ \t]*#/ || NF < 2 { next }
($1 in lib) || ($2 in lib) { print "shim-bindings claims library fn: " $0 > "/dev/stderr"; exit 1 }
' "$TMP/lib_funcs.txt" "$ROOT/shim/boot/shim-bindings.txt"

jq -r '.bindings | keys[]' "$MANIFEST" | awk '
NR == FNR { lib[$1] = 1; next }
($1 in lib) { print "manifest.bindings claims library fn: " $1 > "/dev/stderr"; exit 1 }
' "$TMP/lib_funcs.txt" -

# 5. Function-address names (*_Address, addrLow_*) are pinned KUSEG aliases matching KSEG0 pins.
cat "$GAME/versions/us-rev1/symbol_addrs.txt" "$GAME/versions/us-rev1/aliases.txt" > "$TMP/pins.txt"
awk '
function hex2dec(h,    i, c, v, n) {
    v = 0; h = tolower(h); n = length(h)
    for (i = 1; i <= n; i++) {
        c = substr(h, i, 1)
        v = v * 16 + index("0123456789abcdef", c) - 1
    }
    return v
}
NR == FNR {
    if (match($0, /^[ \t]*[A-Za-z0-9_]+[ \t]*=[ \t]*0x[0-9A-Fa-f]+;/)) {
        nm = $0; sub(/^[ \t]*/, "", nm); sub(/[ \t]*=.*$/, "", nm)
        hx = $0; sub(/^.*=[ \t]*0x/, "", hx); sub(/;.*$/, "", hx)
        if (!(nm in pins)) pins[nm] = hex2dec(hx)
    }
    next
}
{
    s = $0
    gsub(/LIBAUDIO_HIDE_[A-Za-z0-9_]*/, "", s)
    t = s
    while (match(t, /(^|[^A-Za-z0-9_])[A-Za-z0-9_]+_Address([^A-Za-z0-9_]|$)/)) {
        m = substr(t, RSTART, RLENGTH)
        gsub(/^[^A-Za-z0-9_]|[^A-Za-z0-9_]$/, "", m)
        base = m; sub(/_Address$/, "", base)
        names[m] = base
        t = substr(t, RSTART + RLENGTH - 1)
    }
    t = s
    while (match(t, /(^|[^A-Za-z0-9_])addrLow_[A-Za-z0-9_]+/)) {
        m = substr(t, RSTART, RLENGTH)
        gsub(/^[^A-Za-z0-9_]/, "", m)
        base = m; sub(/^addrLow_/, "", base)
        names[m] = base
        t = substr(t, RSTART + RLENGTH)
    }
}
END {
    if (!("alAdpcmPull_Address" in names)) { print "missing alAdpcmPull_Address" > "/dev/stderr"; exit 1 }
    if (!("addrLow_Device_EnableTriggerActor" in names)) { print "missing addrLow_Device_EnableTriggerActor" > "/dev/stderr"; exit 1 }
    for (pin in names) {
        if (!(pin in pins)) { print "unpinned function-address name: " pin > "/dev/stderr"; exit 1 }
        alias = pins[pin]
        if (alias < 65536 || alias >= 134217728) {
            print "pin not KUSEG: " pin " = " alias > "/dev/stderr"; exit 1
        }
        base = names[pin]
        if (base in pins) {
            if (alias + 2147483648 != pins[base]) {
                print "KUSEG/KSEG0 mismatch for " pin " vs " base > "/dev/stderr"; exit 1
            }
        }
    }
    if (pins["g_audioGlobals"] != hex2dec("800D80A0")) {
        print "g_audioGlobals pin mismatch" > "/dev/stderr"; exit 1
    }
}
' "$TMP/pins.txt" $(cat "$TMP/units.txt")

# 6. Bus constructors store maxSources before sources as the ROM does.
for fn in alMainBusNew alAuxBusNew; do
    awk -v fn="$fn" '
    index($0, "void " fn "(") { in_fn = 1 }
    in_fn {
        buf = buf "\n" $0
        if (index($0, "}")) { in_fn = 0; exit }
    }
    END {
        if (index(buf, "(void *busFilter, void *sources, s32 maxSources)") == 0) {
            print fn ": wrong signature" > "/dev/stderr"; exit 1
        }
        p1 = index(buf, "->maxSources = maxSources")
        p2 = index(buf, "->sources = (ALFilter_s14 **)sources")
        if (!(p1 > 0 && p2 > 0 && p1 < p2)) {
            print fn ": maxSources must be stored before sources" > "/dev/stderr"; exit 1
        }
    }
    ' "$LIB/audio/drvrnew.c"
done

# 7. Filter coefficients alignment and g_audioGlobals declaration in libaudio.h.
LIBH="$GAME/include/LIBAUDIO/libaudio.h"
grep -Fq 'union{ s16 taps[16]; s64 alignment; } __attribute__((aligned(8))) coefficients;' "$LIBH" || {
    echo "missing aligned(8) coefficients union in libaudio.h" >&2; exit 1
}
grep -Fq '__builtin_offsetof(AudioLowPassFilter, coefficients) == 8 && sizeof(AudioLowPassFilter) == 48' "$LIBH" || {
    echo "missing AudioLowPassFilter layout assertion in libaudio.h" >&2; exit 1
}
grep -Fq 'extern N64cGuestPtr g_audioGlobals;' "$LIBH" &&
grep -Fq '#define g_audioGlobals STORAGE_VIEW(g_audioGlobals, ALGlobals*)' "$LIBH" || {
    echo "missing g_audioGlobals declaration in libaudio.h" >&2; exit 1
}

# 8. Song MIDI headers: 9 cue_song_header_k rows, each paired with cue_song_midi_header_k at rom + 8, 68 bytes swap32.
jq -e '
  (.resources | map({(.name): .}) | add) as $r |
  ($r | keys | map(select(startswith("cue_song_header_")))) as $heads |
  ($heads | length == 9) and
  ($heads | all(
    . as $h |
    ($h | split("_") | last) as $k |
    $r["cue_song_midi_header_" + $k] as $m |
    $m != null and
    $m.bytes == 68 and
    $m.kind == "swap32"
  ))
' "$MANIFEST" >/dev/null

# Also check rom offset arithmetic: midi.rom == header.rom + 8
jq -r '
  (.resources | map({(.name): .}) | add) as $r |
  ($r | keys | map(select(startswith("cue_song_header_"))))[] |
  . as $h | ($h | split("_") | last) as $k |
  "\($h) \($r[$h].rom) \($r["cue_song_midi_header_" + $k].rom)"
' "$MANIFEST" | awk '
function hex2dec(h,    i, c, v, n) {
    sub(/^0[xX]/, "", h); v = 0; h = tolower(h); n = length(h)
    for (i = 1; i <= n; i++) v = v * 16 + index("0123456789abcdef", substr(h, i, 1)) - 1
    return v
}
{
    if (hex2dec($3) != hex2dec($2) + 8) {
        print "song midi header offset mismatch: " $0 > "/dev/stderr"; exit 1
    }
}
'

echo "libaudio: ok"
