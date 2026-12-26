/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shared theme table and its audit. See mwui_theme.h. */
#include "mwui_theme.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const MwuiTheme k_shared = {
    .name = "monkeywars",
    /* Sixteen by nine at the 240 row grid the frame texel is cut for. */
    .design_w = 426.0f,
    .design_h = 240.0f,
    .skin =
        {
            /* The console drawer: 14 texel side edges, a 15 texel lip, no top edge. */
            [MWUI_SKIN_CONSOLE] = {"textures/ui/console.png", 36, 40, 14, 14, 0, 15, MWUI_FRAME_TEXEL, 0},
            [MWUI_SKIN_CONSOLE_GRIP] = {"textures/ui/console_grip.png", 40, 3, 0, 0, 0, 0, MWUI_FRAME_TEXEL, 0},
            [MWUI_SKIN_FRAME_INSET] = {"textures/ui/frame_inset.png", 60, 60, 14, 14, 14, 14, MWUI_FRAME_TEXEL, MWUI_TILE_EDGES},
            [MWUI_SKIN_SOCKET] = {"textures/ui/socket.png", 36, 36, 10, 10, 10, 10, MWUI_FRAME_TEXEL, MWUI_TILE_EDGES},
            [MWUI_SKIN_SIDEBAR] = {"textures/ui/sidebar.png", 80, 80, 20, 20, 20, 20, MWUI_FRAME_TEXEL, MWUI_TILE_EDGES},
            /* One column of 8 texel tiles, 1080 texels tall: the whole design height at one texel to one pixel at 1080 lines. */
            [MWUI_SKIN_BACKDROP] = {"textures/ui/backdrop.png", 8, 1080, 0, 0, 0, 0, MWUI_FRAME_TEXEL, MWUI_TILE_CENTRE_X},
            [MWUI_SKIN_BUTTON] = {"textures/ui/button.png", 48, 24, 8, 8, 4, 4, 0.5f, 0},
            [MWUI_SKIN_BUTTON_FOCUS] = {"textures/ui/button_focus.png", 48, 24, 8, 8, 4, 4, 0.5f, 0},
            /* The highlight bar under a focused row: a 12 texel strip, so one texel is half a design unit of the row. */
            [MWUI_SKIN_FOCUS_BAR] = {"textures/ui/focus_bar.png", 48, 12, 8, 8, 4, 4, 0.5f, MWUI_TILE_EDGES},
            [MWUI_SKIN_SLIDER_TRACK] = {"textures/ui/slider_track.png", 68, 12, 2, 2, 2, 2, 0.5f, 0},
            [MWUI_SKIN_SLIDER_FILL] = {"textures/ui/slider_fill.png", 64, 12, 2, 2, 2, 2, 0.5f, 0},
            [MWUI_SKIN_SCROLL_TRACK] = {"textures/ui/scroll_track.png", 12, 32, 0, 0, 6, 6, 0.5f, 0},
            /* The black backing of the pause rows: one texel across, two down, stretched over the rows box and its pad. */
            [MWUI_SKIN_PAUSE_BACKING] = {"textures/ui/pause_backing.png", 1, 2, 0, 0, 0, 0, 0.0f, 0},
        },
    /* The cartridge fits the backing 6 grid columns and 5 grid rows past the rows (native_options.c, the pause backing pad
     * of the archive build) on its 284 by 222 grid. In the 426 by 240 design that is 6 * 426 / 284 = 9.0 across and
     * 5 * 240 / 222 = 5.4 down. */
    .skin_pad = {[MWUI_SKIN_PAUSE_BACKING] = {9.0f, 5.4f}},
    .color =
        {
            [MWUI_COLOR_TEXT] = 0xFF94682Cu,
            [MWUI_COLOR_TEXT_FOCUS] = 0xFFC89434u,
            [MWUI_COLOR_TEXT_DISABLED] = 0xFF7A6848u,
            [MWUI_COLOR_TEXT_SHADOW] = 0xA0000000u,
            [MWUI_COLOR_TEXT_SUBTLE] = 0xFFBAB4A4u,
            [MWUI_COLOR_BACKDROP_DIM] = 0x80000000u,
            [MWUI_COLOR_RIM] = 0xFFDA9822u,
            [MWUI_COLOR_FADE] = 0xFF000000u,
            /* The gold of a row is in the normal glyph bank. The archive's lists draw it at alpha 200 on the highlighted item
             * and at alpha 100 on the others, and a greyed row halves its 100. */
            [MWUI_COLOR_ROW] = 0x64FFFFFFu,
            [MWUI_COLOR_ROW_FOCUS] = 0xC8FFFFFFu,
            [MWUI_COLOR_ROW_DISABLED] = 0x32FFFFFFu,
            /* Measured on a native frame: the archive's panel 59 corners are alpha 200 and the panel alpha of 127 of 255
             * scales them, so the match keeps 0.61 of its light. */
            [MWUI_COLOR_PAUSE_TINT] = 0x63000000u,
            /* The gold of the pause text is in the archive glyph bitmaps, so the tint is white. */
            [MWUI_COLOR_PAUSE_TEXT] = 0xFFFFFFFFu,
            [MWUI_COLOR_PAUSE_TEXT_DISABLED] = 0xA0E8DABCu,
            [MWUI_COLOR_PAUSE_FOCUS] = 0x15FFFFFFu,
            [MWUI_COLOR_GOLD] = 0xFFEE9C00u,
            /* The words of the glass, measured on the original. */
            [MWUI_COLOR_GLASS_TEXT] = 0xFF7F5612u,
            [MWUI_COLOR_GLASS_TEXT_FOCUS] = 0xFFC28209u,
            /* A greyed row of the archive draws half as strong as an idle one. */
            [MWUI_COLOR_GLASS_TEXT_DISABLED] = 0x687F5612u,
            [MWUI_COLOR_REFUSAL] = 0xFFFF4322u,
        },
    /* Spacing in design units of the page: panel padding, row slot, row gap, the notice line (14.25 with the gap, the 64
     * pixel pitch of a native frame at 1920 by 1080), the slider frame width, the scroll bar, the
     * width range of a centred panel and the font pixel. One font pixel is one column of the archive's 284 column grid,
     * which covers the 4:3 middle of the design: 240 * 4 / 3 / 284. A row of glass draws it 1.12 times larger. */
    .spacing = {.pad = 8.0f,
                .gap = 2.0f,
                .row_h = 15.0f,
                .caption_h = 12.25f,
                .slider_w = 78.0f,
                .scroll_w = 8.0f,
                .panel_min_w = 180.0f,
                .panel_max_w = 340.0f,
                .font_px = 320.0f / 284.0f,
                .glass_font_px = 1.12f * 320.0f / 284.0f},
    /* Measured frame by frame on the original in an emulator, on 1632 bands of 14 panes and on one burst of static: a pane is
     * dark at its top and clears toward its foot, a band is 20.75 pixels of a picture 1900 high and half of each is dark, and
     * the edge clears over one pixel of its 480 lines. Static halves the warm light and lets more stone through at the foot. */
    .glass = {.keep = {0.18f, 0.22f, 0.31f, 0.36f, 0.48f, 0.53f},
              .more = {0.045f, 0.087f, 0.128f, 0.154f, 0.147f, 0.212f},
              .warm_left = {0.465f, 0.539f, 0.507f, 0.489f, 0.532f, 0.541f},
              .light = {36.0f, 24.0f, 6.0f},
              .dim = {5.0f, 5.0f, 5.0f},
              .over = 0.1f,
              .pitch = 240.0f * 20.75f / 1900.0f,
              .dark = 0.5f,
              .edge = 240.0f / 480.0f},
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

