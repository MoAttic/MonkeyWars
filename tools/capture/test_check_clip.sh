#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The clip check of capture.sh over a stand-in ffprobe and ffmpeg: it passes a clip with a black part, and fails one that
# is black from start to end and one the graphics card cannot decode. Needs no graphics card.
set -eu
case $0 in */*) CAPTURE=${0%/*}/capture.sh ;; *) CAPTURE=./capture.sh ;; esac
fail() { echo "FAIL: $*" >&2; exit 1; }

fake=$(mktemp -d)
trap 'rm -rf "$fake"' EXIT
mkdir -p "$fake/bin" "$fake/out/keys" "$fake/out/clips" "$fake/out/stills"
cat > "$fake/bin/ffprobe" <<'EOF'
#!/bin/sh
case "$*" in
*trace*) echo "type:'moov'" ;;
*stream=duration*) echo 10.000000 ;;
*codec_name,width*) echo h264,1280,720,yuv420p,60/1 ;;
*codec_name,sample_rate*) echo aac,48000,2 ;;
*) echo 1920,1080 ;;
esac
EOF
# The stand-in answers only a decode on the card, so a check on the processor fails here.
cat > "$fake/bin/ffmpeg" <<'EOF'
#!/bin/sh
case "$*" in *'-hwaccel cuda -hwaccel_output_format cuda -i '*blackdetect*) ;; *) exit 1 ;; esac
[ "$FAKE_BLACK" != broken ] || exit 1
echo "[blackdetect @ 0x1] black_start:0 black_end:$FAKE_BLACK black_duration:$FAKE_BLACK"
echo "[Parsed_volumedetect_0 @ 0x1] max_volume: -6.0 dB"
EOF
chmod 755 "$fake/bin/ffprobe" "$fake/bin/ffmpeg"
echo key > "$fake/out/keys/boot"
echo clip > "$fake/out/clips/boot.mp4"
echo still > "$fake/out/stills/boot_title.png"

checked() { FAKE_BLACK=$1 MW_OUT="$fake/out" PATH="$fake/bin:$PATH" sh "$CAPTURE" verify boot >/dev/null 2>&1; }
checked 3.5 || fail "a clip with a black part is refused"
if checked 10; then fail "a clip that is black from start to end is accepted"; fi
if checked broken; then fail "a clip the graphics card cannot decode is accepted"; fi
echo "clip check: ok"
