#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Records the comparison scenes of this build: one clip and its stills a scene, each in its own headless compositor and
# audio sink. The stills are taken by the game on exact game ticks (cl_flyoverShots, cl_matchShots), so a slow machine or
# a busy one gives the same pictures. Only this build is recorded: a reference build's captures are never touched.
#
# Usage: capture.sh list [PATTERN...]      the scene names a pattern picks (shell patterns, default all)
#        capture.sh record [PATTERN...]    records the picked scenes whose inputs changed since their last good capture
#        capture.sh verify [PATTERN...]    checks every clip and still and writes MW_OUT/manifest.tsv
#
# Environment:
#   MW_EXE        the game (required to record)
#   MW_USER       a user folder with the game data installed and the wanted config (required to record, never written)
#   MW_OUT        the output folder (required)
#   MW_SEED       match and badge seed, default 7
#   MW_CARD       a Controller Pak card for player 1 (tools/pak_fixture.c), copied for each scene
#   MW_JOBS       scenes recorded at once, default 1
#   MW_FORCE      1 records a scene also when nothing changed
#
# record prints one line a scene as it ends, DONE, SAME or FAIL with the name, so a publisher can follow the run.
# A scene is recorded again when the game binary, its row below, the seed, the card or this script changed.
# Needs labwc, wlr-randr, wtype, grim, wf-recorder, pactl and ffmpeg. Recording, encoding and the clip check run on an
# NVIDIA graphics card (h264_nvenc and cuda): a machine without one cannot record or verify.
set -eu

SELF=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd -P)/$(basename -- "$0")
WIDTH=1920
HEIGHT=1080
CLIP=1280:720
MATCH_TICKS=30,150,300,450
FLYOVER_TICKS=30,60,90,120,150,180,210,240

die() { echo "capture: $*" >&2; exit 2; }

# One row a scene: NAME KIND ARGUMENTS
#   demo BOTS CAMERAS ARENA LAYOUT2 LAYOUT3     an all bot match
#   weapon ID MODELS                            four bots that hold one weapon, one camera, g_weaponModels MODELS
#                                               (0 high, 1 original, 2 low)
#   flyover ARENA                               the camera flight before a match
#   walk ARENA SECONDS                          a bot match in play, one camera, that alternates Authentic and Dynamic
#                                               light every second, recorded for SECONDS from the start of play
#   menu STEP...                                KEY pressed, =STILL taken, @SECONDS waited, from the main menu
#   boot STEP...                                the same steps from the start of the game, the intro played
#   runner SCENARIO SECONDS                     a scripted scenario of the game, one still every SECONDS until it ends
scenes() {
    cat <<'EOF'
boot boot @3 =legal @8 =expansion_pak @7 =acclaim @15 =title Return @8 =main_menu BackSpace @8 =back_to_title
opt_av menu Down Down Down =main_options Return =options_root Return =video_display Up Right =video_graphics Right =video_picture Right =video_interface BackSpace Down Return =sound_volume Down Down Return =sound_output
opt_player menu Down Down Down Return Down Down Return =player_hub Return =player_select BackSpace Down Down Return =input_devices
select_2p runner create-match-2p 3
split_1p_1cam demo 4 1 8 0 0
split_2p_horizontal demo 2 2 8 1 0
split_2p_vertical demo 2 2 8 0 0
split_3p_centre demo 3 3 8 0 1
split_3p_left demo 3 3 8 0 0
split_4p_quad demo 4 4 8 0 0
flyover_map27_hopeless flyover 27
flyover_map00_proving_grounds flyover 0
flyover_map08_prey flyover 8
flyover_map12_tempered flyover 12
walkthrough_map27_hopeless walk 27 12
walkthrough_map00_proving_grounds walk 0 12
walkthrough_map08_prey walk 8 12
walkthrough_map12_tempered walk 12 12
badges menu Down Down =main Return @3 =grid Right =grid_right Down =grid_down
EOF
    for models in 1 2; do
        id=0
        for weapon in warhammer razor_wind tek_crossbow mag60 shotgun assault_rifle minigun plasma_rifle freeze_gun \
            flare_gun grenade_launcher scorpion napalm_gel emaciator inflator chest_burster raptor_claw mite_bite \
            cerebral_bore pfm_mine iron_claw sentry_turret; do
            printf 'weapon_m%d_%02d_%s weapon %d %d\n' "$models" "$id" "$weapon" "$id" "$models"
            id=$((id + 1))
        done
    done
}