/* A size the layout can use: finite and above zero. */
static int positive(float v)
{
    return isfinite(v) && v > 0.0f;
}

/* A length the layout can add: finite and not below zero. */
static int not_negative(float v)
{
    return isfinite(v) && v >= 0.0f;
}

static const char *const k_skin_names[MWUI_SKIN_COUNT] = {
    "none",    "button",     "button_focus", "focus_bar", "slider_track", "slider_fill",
    "scroll_track", "console",     "console_grip", "frame_inset", "socket",     "sidebar",
    "backdrop", "pause_backing"};
static const char *const k_color_names[MWUI_COLOR_COUNT] = {"text", "text_focus", "text_disabled", "text_shadow",
                                                            "text_subtle", "backdrop_dim", "rim", "fade",
                                                            "row", "row_focus", "row_disabled",
                                                            "pause_tint", "pause_text", "pause_text_disabled",
                                                            "pause_focus", "gold", "glass_text", "glass_text_focus",
                                                            "glass_text_disabled", "refusal"};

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
    if (!positive(theme->design_w) || !positive(theme->design_h))
        defect(&r, "theme: no design size%s%s\n", "", "");
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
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
        if (!not_negative(s->texel))
            defect(&r, "skin %s: negative texel%s\n", name, "");
        /* Summed wide: two insets of a bad table can pass the range of an int. */
        if ((long long)s->inset_left + s->inset_right >= s->width || (long long)s->inset_top + s->inset_bottom >= s->height)
            defect(&r, "skin %s: insets leave no centre%s\n", name, "");
        for (int j = MWUI_SKIN_NONE + 1; j < i; j++)
            if (theme->skin[j].pack_path && strcmp(theme->skin[j].pack_path, s->pack_path) == 0)
                defect(&r, "skin %s: shares a pack path with %s\n", name, k_skin_names[j]);
    }
    for (int i = 0; i < MWUI_COLOR_COUNT; i++)
        if ((theme->color[i] >> 24u) == 0)
            defect(&r, "color %s: fully transparent%s\n", k_color_names[i], "");
    /* The tint lies over a live match: opaque hides the match and clear is no tint, so both are refused. */
    if ((theme->color[MWUI_COLOR_PAUSE_TINT] >> 24u) == 0xFFu)
        defect(&r, "color pause_tint: fully opaque%s%s\n", "", "");
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++)
        if (!not_negative(theme->skin_pad[i].x) || !not_negative(theme->skin_pad[i].y))
            defect(&r, "skin %s: negative pad%s\n", k_skin_names[i], "");
    if (theme->color[MWUI_COLOR_TEXT] == theme->color[MWUI_COLOR_TEXT_FOCUS])
        defect(&r, "color text_focus: same as text%s%s\n", "", "");
    const MwuiSpacing *sp = &theme->spacing;
    if (!positive(sp->pad))
        defect(&r, "spacing pad: not above zero%s%s\n", "", "");
    if (!positive(sp->gap))
        defect(&r, "spacing gap: not above zero%s%s\n", "", "");
    if (!positive(sp->row_h))
        defect(&r, "spacing row_h: not above zero%s%s\n", "", "");
    if (!positive(sp->caption_h))
        defect(&r, "spacing caption_h: not above zero%s%s\n", "", "");
    if (!positive(sp->slider_w))
        defect(&r, "spacing slider_w: not above zero%s%s\n", "", "");
    if (!positive(sp->scroll_w))
        defect(&r, "spacing scroll_w: not above zero%s%s\n", "", "");
    if (!positive(sp->panel_min_w))
        defect(&r, "spacing panel_min_w: not above zero%s%s\n", "", "");
    if (!(isfinite(sp->panel_max_w) && sp->panel_max_w >= sp->panel_min_w))
        defect(&r, "spacing panel_max_w: below panel_min_w%s%s\n", "", "");
    if (!positive(sp->font_px))
        defect(&r, "spacing font_px: not above zero%s%s\n", "", "");
    if (!(sp->glass_font_px > 0.0f))
        defect(&r, "spacing glass_font_px: not above zero%s%s\n", "", "");
    const MwuiGlass *glass = &theme->glass;
    for (int i = 0; i < MWUI_GLASS_STEPS; i++)
        if (!(glass->keep[i] > 0.0f) || !(glass->more[i] >= 0.0f) || !(glass->keep[i] + glass->more[i] < 1.0f) ||
            !(glass->warm_left[i] >= 0.0f) || !(glass->warm_left[i] <= 1.0f))
            defect(&r, "glass keep: not between none and all of the light%s%s\n", "", "");
    if (!(glass->pitch > 0.0f) || !(glass->edge > 0.0f) || !(glass->dark > 0.0f) || !(glass->dark < 1.0f) ||
        !(glass->over >= 0.0f) || !(glass->over < 1.0f))
        defect(&r, "glass band: a share or a size out of range%s%s\n", "", "");
    return r.defects;
}
