#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# abi-select.sh picks the ABI scan a change needs: scripts, full, units or none.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
git init -q .
git config user.email t@example.invalid
git config user.name t
mkdir -p code/game/src/A code/game/include shim/boot tools/ci docs
for f in code/game/src/A/one.c code/game/src/A/two.c code/game/include/g.h shim/boot/native.h tools/ci/abi.sh docs/x.txt; do
    echo base > "$f"
done
git add -A
git commit -q -m base
base=$(git rev-parse HEAD)

expect() {
    want=$1
    got=$(sh "$here/abi-select.sh" "$base" | tr '\n' ' ')
    if [ "$got" != "$want " ]; then
        echo "abi-select: wanted '$want' got '$got'" >&2
        exit 1
    fi
    git reset -q --hard "$base"
}

expect none
echo more >> docs/x.txt
expect none
echo more >> code/game/src/A/one.c
expect "units code/game/src/A/one.c"
echo more >> code/game/src/A/one.c
echo more >> code/game/src/A/two.c
expect "units code/game/src/A/one.c code/game/src/A/two.c"
rm code/game/src/A/one.c
expect units
echo more >> code/game/include/g.h
expect full
echo more >> shim/boot/native.h
echo more >> code/game/src/A/one.c
expect full
echo more >> tools/ci/abi.sh
echo more >> code/game/include/g.h
expect scripts
echo "abi-select: ok"
