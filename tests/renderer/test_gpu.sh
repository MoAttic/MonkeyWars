#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Run the tests-only native GPU harness and validate P6 PPM pixel readback.
set -eu

[ "$#" -eq 2 ] || { echo "usage: test_gpu.sh TEST_GPU_BIN OUT_DIR" >&2; exit 2; }
EXE=$1
OUT=$2
mkdir -p "$OUT"
OUT=$(CDPATH= cd -- "$OUT" && pwd -P)

rc=0
SDL_AUDIODRIVER=dummy XDG_CONFIG_HOME="$OUT/config" XDG_DATA_HOME="$OUT/data" \
    timeout 30 "$EXE" "$OUT/frame.ppm" >"$OUT/run.log" 2>&1 || rc=$?
if [ "$rc" -ne 0 ] || ! grep -Fq "renderer device test: two frames captured; shutdown complete" "$OUT/run.log"; then
    cat "$OUT/run.log" >&2
    exit 1
fi

ppm="$OUT/frame.ppm"
[ -f "$ppm" ] || { echo "missing $ppm" >&2; exit 1; }
magic=$(sed -n '1p' "$ppm")
dims=$(sed -n '2p' "$ppm")
maxv=$(sed -n '3p' "$ppm")
w=$(printf '%s' "$dims" | awk '{print $1}')
h=$(printf '%s' "$dims" | awk '{print $2}')
if [ "$magic" != "P6" ] || [ "$maxv" != "255" ] || [ "$w" -lt 32 ] || [ "$w" -gt 16384 ] || [ "$h" -lt 32 ] || [ "$h" -gt 16384 ]; then
    echo "invalid GPU readback header" >&2
    exit 1
fi
hdr_len=$(head -n 3 "$ppm" | wc -c | tr -d '[:space:]')
file_len=$(wc -c < "$ppm" | tr -d '[:space:]')
want_pix=$((w * h * 3))
if [ $((file_len - hdr_len)) -ne "$want_pix" ]; then
    echo "incomplete GPU readback" >&2
    exit 1
fi

pixel_hex() {
    off=$((hdr_len + ($2 * w + $1) * 3))
    od -An -tx1 -N3 -j "$off" "$ppm" | tr -d ' \n'
}

[ "$(pixel_hex 0 0)" = "000000" ] || { echo "GPU readback clear at (0,0) incorrect" >&2; exit 1; }
[ "$(pixel_hex $((w - 1)) $((h - 1)))" = "000000" ] || { echo "GPU readback clear at bottom-right incorrect" >&2; exit 1; }

q1=$(pixel_hex $((w / 4)) $((h / 4)))
q2=$(pixel_hex $((3 * w / 4)) $((h / 4)))
q3=$(pixel_hex $((w / 4)) $((3 * h / 4)))
q4=$(pixel_hex $((3 * w / 4)) $((3 * h / 4)))
got=$(printf '%s\n%s\n%s\n%s\n' "$q1" "$q2" "$q3" "$q4" | LC_ALL=C sort | tr '\n' ' ')
if [ "$got" != "0000ff 00ff00 ff0000 ffff00 " ]; then
    echo "GPU readback lacks the four nearest-sampled foreground texels: $got" >&2
    exit 1
fi
echo "Renderer device regression passed: 2 frames, ${w}x${h}, texture/depth/clear/readback"
