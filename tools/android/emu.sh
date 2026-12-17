#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# T7, the Android emulator (AVD alpha30: android-30 x86_64 zygote64_32, 32-bit capable) on the remote Linux host. The SDK, the
# AVD and its adb live there, so every adb call goes through ssh. Evidence: $RIG_ALPHA/android/emu/<stamp>/.
# Usage: emu.sh [--dry-run] start | stop | install [--shell-only] | check | iface | shot
# Env: RAGE_EMU_HOST (required: user@host of the remote Linux host), EMU_HOME (required: the emulator directory on that host), EMU_PORT (5556), AVD (alpha30).
# One shared AVD: start refuses when any emulator is already running on the host (another user may own it).
. "$(dirname "$0")/lib.sh"
pve=${RAGE_EMU_HOST:?set RAGE_EMU_HOST to user@host of the remote Linux host}
home=${EMU_HOME:?set EMU_HOME to the emulator directory on RAGE_EMU_HOST}
port=${EMU_PORT:-5556}
avd=${AVD:-alpha30}
DRY=0
[ "$1" = --dry-run ] && { DRY=1; shift; }
cmd=$1; [ $# -gt 0 ] && shift
env_pve="export PATH=$home/sdk/platform-tools:\$PATH ANDROID_SDK_ROOT=$home/sdk ANDROID_AVD_HOME=$home/avd ANDROID_SERIAL=emulator-$port"

# adb on the host: every word is single-quoted for the remote shell
adb_run() {
  q=
  for a in "$@"; do q="$q '$(printf %s "$a" | sed "s/'/'\\\\''/g")'"; done
  ssh "$pve" "$env_pve; adb$q"
}
adb_put() {
  ssh "$pve" "rm -rf $home/work/stage; mkdir -p $home/work/stage" || return 1
  tar -C "$1" -cf - . | ssh "$pve" "tar -C $home/work/stage -xf -" || return 1
  adb_run push "$home/work/stage/." "$2" > /dev/null
}
adb_shot() { ssh "$pve" "$env_pve; adb exec-out screencap -p" > "$1"; }

# the APK goes to the host once, then adb installs it from there
push_apk() {
  APK_ARG=$home/work/app.apk
  if [ "$DRY" = 1 ]; then say "+ scp $APK_SRC $pve:$APK_ARG"; else
    [ -f "$APK_SRC" ] || die "install: no APK at $APK_SRC" 2
    ssh "$pve" "mkdir -p $home/work" && scp -q "$APK_SRC" "$pve:$APK_ARG" || die "install: scp failed" 2
  fi
}
emu_dir=$ALPHA/android/emu
stamp=$(date +%Y%m%d-%H%M%S)
if [ "$cmd" = check ] || [ ! -f "$emu_dir/latest" ]; then OUT=$emu_dir/$stamp; else OUT=$(cat "$emu_dir/latest"); fi
[ "$DRY" = 1 ] && OUT=$emu_dir/dry-run
note_latest() { [ "$DRY" = 1 ] || { mkdir -p "$emu_dir"; echo "$OUT" > "$emu_dir/latest"; }; }

case "$cmd" in
  start)
    if [ "$DRY" = 1 ]; then
      say "+ ssh $pve 'pgrep -f [q]emu-system.*-avd'   (refuse when an emulator is up)"
      say "+ ssh $pve '$env_pve; nohup nice \$ANDROID_SDK_ROOT/emulator/emulator -avd $avd -port $port -no-window -no-audio -no-boot-anim -no-snapshot -gpu swiftshader_indirect &'"
      say "+ adb wait-for-device; poll sys.boot_completed (up to 180 s)"; exit 0
    fi
    if ssh "$pve" "pgrep -f '[q]emu-system.*-avd' > /dev/null"; then die "emu start: an emulator is already running on $pve (another user may own it); not touching it" 5; fi
    ssh "$pve" "$env_pve; mkdir -p $home/work; nohup nice \$ANDROID_SDK_ROOT/emulator/emulator -avd $avd -port $port -no-window -no-audio -no-boot-anim -no-snapshot -gpu swiftshader_indirect > $home/work/emulator.log 2>&1 < /dev/null &"
    adb_run wait-for-device
    i=0
    while [ $i -lt 60 ]; do
      [ "$(adb_run shell getprop sys.boot_completed | tr -d '\r')" = 1 ] && break
      sleep 3; i=$((i+1))
    done
    [ $i -lt 60 ] || die "emu start: no boot in 180 s" 6
    say "emulator-$port booted" ;;
  stop)
    if [ "$DRY" = 1 ]; then say "+ adb emu kill   (this port only; then remove $home/work/stage and app.apk)"; exit 0; fi
    adb_run emu kill || true
    ssh "$pve" "rm -rf $home/work/stage; rm -f $home/work/app.apk" ;;
  install) push_apk; do_install "$@" ;;
  check)   note_latest; do_check ;;
  iface)   note_latest; do_iface ;;
  shot)    note_latest; do_shot ;;
  *) die "usage: emu.sh [--dry-run] start | stop | install [--shell-only] | check | iface | shot" 2 ;;
esac
