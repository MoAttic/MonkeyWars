#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The scene list of capture.sh: every weapon at original (1) and low (2) detail, one row a name, patterns and refusals.
# Records nothing. The runs of capture.sh share nothing, so they run side by side, and the names are checked by the
# shell itself: a program started for each check is what made this test slow.
set -eu
case $0 in */*) CAPTURE=${0%/*}/capture.sh ;; *) CAPTURE=./capture.sh ;; esac
fail() { echo "FAIL: $*" >&2; exit 1; }

# refused MESSAGE ARGUMENT...: capture.sh must refuse the arguments.
refused() {
    message=$1; shift
    if sh "$CAPTURE" "$@" >/dev/null 2>&1; then fail "$message"; fi
}
refused "an unknown scene is accepted" list no_such_scene &
unknown=$!
MW_OUT='' refused "a recording without an output folder starts" record &
no_out=$!
MW_OUT=/nonexistent MW_EXE=/nonexistent refused "a recording without a game starts" record &
no_game=$!

sh -n "$CAPTURE" &
syntax=$!

# The patterns pick 22 weapons of level 2 and 4 flyovers, one of them by both flyover patterns.
patterns_pick() {
    picks=$(sh "$CAPTURE" list 'weapon_m2_*' 'flyover_*' 'flyover_map08*') || fail "the patterns are refused"
    weapons=0; flyovers=0; others=0
    for name in $picks; do
        case "$name" in
        weapon_m2_*) weapons=$((weapons + 1)) ;;
        flyover_*) flyovers=$((flyovers + 1)) ;;
        *) others=$((others + 1)) ;;
        esac
    done
    [ "$weapons" -eq 22 ] || fail "a pattern does not pick the 22 weapons of a detail level"
    [ "$flyovers" -eq 4 ] || fail "two patterns list a scene once"
    [ "$others" -eq 0 ] || fail "a pattern picks a scene it does not match"
}
patterns_pick &
patterns=$!
all=$(sh "$CAPTURE" list)

seen=' '; low=0; high=0; sentries=0
for name in $all; do
    case "$seen" in *" $name "*) fail "a scene name is listed twice: $name" ;; esac
    seen="$seen$name "
    case "$name" in
    weapon_m1_*) high=$((high + 1)) ;;
    weapon_m2_*) low=$((low + 1)) ;;
    esac
    case "$name" in weapon_m[12]_21_sentry_turret) sentries=$((sentries + 1)) ;; esac
done
[ "$high" -eq 22 ] || fail "detail level 1 has not 22 weapons"
[ "$low" -eq 22 ] || fail "detail level 2 has not 22 weapons"
[ "$sentries" -eq 2 ] || fail "weapon 21 is missing at a detail level"

# The clip check over a stand-in ffprobe and ffmpeg: it passes a lit clip, and fails one that is black from start to
# end and one the graphics card cannot decode.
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

wait "$patterns" || exit 1
wait "$syntax" || fail "capture.sh does not parse"
wait "$unknown" || exit 1
wait "$no_out" || exit 1
wait "$no_game" || exit 1
echo "capture scenes: ok"
