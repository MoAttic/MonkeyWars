#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The Android emulator (AVD alpha30: android-30 x86_64 zygote64_32) on the remote Linux host. The SDK, the AVD and its adb
# live there, so every adb call goes through ssh. Evidence: $RIG_ALPHA/android/emu/<stamp>/.
# Usage: emu.sh start | stop | install | check | shot
# Env: RAGE_EMU_HOST (required: user@host of the remote Linux host), EMU_HOME (required: the emulator directory on that host), EMU_PORT (5556), AVD (alpha30).
# One shared AVD: start refuses when any emulator is already running on the host (another user may own it).
set -eu
. "$(dirname "$0")/lib.sh"
pve=${RAGE_EMU_HOST:?set RAGE_EMU_HOST to user@host of the remote Linux host}
home=${EMU_HOME:?set EMU_HOME to the emulator directory on RAGE_EMU_HOST}
port=${EMU_PORT:-5556}
avd=${AVD:-alpha30}
# These reach the remote shell unquoted.
for word in "$home" "$port" "$avd"; do
  case $word in *[!A-Za-z0-9_./-]*) die "emu: EMU_HOME, EMU_PORT and AVD take letters, digits and _ . / - only: $word" 2 ;; esac
done
cmd=${1:-}
env_pve="export PATH=$home/sdk/platform-tools:\$PATH ANDROID_SDK_ROOT=$home/sdk ANDROID_AVD_HOME=$home/avd ANDROID_SERIAL=emulator-$port"

# adb on the host: every word is single-quoted for the remote shell
adb_run() {
  q=
  for a in "$@"; do q="$q '$(printf %s "$a" | sed "s/'/'\\\\''/g")'"; done
  ssh "$pve" "$env_pve; adb$q"
}
adb_shot() { ssh "$pve" "$env_pve; adb exec-out screencap -p" > "$1"; }

# the APK goes to the host once, then adb installs it from there
push_apk() {
  APK_ARG=$home/work/app.apk
  [ -f "$APK_SRC" ] || die "install: no APK at $APK_SRC" 2
  ssh "$pve" "mkdir -p $home/work" && scp -q "$APK_SRC" "$pve:$APK_ARG" || die "install: scp failed" 2
}
emu_dir=$ALPHA/android/emu
stamp=$(date +%Y%m%d-%H%M%S)
if [ "$cmd" = check ] || [ ! -f "$emu_dir/latest" ]; then OUT=$emu_dir/$stamp; else OUT=$(cat "$emu_dir/latest"); fi
note_latest() { mkdir -p "$emu_dir"; echo "$OUT" > "$emu_dir/latest"; }

case "$cmd" in
  start)
    up=0
    ssh "$pve" "pgrep -f '[q]emu-system.*-avd' > /dev/null" || up=$?
    case $up in
      0) die "emu start: an emulator is already running on $pve (another user may own it); not touching it" 5 ;;
      1) ;; # pgrep found none
      *) die "emu start: cannot look for a running emulator on $pve (status $up)" 6 ;;
    esac
    ssh "$pve" "$env_pve; mkdir -p $home/work; nohup nice \$ANDROID_SDK_ROOT/emulator/emulator -avd $avd -port $port -no-window -no-audio -no-boot-anim -no-snapshot -gpu swiftshader_indirect > $home/work/emulator.log 2>&1 < /dev/null &"
    ssh "$pve" "$env_pve; timeout 180 adb wait-for-device" || die "emu start: no device in 180 s, see $home/work/emulator.log on $pve" 6
    i=0
    while [ $i -lt 60 ]; do
      [ "$(adb_run shell getprop sys.boot_completed | tr -d '\r')" = 1 ] && break
      sleep 3; i=$((i+1))
    done
    [ $i -lt 60 ] || die "emu start: no boot in 180 s" 6
    say "emulator-$port booted" ;;
  stop)
    adb_run emu kill || say "emu stop: no emulator-$port to stop" >&2
    ssh "$pve" "rm -f $home/work/app.apk" ;;
  install) push_apk; do_install ;;
  check)   note_latest; do_check ;;
  shot)    note_latest; do_shot ;;
  *) die "usage: emu.sh start | stop | install | check | shot" 2 ;;
esac
