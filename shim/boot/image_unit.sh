#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# The image consumes only ELF sections. No marker inventory or stubs are linked.
set -eu
cc=$1
src=$2
obj=$3
shift 3
mkdir -p "${obj%/*}"
rm -f "$obj.d"
status=0
"$cc" "$@" -x c -c "$src" -MD -MF "$obj.d" -MT "$obj" -o "$obj" 2>"$obj.err" || status=$?
case "$status" in
    0) rm -f "$obj.err" ;;
    1)
        # Failed image units are recorded in failed_units by the image builder.
        test -s "$obj.err" || exit 1
        test -s "$obj.d" || printf '%s: %s\n' "$obj" "$src" > "$obj.d"
        : > "$obj"
        ;;
    *) cat "$obj.err" >&2; exit "$status" ;;
esac
