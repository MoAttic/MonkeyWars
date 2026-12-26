#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# How capture.sh uses the recorder of its caller, over stand-in tools: the recorder hears the scene's place and size, is
# ended by TERM and leaves the clip. A recorder that never starts or leaves no clip fails the scene. Records nothing.
set -eu
case $0 in */*) CAPTURE=${0%/*}/capture.sh ;; *) CAPTURE=./capture.sh ;; esac
fail() { echo "FAIL: $*" >&2; exit 1; }

fake=$(mktemp -d)
trap 'rm -rf "$fake"' EXIT
mkdir -p "$fake/bin" "$fake/user/config" "$fake/user/games"
echo '// config' > "$fake/user/config/config.cfg"
tool() { cat > "$fake/bin/$1"; chmod 755 "$fake/bin/$1"; }

REAL_SLEEP=$(command -v sleep)
export REAL_SLEEP
tool sleep <<'EOF'
#!/bin/sh
exec "$REAL_SLEEP" 0.02
EOF
tool labwc <<'EOF'
#!/bin/sh
: > "$XDG_RUNTIME_DIR/wayland-0"
exec "$REAL_SLEEP" 60
EOF
tool wlr-randr <<'EOF'
#!/bin/sh
[ "$#" -gt 0 ] || echo HEADLESS-1
EOF
tool pactl <<'EOF'
#!/bin/sh
[ "$1" != load-module ] || echo 7
EOF
tool grim <<'EOF'
#!/bin/sh
for last; do :; done
[ "$last" = - ] || echo still > "$last"
EOF
tool ffprobe <<'EOF'
#!/bin/sh
case "$*" in
*trace*) echo "type:'moov'" ;;
*stream=duration*) echo 10.000000 ;;
*codec_name,width*) echo h264,1280,720,yuv420p,60/1 ;;
*codec_name,sample_rate*) echo aac,48000,2 ;;
esac
EOF
tool ffmpeg <<'EOF'
#!/bin/sh
for last; do :; done
case "$*" in
*rawvideo*) printf '\377' ;;
*blackdetect*) echo "[Parsed_volumedetect_0 @ 0x1] max_volume: -6.0 dB" ;;
*clip.mp4) cat "$REC_DIR/clip.mkv" > "$last" ;;
*) echo picture > "$last" ;;
esac
EOF
# The game ends by itself once the recorder runs, as a scenario does.
tool game <<'EOF'
#!/bin/sh
tries=200
while [ ! -e "$FAKE/started" ] && [ "$tries" -gt 0 ]; do tries=$((tries - 1)); "$REAL_SLEEP" 0.02; done
"$REAL_SLEEP" 0.1
EOF
# The recorder writes into its folder, and gives the clip its name only when it was ended.
tool recorder <<'EOF'
#!/bin/sh
[ "$1" != dead ] || exit 1
echo "$REC_SECONDS $REC_WIDTH $REC_HEIGHT $REC_RATE" > "$FAKE/wish"
[ -e "$REC_RUNTIME/wayland-0" ] || exit 1
case "$REC_SINK" in capture_*) ;; *) exit 1 ;; esac
mkdir "$REC_DIR/part"
echo pictures > "$REC_DIR/part/clip.mkv"
trap 'echo ended > "$FAKE/ended"; [ "$1" = lost ] || mv "$REC_DIR/part/clip.mkv" "$REC_DIR/clip.mkv"; exit 0' TERM
: > "$FAKE/started"
while :; do "$REAL_SLEEP" 0.02; done
EOF

recorded() { # RECORDER: records one scene with it and prints what capture.sh said
    rm -rf "$fake/out" "$fake/started" "$fake/ended" "$fake/wish"
    FAKE="$fake" MW_RECORD="$1" MW_EXE="$fake/bin/game" MW_USER="$fake/user" MW_OUT="$fake/out" \
        XDG_RUNTIME_DIR="$fake" PATH="$fake/bin:$PATH" sh "$CAPTURE" record select_2p 2>&1 || true
}

said=$(recorded 'recorder "good"')
case "$said" in "DONE select_2p "*) ;; *) fail "a scene with a good recorder is: $said" ;; esac
[ "$(cat "$fake/wish")" = "600 1920 1080 60" ] || fail "the recorder heard $(cat "$fake/wish")"
[ -e "$fake/ended" ] || fail "the recorder was not ended by TERM"
[ "$(cat "$fake/out/clips/select_2p.mp4")" = pictures ] || fail "the clip is not the recorder's"
said=$(recorded 'recorder lost')
[ "$said" = "FAIL select_2p the recorder left no clip" ] || fail "a scene whose recorder left no clip is: $said"
said=$(recorded '')
[ "$said" = "capture: MW_RECORD is not set" ] || fail "a run with no recorder is: $said"
said=$(recorded 'recorder dead')
case "$said" in "FAIL select_2p "*"the recorder did not start") ;; *) fail "a scene with a dead recorder is: $said" ;; esac
echo "recorder: ok"