# picked PATTERN...: the names of the scenes any pattern matches. A pattern that matches none is an error.
picked() {
    [ "$#" -gt 0 ] || set -- '*'
    names=$(scenes | cut -d' ' -f1)
    chosen=$(for pattern in "$@"; do
        found=0
        for name in $names; do
            # shellcheck disable=SC2254 # the pattern is meant to match
            case "$name" in $pattern) echo "$name"; found=1 ;; esac
        done
        [ "$found" = 1 ] || die "no scene matches $pattern"
    done) || exit 2
    printf '%s\n' "$chosen" | awk '!seen[$0]++'
}

need_out() { [ -n "${MW_OUT:-}" ] || die "MW_OUT is not set"; }

# scene_key ROW: what the scene is recorded from, as one hash.
scene_key() {
    {
        printf '%s\n%s\n%s\n' "$1" "${MW_SEED:-7}" "$MW_EXE_SUM"
        sha256sum < "$SELF"
        [ -z "${MW_CARD:-}" ] || sha256sum < "$MW_CARD"
        sha256sum < "$MW_USER/config/config.cfg"
    } | sha256sum | cut -d' ' -f1
}

# ---- one scene

wait_for() { # SECONDS COMMAND...: runs COMMAND until it succeeds. Fails after SECONDS or when the game ended.
    tries=$(($1 * 5)); shift
    while ! "$@"; do
        tries=$((tries - 1))
        [ "$tries" -gt 0 ] || return 1
        [ -z "$game" ] || kill -0 "$game" 2>/dev/null || return 1
        sleep 0.2
    done
}
socket_up() {
    for s in "$XDG_RUNTIME_DIR"/wayland-*; do
        case "$s" in *.lock | *'*') ;; *) WAYLAND_DISPLAY=${s##*/}; export WAYLAND_DISPLAY; return 0 ;; esac
    done
    return 1
}
lit() { # the mean brightness of the screen is above black
    luma=$(grim -t ppm - 2>/dev/null | ffmpeg -v error -f image2pipe -c:v ppm -i - -vf scale=1:1 -f rawvideo \
        -pix_fmt gray - 2>/dev/null | od -An -tu1 | tr -d ' ')
    [ "${luma:-0}" -ge 12 ]
}
captured() { grep -q -E '^capture: (complete|INCOMPLETE)' "$log"; }
# The recorder names its output once the encoder is open. The file itself can stay empty for long on a black screen.
recording() { grep -q '^Output #0' "$work/recorder.log"; }
key() { wtype -s 150 -k "$1"; }
console() { # LINE...: opens the console, types each line and closes it
    key grave; sleep 0.5
    for line in "$@"; do
        wtype -s 150 -- "$line"; sleep 0.2
        key Return; sleep 0.5
    done
    key grave
}
rec_start() {
    # TV range from the first file on: the encode on the card keeps the range it is given.
    wf-recorder "-a$sink.monitor" -D -r 60 -c h264_nvenc -p preset=p4 -p rc=constqp -p qp=16 -p color_range=tv \
        -x yuv420p -F scale=out_range=tv,format=yuv420p -f "$work/clip.mkv" > "$work/recorder.log" 2>&1 &
    recorder=$!
    wait_for 10 recording || fail "the recorder did not start"
}

cleanup() {
    [ -z "$recorder" ] || { kill -INT "$recorder" 2>/dev/null || true; wait "$recorder" 2>/dev/null || true; }
    if [ -n "$game" ]; then
        kill -TERM "$game" 2>/dev/null || true
        tries=25
        while [ "$tries" -gt 0 ] && kill -0 "$game" 2>/dev/null; do sleep 0.2; tries=$((tries - 1)); done
        kill -KILL "$game" 2>/dev/null || true
    fi
    [ -z "$labwc" ] || kill -TERM "$labwc" 2>/dev/null || true
    [ -z "$sink_module" ] || pactl unload-module "$sink_module" || true
    recorder=''; game=''; labwc=''; sink_module=''
}
fail() {
    trap - EXIT
    [ -z "$game" ] || kill -0 "$game" 2>/dev/null || set -- "the game died:" "$@"
    cleanup
    [ ! -f "$work/recorder.log" ] || cp "$work/recorder.log" "$MW_OUT/logs/$name.recorder.log"
    if [ -d "$work/user/crashes" ]; then
        rm -rf "$MW_OUT/logs/$name.crashes"
        cp -r "$work/user/crashes" "$MW_OUT/logs/$name.crashes"
    fi
    rm -rf "$work"
    rm -f "$MW_OUT/keys/$name"
    echo "FAIL $name $*"
    exit 1
}

