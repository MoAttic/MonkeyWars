#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
cd "$(dirname "$0")/../.."
cc=$1
work=$2
shift 2
mkdir -p "$work"
base='-msse2 -mfpmath=sse -fno-omit-frame-pointer'
for option do
    case "$option" in
        --m32) base="-m32 $base" ;;
        --sanitize) base="$base -fsanitize=address,undefined -fno-sanitize-recover=undefined" ;;
        *) exit 2 ;;
    esac
done
game='-std=gnu89 -fno-strict-aliasing -fwrapv -DNON_MATCHING -DVERSION_US_REV1 -D_LANGUAGE_C -DF3DEX_GBI_2 -include shim/boot/native.h -Ishim/boot
-Wno-error=incompatible-pointer-types -Wno-error=int-conversion -Wno-error=incompatible-function-pointer-types'
for level in -O0 -O2; do
    # Test doubles need the host's stddef.h even for a 32-bit build.
    "$cc" "$level" -g $base -Wall -Wextra -Werror -c tests/turret_track/stubs.c -o "$work/stubs.o"
    "$cc" "$level" -g $base $game -isystem code/game/include -Wall -Wextra -Werror \
        -c tests/turret_track/test_turret_track.c -o "$work/test.o"
    set -- "$work/test.o" "$work/stubs.o"
    for unit in ENEMIES/TURRETAI/TURRET_TRACKTARGET ENEMIES/TURRETAI/TURRETAI BARREL/BARREL_GETSIGNEDANGLETOPOINT; do
        obj="$work/${unit##*/}.o"
        "$cc" "$level" -g $base $game -Icode/game/include -w -c "code/game/src/AI/$unit.c" -o "$obj"
        set -- "$@" "$obj"
    done
    "$cc" $base "$@" -o "$work/test$level" -lm
    result=$("$work/test$level")
    test "$result" = ok
done
