/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Screen 25, the Quickmatch notice. See mwui_screen_notice.h. */
#include "mwui_screen_notice.h"

static const MwuiNode k_lines[MWUI_NOTICE_MAX_LINES] = {
    {.kind = MWUI_LABEL, .text_key = "notice.line0"},
    {.kind = MWUI_LABEL, .text_key = "notice.line1"},
    {.kind = MWUI_LABEL, .text_key = "notice.line2"},
    {.kind = MWUI_LABEL, .text_key = "notice.line3"},
    {.kind = MWUI_LABEL, .text_key = "notice.line4"},
    {.kind = MWUI_LABEL, .text_key = "notice.line5"},
    {.kind = MWUI_LABEL, .text_key = "notice.line6"},
    {.kind = MWUI_LABEL, .text_key = "notice.line7"},
};

MwuiNode mwui_screen_notice(int lines)
{
    if (lines < 1)
        lines = 1;
    if (lines > MWUI_NOTICE_MAX_LINES)
        lines = MWUI_NOTICE_MAX_LINES;
    return (MwuiNode){.kind = MWUI_PANEL,
                      .id = MWUI_NOTICE_SCREEN,
                      .skin = MWUI_SKIN_PANEL,
                      .min_w = MWUI_NOTICE_PANEL_W,
                      .children = k_lines,
                      .child_count = lines};
}

bool mwui_screen_notice_view(int lines, const MwuiTheme *theme, MwuiRect window, float scale, MwuiRect *view)
{
    const MwuiNode root = mwui_screen_notice(lines);
    float w, h;
    if (!view || !mwui_measure(&root, theme, scale, &w, &h))
        return false;
    const float x = (window.x0 + window.x1 - w) * 0.5f;
    const float y = (window.y0 + window.y1 - h) * 0.5f;
    *view = (MwuiRect){x, y, x + w, y + h};
    return true;
}