game_launch() { # ARGUMENT...
    mkdir -p "$work/user/config" "$work/shots"
    for part in "$MW_USER"/*; do
        case "${part##*/}" in
        config | logs | crashes | cache | saves) ;;
        *) ln -s "$part" "$work/user/${part##*/}" ;;
        esac
    done
    cp "$MW_USER/config/config.cfg" "$work/user/config/config.cfg"
    [ -z "${MW_CARD:-}" ] || { cp "$MW_CARD" "$work/card.mpk"; set -- "$@" +set in_pak1 "$work/card.mpk"; }
    # SDL opens the default sink by its name, so PULSE_SINK has no effect: the game is told the scene's sink.
    SDL_AUDIO_DRIVER=pulseaudio "$MW_EXE" --user-dir "$work/user" +set com_noDialog 1 +set s_device "$sink" \
        +set r_fullscreen 1 +set r_smp 0 +set g_skipIntro 1 +set g_rngSeed "$seed" +set g_badgeSeed "$seed" \
        +set cl_shotDir "$work/shots" "$@" > "$log" 2>&1 &
    game=$!
}

drawn() { wait_for 60 lit || fail "the game never drew, see $log"; }

game_start() { # ARGUMENT...
    game_launch "$@"
    drawn
    sleep 2
}

run_steps() { # STEP...
    for step in "$@"; do
        case "$step" in
        =*) grim -t ppm "$work/shots/${step#=}.ppm" || fail "no still ${step#=}" ;;
        @*) sleep "${step#@}" ;;
        *) key "$step"; sleep 1.5 ;;
        esac
    done
}

playing() { grep -q '^showcase: play started' "$log"; }

# walk_scene ARENA SECONDS: recording starts with play, so no menu or console is in the clip. The two stills are one
# second apart, so they show one light each.
walk_scene() {
    game_start +set g_lightingCycle 1
    key BackSpace; sleep 6
    console "demo 2 1 $1"
    wait_for 60 playing || fail "the match did not start, see $log"
    rec_start
    for still in 01 02; do
        sleep 1
        grim -t ppm "$work/shots/$still.ppm" || fail "no still $still"
    done
    sleep "$(($2 - 2))"
}

# match_scene TICK_CVAR TICKS LINE... -- ARGUMENT...: types the lines at the title and waits until every still is written.
match_scene() {
    cvar=$1; ticks=$2; shift 2
    lines=''
    while [ "$1" != -- ]; do lines="$lines$1;"; shift; done
    shift
    game_start +set "$cvar" "$ticks" "$@"
    key BackSpace; sleep 6
    rec_start
    old=$IFS; IFS=';'
    # shellcheck disable=SC2086 # one word a line
    set -- $lines
    IFS=$old
    console "$@"
    if [ "$cvar" = cl_flyoverShots ]; then
        sleep 6; key Return # the notice before the match
    fi
    wait_for 120 captured || fail "the stills did not finish, see $log"
    grep -q '^capture: complete' "$log" || fail "$(grep '^capture: ' "$log" | tail -n 1)"
}

