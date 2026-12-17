#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Compare compiler types before LTO folds aliases or drops unreferenced declarations.
set -eu
source=$1
work=$2
jobs=$3
here=$(dirname "$0")
mkdir -p "$work"
work=$(mktemp -d "$work/abi.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
resource=$(clang -print-resource-dir)
llvm="$resource/../../.."
cc -std=c11 -Wall -Wextra -Werror -I"$llvm/include" "$here/abi.c" \
    -L"$llvm/lib" -lclang -o "$work/abi"
find "$source/src" -type f -iname '*.c' -print0 > "$work/units"
test -s "$work/units"
for bits in 64 32; do
    set --
    if [ "$bits" = 64 ]; then set -- -DRAGE_NATIVE_SETTINGS=1 -I"$here/../../shim" -I"$here/../../code"; fi
    out="$work/$bits"
    mkdir -p "$out"
    xargs -0 -P "$jobs" -n 80 sh -ec '
        dir=$1
        shift
        "$@" > "$dir/records.$$"
    ' scan "$out" "$work/abi" -resource-dir="$resource" "-m$bits" \
        -std=gnu89 -Wno-incompatible-pointer-types -Werror=implicit-function-declaration \
        -Werror=unsequenced -Werror=int-conversion -Werror=return-type -Werror=uninitialized \
        "$@" -DNON_MATCHING -DVERSION_US_REV1 -D_LANGUAGE_C -DF3DEX_GBI_2 \
        -include "$here/../../shim/boot/native.h" -I"$here/../../shim/boot" -I"$source/include" -- < "$work/units"
    LC_ALL=C sort -T "$out" -u "$out"/records.* > "$out/signatures"
    awk -f "$here/abi.awk" "$out/signatures"
    printf 'ABI %s-bit: %s units passed\n' "$bits" "$(tr -cd '\000' < "$work/units" | wc -c)"
done
