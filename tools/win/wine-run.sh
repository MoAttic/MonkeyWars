#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Runs a Windows console program under wine (CMAKE_CROSSCOMPILING_EMULATOR of the mingw toolchain), headless.
# A prefix belongs to this executable's build, not a shared cache that may predate wine32.
program=$(realpath "$1") || exit 1
export WINEPREFIX="${RAGE_WINEPREFIX:-$(dirname "$program")/.wine}"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEARCH=winx64
export DISPLAY=
exec /usr/lib/wine/wine64 "$@"