record_one() {
    name=$1
    row=$(scenes | grep "^$name ")
    seed=${MW_SEED:-7}
    now_key=$(scene_key "$row")
    mkdir -p "$MW_OUT/keys" "$MW_OUT/logs" "$MW_OUT/stills" "$MW_OUT/clips"
    if [ "${MW_FORCE:-0}" != 1 ] && [ -s "$MW_OUT/clips/$name.mp4" ] &&
        [ "$(cat "$MW_OUT/keys/$name" 2>/dev/null)" = "$now_key" ]; then
        echo "SAME $name"
        return 0
    fi
    began=$(date +%s)
    work=$(mktemp -d "$MW_OUT/work.XXXXXX")
    log=$MW_OUT/logs/$name.log
    recorder=''; game=''; labwc=''; sink_module=''
    trap 'fail "stopped"' EXIT INT TERM
    rm -f "$MW_OUT/keys/$name"

    audio=${XDG_RUNTIME_DIR:-/run/user/$(id -u)}
    export PULSE_SERVER="unix:$audio/pulse/native" PIPEWIRE_RUNTIME_DIR="$audio"
    # No controller of the machine takes player 1 from the keyboard, and no crash page opens over a scene.
    export SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=0x1234/0x5678 SDL_JOYSTICK_HIDAPI=0
    unset WAYLAND_DISPLAY DISPLAY DBUS_SESSION_BUS_ADDRESS PIPEWIRE_NODE
    mkdir -p "$work/run" "$work/bin" "$work/labwc"
    chmod 700 "$work/run"
    printf '#!/bin/sh\nexit 0\n' > "$work/bin/xdg-open"
    chmod 755 "$work/bin/xdg-open"
    printf '<?xml version="1.0"?>\n<labwc_config>\n</labwc_config>\n' > "$work/labwc/rc.xml"
    export PATH="$work/bin:$PATH" XDG_RUNTIME_DIR="$work/run"
    sink=capture_$$
    # The game knows a sink by its description.
    sink_module=$(pactl load-module module-null-sink "sink_name=$sink" "sink_properties=device.description=$sink") ||
        fail "no audio sink"
    WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_HEADLESS_OUTPUTS=1 labwc -C "$work/labwc" \
        > "$work/labwc.log" 2>&1 &
    labwc=$!
    wait_for 30 socket_up || fail "the compositor gave no socket"
    export SDL_VIDEODRIVER=wayland
    wait_for 10 wlr-randr > /dev/null || fail "the compositor has no output"
    wlr-randr --output "$(wlr-randr | awk '/^[^[:space:]]/ { print $1; exit }')" \
        --custom-mode "${WIDTH}x$HEIGHT@60Hz" || fail "the output refused ${WIDTH}x$HEIGHT"

    # shellcheck disable=SC2086 # the row is words
    set -- $row
    kind=$2; shift 2
    case "$kind" in
    demo)
        match_scene cl_matchShots "$MATCH_TICKS" "demo $1 $2 $3 1" -- +set g_twoPlayerLayout "$4" \
            +set g_threePlayerLayout "$5" ;;
    weapon)
        match_scene cl_matchShots "$MATCH_TICKS" "weapons $1,$1,$1,$1" "demo 4 1 8 1" -- +set g_weaponModels "$2" ;;
    walk)
        walk_scene "$1" "$2" ;;
    flyover)
        match_scene cl_flyoverShots "$FLYOVER_TICKS" "players 1" "map $1" -- ;;
    menu)
        game_start
        rec_start
        run_steps "$@" ;;
    boot)
        game_launch +set g_skipIntro 0
        rec_start
        run_steps "$@" ;;
    runner)
        game_launch --runner "$1" --runner-speed 1
        drawn
        rec_start
        shot=0
        while sleep "$2" && kill -0 "$game" 2>/dev/null; do
            shot=$((shot + 1))
            [ "$shot" -le 60 ] || fail "the scenario did not end, see $log"
            grim -t ppm "$work/shots/$(printf '%02d' "$shot").ppm" || fail "no still $shot"
        done
        wait "$game" || fail "the scenario failed, see $log" ;;
    *) fail "unknown kind $kind" ;;
    esac
    [ "$kind" = runner ] || kill -0 "$game" 2>/dev/null || fail "the game died, see $log"

    cleanup
    rm -f "$MW_OUT/stills/$name"_*.png
    for still in "$work/shots"/*.ppm; do
        base=${still##*/}
        ffmpeg -v error -y -i "$still" "$MW_OUT/stills/${name}_${base%.ppm}.png" || fail "cannot convert $base"
    done
    ffmpeg -nostdin -v error -y -threads 1 -hwaccel cuda -hwaccel_output_format cuda -i "$work/clip.mkv" \
        -vf "scale_cuda=$CLIP" -r 60 -c:v h264_nvenc -preset p6 -tune hq -rc vbr -cq 31 -b:v 0 -spatial-aq 1 \
        -bsf:v h264_metadata=video_full_range_flag=0 \
        -c:a aac -b:a 128k -ar 48000 -ac 2 -movflags +faststart "$work/clip.mp4" ||
        fail "cannot encode the clip"
    mv "$work/clip.mp4" "$MW_OUT/clips/$name.mp4"
    trap - EXIT INT TERM
    rm -rf "$work"
    check_clip "$MW_OUT/clips/$name.mp4" || { echo "FAIL $name the clip is wrong"; return 1; }
    printf '%s\n' "$now_key" > "$MW_OUT/keys/$name"
    echo "DONE $name $(($(date +%s) - began))s"
}

# ---- checks

