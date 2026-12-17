#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Keep archive order stable and leave the archive timestamp alone on identical rebuilds.
set -eu
ar=$1
ranlib=$2
plan=$3
objects=$4
closure=$5
output=$6
members=$7
linked=$8
tmp="$output.new"
trap 'rm -f "$tmp" "$members.new" "$linked.new"' EXIT
rm -f "$tmp"
: > "$members.new"
set --
while IFS= read -r unit || test -n "$unit"; do
    test -n "$unit" || continue
    for object in "$objects/$unit.o" "$objects/$unit.stubs.o"; do
        test -s "$object" || continue
        printf '%s\n' "$object" >> "$members.new"
        set -- "$@" "$object"
        if test "$#" -eq 400; then
            "$ar" qcD "$tmp" "$@"
            set --
        fi
    done
done < "$plan"
if test "$#" -gt 0 || test ! -f "$tmp"; then
    "$ar" qcD "$tmp" "$@"
fi
"$ranlib" -D "$tmp"
awk 'NF' "$closure" "$members.new" > "$linked.new"
if ! cmp -s "$tmp" "$output"; then
    mv "$tmp" "$output"
fi
mv "$members.new" "$members"
mv "$linked.new" "$linked"
