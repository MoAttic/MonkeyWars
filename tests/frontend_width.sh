#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Guest heap sizes must agree across host widths, and the Controller Pak idle
# panel is skipped for a seat without a device across both host widths.
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
preprocess() {
    src=$1
    version=$2
    shift 2
    gcc "-m$width" -E -P -DNON_MATCHING "-D$version" -D_LANGUAGE_C -DF3DEX_GBI_2 \
        -include shim/boot/native.h -Ishim/boot -Icode/game/include -Ishim -Icode "$@" "code/game/src/$src" >"$tmp/unit"
}
heap() {
    for width in 32 64; do
        preprocess "UI/TSMOS/TSMOS/$1" "$2"
        value=$(sed -n 's/.*ESmem_InitializeFrameHeaps([[:space:]]*\([0-9a-fA-FxX]*\)[[:space:]]*)[[:space:]]*;.*/\1/p' "$tmp/unit")
        test -n "$value"
        printf '%d\n' "$value" >"$tmp/$width"
    done
    cmp "$tmp/32" "$tmp/64"
}
case "$1" in
    heap)
        heap TSMOS.c VERSION_US_REV1
        heap TSMOS_INITIALIZEEUROPEANFRONTEND.c VERSION_EU ;;
    widget)
        for width in 32 64; do
            preprocess FRONTEND/WIDGET/WIDGET_DRAWTEXTWIDGET.c VERSION_US_REV1
            awk '
                /void Widget_DrawWidget\(DraftWidget \*widget, sm_dldc args\) \{/ { inside=1; found=1 }
                inside && /pakIdlePanelOfUnpluggedSeat\(widget\)/ { skip=1 }
                /^}/ { inside=0 }
                END { exit (!found || !skip) }
            ' "$tmp/unit"
        done ;;
    *) exit 2 ;;
esac
