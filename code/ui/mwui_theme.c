/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shared theme table and its audit. See mwui_theme.h. */
#include "mwui_theme.h"
#include <stdio.h>
#include <string.h>

static const MwuiTheme k_shared = {
    .name = "monkeywars",
    /* Sixteen by nine at the 240 row grid the frame texel is cut for. */
    .design_w = 426.0f,
    .design_h = 240.0f,
    .skin =
        {
            /* The metallic frame every menu screen wears: 16 texel corners and edges, a 32 texel strip between them that
             * tiles at one texel to one texel, a 64 texel square. */
            [MWUI_SKIN_PANEL] = {"images/ui/frame.png", 64, 64, 16, 16, 16, 16, MWUI_FRAME_TEXEL, MWUI_TILE_EDGES},
            /* The console drawer: 14 texel side edges, a 15 texel lip, no top edge. */
            [MWUI_SKIN_CONSOLE] = {"images/ui/console.png", 36, 40, 14, 14, 0, 15, MWUI_FRAME_TEXEL, 0},
            [MWUI_SKIN_CONSOLE_GRIP] = {"images/ui/console_grip.png", 40, 3, 0, 0, 0, 0, MWUI_FRAME_TEXEL, 0},
            [MWUI_SKIN_FRAME_INSET] = {"images/ui/frame_inset.png", 60, 60, 14, 14, 14, 14, MWUI_FRAME_TEXEL, MWUI_TILE_EDGES},
            [MWUI_SKIN_SOCKET] = {"images/ui/socket.png", 36, 36, 10, 10, 10, 10, MWUI_FRAME_TEXEL, MWUI_TILE_EDGES},
            [MWUI_SKIN_SIDEBAR] = {"images/ui/sidebar.png", 80, 80, 20, 20, 20, 20, MWUI_FRAME_TEXEL, MWUI_TILE_EDGES},
            /* One column of 8 texel tiles, 1080 texels tall: the whole design height at one texel to one pixel at 1080 lines. */
            [MWUI_SKIN_BACKDROP] = {"images/ui/backdrop.png", 8, 1080, 0, 0, 0, 0, MWUI_FRAME_TEXEL, MWUI_TILE_CENTRE_X},
            /* Two dark texel rows and two clear rows: a 4 texel pitch, 4 px at 1080 lines, edge to edge. */
            [MWUI_SKIN_SCANLINES] = {"images/ui/scanlines.png", 4, 4, 0, 0, 0, 0, MWUI_FRAME_TEXEL, MWUI_TILE_CENTRE_Y},
            /* The three wallpapers: 256 texel squares that repeat both ways, edge to edge. */
            [MWUI_SKIN_ROCK] = {"images/ui/rock.png", 256, 256, 0, 0, 0, 0, MWUI_FRAME_TEXEL,
                                MWUI_TILE_CENTRE_X | MWUI_TILE_CENTRE_Y},
            [MWUI_SKIN_OBSIDIAN] = {"images/ui/obsidian.png", 256, 256, 0, 0, 0, 0, MWUI_FRAME_TEXEL,
                                    MWUI_TILE_CENTRE_X | MWUI_TILE_CENTRE_Y},
            [MWUI_SKIN_GLASS] = {"images/ui/glass.png", 64, 64, 0, 0, 0, 0, MWUI_FRAME_TEXEL,
                                 MWUI_TILE_CENTRE_X | MWUI_TILE_CENTRE_Y},
            [MWUI_SKIN_BUTTON] = {"images/ui/button.png", 48, 24, 8, 8, 4, 4, 0.0f, 0},
            [MWUI_SKIN_BUTTON_FOCUS] = {"images/ui/button_focus.png", 48, 24, 8, 8, 4, 4, 0.0f, 0},
            [MWUI_SKIN_SLIDER_TRACK] = {"images/ui/slider_track.png", 68, 12, 2, 2, 0, 0, 0.0f, 0},
            [MWUI_SKIN_SLIDER_FILL] = {"images/ui/slider_fill.png", 64, 12, 2, 2, 0, 0, 0.0f, 0},
            [MWUI_SKIN_SCROLL_TRACK] = {"images/ui/scroll_track.png", 12, 32, 0, 0, 6, 6, 0.0f, 0},
            [MWUI_SKIN_TAB] = {"images/ui/tab.png", 48, 24, 8, 8, 4, 0, 0.0f, 0},
        },
    .color =
        {
            [MWUI_COLOR_TEXT] = 0xFFE8E0D0u,
            [MWUI_COLOR_TEXT_FOCUS] = 0xFFFFD060u,
            [MWUI_COLOR_TEXT_DISABLED] = 0xFF808080u,
            [MWUI_COLOR_TEXT_SHADOW] = 0xC0000000u,
            [MWUI_COLOR_BACKDROP_DIM] = 0x80000000u,
            [MWUI_COLOR_RIM] = 0xFFDA9822u, /* the Artist's inner trim gold */
        },
    /* Spacing in design units of the page: panel padding, row slot, row gap and the slider frame width. */
    .spacing = {.pad = 8.0f, .gap = 3.0f, .row_h = 12.0f, .slider_w = 68.0f, .scroll_w = 8.0f},
};