# check_clip FILE: H.264 720p60 yuv420p, AAC stereo at 48 kHz, the index in front, sound that is not digital silence
# and a picture that is not black from start to end. Leaves the facts in $facts.
check_clip() {
    video=$(ffprobe -v error -select_streams v:0 -of csv=p=0 \
        -show_entries stream=codec_name,width,height,pix_fmt,r_frame_rate "$1")
    sound=$(ffprobe -v error -select_streams a:0 -of csv=p=0 -show_entries stream=codec_name,sample_rate,channels "$1")
    first=$(ffprobe -v trace "$1" 2>&1 | grep -m1 -Eo "type:'(moov|mdat)'")
    facts="$video $sound $first"
    [ "$facts" = "h264,${CLIP%:*},${CLIP#*:},yuv420p,60/1 aac,48000,2 type:'moov'" ] ||
        { echo "capture: $1 is $facts" >&2; return 1; }
    span=$(ffprobe -v error -select_streams v:0 -of csv=p=0 -show_entries stream=duration "$1")
    # One pass for picture and sound. The picture is decoded on the graphics card and checked at full size.
    report=$(ffmpeg -nostdin -hide_banner -nostats -hwaccel cuda -hwaccel_output_format cuda -i "$1" \
        -vf hwdownload,format=nv12,blackdetect=d=0.01:pix_th=0.04:pic_th=0.99 -af volumedetect -f null - 2>&1) ||
        { echo "capture: $1 does not decode on the graphics card" >&2; return 1; }
    peak=$(printf '%s\n' "$report" | sed -n 's/.*max_volume: \(.*\) dB$/\1/p')
    awk -v peak="$peak" 'BEGIN { exit !(peak != "" && peak + 0 > -90) }' ||
        { echo "capture: $1 is silent, max_volume $peak dB" >&2; return 1; }
    printf '%s\n' "$report" | awk -v span="$span" '
        match($0, /black_duration:[0-9.]+/) { black += substr($0, RSTART + 15, RLENGTH - 15) }
        END { exit !(span > 0 && black < span - 0.1) }' ||
        { echo "capture: $1 is black from start to end" >&2; return 1; }
}
verify() {
    bad=0
    picks=$(picked "$@")
    printf 'path\tbytes\tsha256\tfacts\n' > "$MW_OUT/manifest.tsv"
    for name in $picks; do
        [ -s "$MW_OUT/keys/$name" ] || { echo "capture: $name has no good capture" >&2; bad=1; continue; }
        for file in "$MW_OUT/clips/$name.mp4" "$MW_OUT/stills/$name"_*.png; do
            [ -s "$file" ] || { echo "capture: $file is missing" >&2; bad=1; continue; }
            case "$file" in
            *.mp4) check_clip "$file" || bad=1 ;;
            *)
                facts=$(ffprobe -v error -select_streams v:0 -of csv=p=0 -show_entries stream=width,height "$file")
                [ "$facts" = "$WIDTH,$HEIGHT" ] || { echo "capture: $file is $facts" >&2; bad=1; } ;;
            esac
            printf '%s\t%s\t%s\t%s\n' "${file#"$MW_OUT"/}" "$(wc -c < "$file")" \
                "$(sha256sum < "$file" | cut -d' ' -f1)" "$facts" >> "$MW_OUT/manifest.tsv"
        done
    done
    echo "capture: $(($(wc -l < "$MW_OUT/manifest.tsv") - 1)) files checked, $([ "$bad" = 0 ] && echo all good || echo BAD)"
    return "$bad"
}

command=${1:-}
[ "$#" -eq 0 ] || shift
case "$command" in
list) picked "$@" ;;
verify) need_out; verify "$@" ;;
record)
    need_out
    [ -x "${MW_EXE:-}" ] || die "MW_EXE is no program"
    [ -s "${MW_USER:-}/config/config.cfg" ] && [ -d "$MW_USER/games" ] || die "MW_USER is no installed user folder"
    [ -z "${MW_CARD:-}" ] || [ -r "$MW_CARD" ] || die "MW_CARD cannot be read"
    MW_EXE_SUM=$(sha256sum < "$MW_EXE")
    export MW_EXE_SUM
    picks=$(picked "$@")
    # The user folder is linked into each scene's own, and XDG_RUNTIME_DIR lies in MW_OUT: both must be absolute.
    mkdir -p "$MW_OUT"
    MW_OUT=$(CDPATH='' cd -- "$MW_OUT" && pwd)
    MW_USER=$(CDPATH='' cd -- "$MW_USER" && pwd)
    export MW_OUT MW_USER
    # xargs answers 123 when any scene failed and runs the others to their end.
    printf '%s\n' "$picks" | xargs -P "${MW_JOBS:-1}" -n 1 sh "$SELF" one ;;
one) record_one "$1" ;;
*) die "usage: capture.sh list|record|verify [PATTERN...]" ;;
esac
