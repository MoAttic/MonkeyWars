#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Shared adb steps for tools/android/{emu,phone}.sh. The caller defines three transport functions:
#   adb_run <adb args...>              run adb (locally or on the emulator host)
#   adb_put <local-dir> <device-dir>   copy a directory onto the device
#   adb_shot <out.png>                 screencap to a local file
# and sets DRY (1 = print, do not run) and OUT (evidence dir). APK_SRC is the local APK; APK_ARG what `adb install` is given.
PKG=org.monkeywars.game
ACT=$PKG/io.shimmy.installer.ShimmyLaunchActivity
ALPHA=${RIG_ALPHA:?set RIG_ALPHA to the alpha evidence root}
APK_SRC=${APK:-$ALPHA/android/rage-wars-alpha-debug.apk}
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)

say() { printf '%s\n' "$*"; }
die() { printf '%s\n' "$1" >&2; exit "${2:-1}"; }
# Run (or, in a dry run, print) one adb command; stdout passes through.
A() { if [ "${DRY:-0}" = 1 ]; then say "+ adb $*"; else adb_run "$@"; fi; }
# Device property; empty in a dry run.
prop() { if [ "${DRY:-0}" = 1 ]; then say "+ adb shell getprop $1" >&2; else adb_run shell getprop "$1" | tr -d '\r'; fi; }

# check: facts that decide whether the 32-bit game can run; writes $OUT/abilist.txt
do_check() {
  [ "${DRY:-0}" = 1 ] || mkdir -p "$OUT"
  abi=$(prop ro.product.cpu.abilist); abi32=$(prop ro.product.cpu.abilist32)
  ver=$(prop ro.build.version.release); sdk=$(prop ro.build.version.sdk)
  if [ "${DRY:-0}" = 1 ]; then size=; say "+ adb shell wm size" >&2; else size=$(adb_run shell wm size | tr -d '\r' | tail -1); fi
  { say "ro.product.cpu.abilist=$abi"; say "ro.product.cpu.abilist32=$abi32"
    say "android=$ver (sdk $sdk)"; say "screen=${size#Physical size: }"; } | tee "$( [ "${DRY:-0}" = 1 ] && echo /dev/null || echo "$OUT/abilist.txt")"
  if [ "${DRY:-0}" = 1 ]; then return 0; fi
  if [ -z "$abi32" ]; then
    say "32-bit game: NOT RUNNABLE here (abilist32 is empty: this device has no 32-bit ABI and the shipped game is a 32-bit build). Only the 64-bit shell/iface installs (install --shell-only)."
  else say "32-bit game: runnable (abilist32=$abi32)"; fi
}

# install: refuses the 32-bit game when abilist32 is empty
do_install() {
  shell_only=0; [ "$1" = --shell-only ] && shell_only=1
  [ -f "$APK_SRC" ] || [ "${DRY:-0}" = 1 ] || die "install: no APK at $APK_SRC (build it with android/build.sh)" 2
  if [ "${DRY:-0}" != 1 ] && [ "$shell_only" = 0 ] && [ -z "$(prop ro.product.cpu.abilist32)" ]; then
    die "install refused: ro.product.cpu.abilist32 is empty, so this device cannot run the 32-bit game; use --shell-only to install the 64-bit shell and rw-iface only" 3
  fi
  A install -r "${APK_ARG:-$APK_SRC}"
}

# iface: rw-iface all inside the installed app; log to $OUT/iface.log (data dir = the repo's tests/iface)
do_iface() {
  [ "${DRY:-0}" = 1 ] || mkdir -p "$OUT"; F=/data/data/$PKG/files
  A shell am force-stop $PKG
  A shell pm clear $PKG
  if [ "${DRY:-0}" = 1 ]; then say "+ push $repo/tests/iface -> /data/local/tmp/iface-data"; else adb_put "$repo/tests/iface" /data/local/tmp/iface-data; fi
  A shell "run-as $PKG sh -c 'mkdir -p files && cp -r /data/local/tmp/iface-data files/iface-data && echo \"all --data $F/iface-data --work $F/iface-work\" > files/run-iface'"
  A logcat -c
  A shell am start -n $ACT
  if [ "${DRY:-0}" = 1 ]; then say "+ poll files/iface.rc (up to 120 s), then cat files/iface.log > $OUT/iface.log"; return 0; fi
  i=0
  while [ $i -lt 60 ]; do
    adb_run shell "run-as $PKG cat files/iface.rc" 2>/dev/null | grep -q . && break
    sleep 2; i=$((i+1))
  done
  adb_run shell "run-as $PKG cat files/iface.log" | tr -d '\r' > "$OUT/iface.log"
  rc=$(adb_run shell "run-as $PKG cat files/iface.rc" 2>&1 | tr -d '\r')
  say "rc=$rc" >> "$OUT/iface.log"; tail -3 "$OUT/iface.log"
  case "$rc" in 0*) ;; *) die "iface: rc=$rc" 4;; esac
}

# shot: screencap to $OUT/title.png (the user picks the ROM on the device; we never push one)
do_shot() {
  [ "${DRY:-0}" = 1 ] || mkdir -p "$OUT"
  if [ "${DRY:-0}" = 1 ]; then say "+ adb exec-out screencap -p > $OUT/title.png"; return 0; fi
  adb_shot "$OUT/title.png"; say "$OUT/title.png"
}
# title: launch the installed app on a ROM already in its data dir. The title (Press Start) is on screen from about retrace
# 3000 (50 s; the logos come first), so it is reached when the game's "boot-fps: running" line shows retrace >= 3000 within
# 180 s and its process is alive; then screencap to $OUT/title.png
TITLE_RETRACE=3000
do_title() {
  [ "${DRY:-0}" = 1 ] || mkdir -p "$OUT"
  A shell am force-stop $PKG
  A shell "run-as $PKG rm -f files/user/logs/monkeywars.log"
  A logcat -c
  A shell am start -n $ACT
  if [ "${DRY:-0}" = 1 ]; then
    say "+ poll files/user/logs/monkeywars.log for 'boot-fps: running' retrace >= $TITLE_RETRACE (up to 180 s), pidof $PKG"; do_shot; return 0
  fi
  i=0; r=0
  while [ $i -lt 90 ]; do
    r=$(adb_run shell "run-as $PKG cat files/user/logs/monkeywars.log" 2>/dev/null | sed -n 's/.*boot-fps: running.* retrace=\([0-9]*\) .*/\1/p' | tail -1)
    [ "${r:-0}" -ge $TITLE_RETRACE ] && break
    sleep 2; i=$((i+1))
  done
  [ "${r:-0}" -ge $TITLE_RETRACE ] || die "title: retrace ${r:-0} < $TITLE_RETRACE after 180 s" 5
  [ -n "$(adb_run shell pidof $PKG | tr -d '\r')" ] || die "title: the game process is gone" 5
  do_shot
}