const MwuiTheme *mwui_theme_shared(void)
{
    return &k_shared;
}

const MwuiSkinSpec *mwui_theme_skin(const MwuiTheme *theme, MwuiSkin skin)
{
    if (!theme || skin <= MWUI_SKIN_NONE || skin >= MWUI_SKIN_COUNT)
        return NULL;
    return &theme->skin[skin];
}

typedef struct {
    char *buf;
    int cap;
    int len;
    int defects;
} Report;

static void defect(Report *r, const char *fmt, const char *a, const char *b)
{
    r->defects++;
    if (!r->buf || r->cap <= 0 || r->len >= r->cap - 1)
        return;
    const int n = snprintf(r->buf + r->len, (size_t)(r->cap - r->len), fmt, a, b);
    if (n > 0)
        r->len = n >= r->cap - r->len ? r->cap - 1 : r->len + n;
}

static const char *const k_skin_names[MWUI_SKIN_COUNT] = {"none",         "panel",        "button", "button_focus",
                                                          "slider_track", "slider_fill", "scroll_track", "tab",
                                                          "console",      "console_grip", "frame_inset", "socket",
                                                          "sidebar",      "backdrop",     "scanlines",
                                                          "rock",         "obsidian",     "glass"};
static const char *const k_color_names[MWUI_COLOR_COUNT] = {"text", "text_focus", "text_disabled", "text_shadow",
                                                            "backdrop_dim", "rim"};

int mwui_theme_audit(const MwuiTheme *theme, char *report, int capacity)
{
    Report r = {report, capacity, 0, 0};
    if (report && capacity > 0)
        report[0] = '\0';
    if (!theme) {
        defect(&r, "theme: missing%s%s\n", "", "");
        return r.defects;
    }
    if (!theme->name || !theme->name[0])
        defect(&r, "theme: no name%s%s\n", "", "");
    if (!(theme->design_w > 0.0f) || !(theme->design_h > 0.0f))
        defect(&r, "theme: no design size%s%s\n", "", "");
    for (int i = MWUI_SKIN_PANEL; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *s = &theme->skin[i];
        const char *name = k_skin_names[i];
        if (!s->pack_path || !s->pack_path[0]) {
            defect(&r, "skin %s: no pack path%s\n", name, "");
            continue;
        }
        if (s->width <= 0 || s->height <= 0)
            defect(&r, "skin %s: no source size%s\n", name, "");
        if (s->inset_left < 0 || s->inset_right < 0 || s->inset_top < 0 || s->inset_bottom < 0)
            defect(&r, "skin %s: negative inset%s\n", name, "");
        if (!(s->texel >= 0.0f))
            defect(&r, "skin %s: negative texel%s\n", name, "");
        if (s->inset_left + s->inset_right >= s->width || s->inset_top + s->inset_bottom >= s->height)
            defect(&r, "skin %s: insets leave no centre%s\n", name, "");
        for (int j = MWUI_SKIN_PANEL; j < i; j++)
            if (theme->skin[j].pack_path && strcmp(theme->skin[j].pack_path, s->pack_path) == 0)
                defect(&r, "skin %s: shares a pack path with %s\n", name, k_skin_names[j]);
    }
    for (int i = 0; i < MWUI_COLOR_COUNT; i++)
        if ((theme->color[i] >> 24) == 0)
            defect(&r, "color %s: fully transparent%s\n", k_color_names[i], "");
    if (theme->color[MWUI_COLOR_TEXT] == theme->color[MWUI_COLOR_TEXT_FOCUS])
        defect(&r, "color text_focus: same as text%s%s\n", "", "");
    const MwuiSpacing *sp = &theme->spacing;
    if (!(sp->pad > 0.0f))
        defect(&r, "spacing pad: not above zero%s%s\n", "", "");
    if (!(sp->gap > 0.0f))
        defect(&r, "spacing gap: not above zero%s%s\n", "", "");
    if (!(sp->row_h > 0.0f))
        defect(&r, "spacing row_h: not above zero%s%s\n", "", "");
    if (!(sp->slider_w > 0.0f))
        defect(&r, "spacing slider_w: not above zero%s%s\n", "", "");
    if (!(sp->scroll_w > 0.0f))
        defect(&r, "spacing scroll_w: not above zero%s%s\n", "", "");
    return r.defects;
}
