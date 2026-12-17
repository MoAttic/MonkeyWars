#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Verify the killed-by screen's respawn prompt draws the menu language's any button
# words centred in menu font style 5 and vertically centres across 1..4 player viewports.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
CC="${1:-${CC:-cc}}"
SRC="$ROOT/code/game/src/MENU/ITEMS/PLAYER/PLAYER_DRAWPULSINGMENUSPRITE.c"

if grep -Fq 'n64c_native_ui_submit_prompt_icon' "$SRC"; then
    echo "respawn prompt submits a fixed reference size icon" >&2; exit 1
fi
if grep -Eq '(^|[^0-9])320[[:space:]]*,[[:space:]]*240([^0-9]|$)' "$SRC"; then
    echo "a fixed 320x240 reference is back" >&2; exit 1
fi
if grep -Fq 'PRESS ANY BUTTON' "$SRC" || grep -Eq 'spriteResource[[:space:]]*==' "$SRC"; then
    echo "the prompt is an English literal or picked by its sprite id" >&2; exit 1
fi
grep -Fq 'n64c_frontend_any_button_prompt()' "$SRC" || { echo "prompt does not read the menu language's words" >&2; exit 1; }
grep -Fq 'RESPAWN_PROMPT_STYLE = 5' "$SRC" && grep -Fq '&g_menuFontStyles[styleIndex]' "$SRC" || {
    echo "prompt does not use menu font style 5" >&2; exit 1
}
if grep -Fq '&g_menuFontStyles[0]' "$SRC"; then
    echo "prompt still uses wide menu font style 0" >&2; exit 1
fi
if grep -Fq 'g_creditsTextDrawingEnabled = 1' "$SRC"; then
    echo "prompt forces credits tile mode 1" >&2; exit 1
fi
grep -Fq 'fontInfo->kind' "$SRC" || { echo "prompt does not follow fontInfo->kind" >&2; exit 1; }
grep -Eq 'Onscrn_DrawText\([^;]*,[[:space:]]*1,[[:space:]]*' "$SRC" || {
    echo "prompt text is not drawn centred" >&2; exit 1
}
grep -Fq 'Player_IsAnyButtonPressed(profile->pressedButtons)' "$SRC" || {
    echo "respawn menu does not take any button" >&2; exit 1
}
grep -Fq 'view->y, view->height' "$SRC" || {
    echo "prompt is not placed from viewport rectangle" >&2; exit 1
}

awk '
index($0, "Player_GetRespawnPromptAnchor") { on = 1 }
on {
    if (index($0, "Onscrn_DrawText(prompt")) { on = 0; exit }
    if (index($0, "drop")) { print "prompt placement still uses fixed drop" > "/dev/stderr"; exit 1 }
}
' "$SRC"

TMP=$(mktemp -d "${TMPDIR:-/tmp}/respawn-prompt.XXXXXX")
trap 'rm -rf "$TMP"' EXIT

cat > "$TMP/anchor.c" <<'EOF'
#include "COMMON/MENU_ITEM_METRICS.H"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    const int heights[] = {480, 720};
    const int widths[] = {640, 1280};
    const int players[] = {1, 2, 3, 4};
    int count = 0;
    for (int a = 0; a < 2; a++) {
        for (int p = 0; p < 4; p++) {
            int n = players[p];
            for (int v = 0; v < n; v++) {
                int rows = (n == 1) ? 1 : 2;
                int h = heights[a] / rows;
                int top = (n == 2 ? v : (n == 1 ? 0 : v / 2)) * h;
                int line = h / 12;
                CItemInfo c = { .left = (s16)(widths[a] / 2) };
                s16 cx, t;
                int middle;
                Player_GetRespawnPromptAnchor(&c, (f32)top, (f32)h, 0.0f, (f32)line, &cx, &t);
                middle = t + line / 2;
                if (abs(middle - (top + h / 2)) > 1) {
                    fprintf(stderr, "prompt not vertically centred: a=%d n=%d v=%d top=%d h=%d mid=%d\n",
                            a, n, v, top, h, middle);
                    return 1;
                }
                count++;
            }
        }
    }
    if (count != 20) return 1;
    puts("respawn prompt: ok");
    return 0;
}
EOF

"$CC" -I "$ROOT/code/game/include" -o "$TMP/anchor" "$TMP/anchor.c"
"$TMP/anchor"
