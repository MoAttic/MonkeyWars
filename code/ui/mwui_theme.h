/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shared C theme table of the declarative menu UI. One struct names every 9 rect texture a menu skin uses (its pack
 * path, source size and four insets), every color and every spacing number. A menu node names a skin and a color by id and
 * never writes a pixel size, an inset or a color itself, so the look of every screen changes in this one table.
 *
 * Pure C, no SDL, no GL, no file reads. The textures are the ROM's own art, installed as editable pack PNGs, so the table
 * holds their pack paths and sizes and the renderer loads them. mwui_theme_audit is the Artist audit: it answers the list
 * of defects of a theme table, and the unit test runs it on the shared table. */
#ifndef MWUI_THEME_H
#define MWUI_THEME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The one width of every page under Options, in design units of the 426 by 240 design. */
#define MWUI_SUBPAGE_W 260.0f
/* The room in design units under the title and tab selector of such a page. The gap of the theme stands on both sides. */
#define MWUI_SUBPAGE_HEAD_GAP 4.0f
/* The room in design units above the actions that end a menu, on every menu: the one that leads on, as CONTINUE, and GO BACK right
 * under it. With the gap of the theme it sets them 56 pixels of a picture 1080 high farther down than the next row would stand, as
 * STEEL_ACTIONS_CLEAR does on the pages of the menu grid. */
#define MWUI_ACTIONS_GAP 10.4f

/* The skins a node can wear. MWUI_SKIN_NONE draws no texture. */
typedef enum {
    MWUI_SKIN_NONE = 0,
    MWUI_SKIN_BUTTON,
    MWUI_SKIN_BUTTON_FOCUS,
    MWUI_SKIN_FOCUS_BAR,    /* the highlight bar drawn under a focused row, a 9 rect whose edges tile */
    MWUI_SKIN_SCROLL_TRACK,
    MWUI_SKIN_CONSOLE,      /* the console drawer: side edges and a bottom lip, flush with the top of the window */
    MWUI_SKIN_CONSOLE_GRIP, /* the grip bar centred in the console's bottom lip, drawn at its own size */
    MWUI_SKIN_FRAME_INSET,  /* the 14 texel inset frame a loadout bay wears inside its backdrop */
    MWUI_SKIN_SOCKET,       /* the 10 texel rectangular keycap socket of the Bindings page */
    MWUI_SKIN_SIDEBAR,      /* the Trial Catalog sidebar with its 20 texel diagonal bevel */
    MWUI_SKIN_BACKDROP,     /* the dark steel Bayer gradient every loadout bay shares, one column of tiles */
    MWUI_SKIN_PAUSE_BACKING, /* the pause panel's black backing: 1 by 2 texels, alpha 0x38 on top and 0x49 below */
    MWUI_SKIN_COUNT
} MwuiSkin;

typedef enum {
    MWUI_COLOR_TEXT = 0,
    MWUI_COLOR_TEXT_FOCUS,
    MWUI_COLOR_TEXT_DISABLED,
    MWUI_COLOR_TEXT_SHADOW,
    MWUI_COLOR_TEXT_SUBTLE,
    MWUI_COLOR_BACKDROP_DIM,
    MWUI_COLOR_RIM,
    MWUI_COLOR_FADE, /* the cover the scene fades to and from, opaque black */
    MWUI_COLOR_ROW,          /* the tint of a menu row's gold glyphs: white at the archive's idle row alpha */
    MWUI_COLOR_ROW_FOCUS,    /* the same glyphs under the focus: white at the archive's highlighted row alpha */
    MWUI_COLOR_ROW_DISABLED, /* the same glyphs of a row the screen greys: the idle alpha at half */
    MWUI_COLOR_PAUSE_TINT,     /* black over the whole target of a pause screen, at the measured native alpha */
    MWUI_COLOR_PAUSE_TEXT,     /* the tint of a pause row, white: the gold is in the archive glyphs */
    MWUI_COLOR_PAUSE_TEXT_DISABLED, /* the tint 0xE8DABC at alpha 160 of a pause row the game switched off */
    MWUI_COLOR_PAUSE_FOCUS,    /* the transparent white box under the focused pause row */
    MWUI_COLOR_GOLD,        /* the gold of the lines and tick boxes the archive draws as fills. Never a line around an option */
    MWUI_COLOR_GLASS_TEXT,       /* the words of a row of glass */
    MWUI_COLOR_GLASS_TEXT_FOCUS, /* the words of the focused row of glass */
    MWUI_COLOR_GLASS_TEXT_DISABLED, /* the words of a row of glass the screen greys */
    MWUI_COLOR_REFUSAL, /* the tint of white glyphs that say why a page refuses to go on */
    MWUI_COLOR_COUNT
} MwuiColor;

/* One 9 rect texture: where the pack keeps it, its size in source texels and the four insets that cut it. texel is the
 * design units one source texel covers, 0 for one: a skin cut finer than the design grid has a texel below one, so the
 * layout keeps its corners at a fixed share of the window at every resolution. */
typedef struct {
    const char *pack_path;
    int width, height;
    int inset_left, inset_right, inset_top, inset_bottom;
    float texel;
    int tile; /* MWUI_TILE_* bits: which cells repeat at one texel to one texel pitch instead of stretching */
} MwuiSkinSpec;

/* The border pad of a container that wears a skin, in design units across and down. 0 on an axis takes the theme's pad. */
typedef struct {
    float x, y;
} MwuiSkinPad;

/* An edge cell repeats along its length, so a dithered strip is never stretched. The centre cell repeats across. */
enum { MWUI_TILE_EDGES = 1, MWUI_TILE_CENTRE_X = 2, MWUI_TILE_CENTRE_Y = 4 };

/* The design units of the metallic frame's texel. A corner is 18 texels, so on a 240 row design it is 4 rows: 12 px at 720
 * lines and 18 px at 1080 lines, 1/60 of the window height at every size. */
#define MWUI_FRAME_TEXEL (4.0f / 18.0f)

/* The look of a pane of glass. A table holds the value at the middle of each sixth of the pane, from its top to its foot. */
enum { MWUI_GLASS_STEPS = 6 };
typedef struct {
    float keep[MWUI_GLASS_STEPS]; /* the share of the stone's light that shows through */
    float more[MWUI_GLASS_STEPS]; /* what the deepest static adds to that share */
    float warm_left[MWUI_GLASS_STEPS]; /* the share of its warm light the glass has left at the deepest static */
    float light[3];               /* the warm light of the upper part of a band: red, green and blue of 255 */
    float dim[3];                 /* the light of its dark part */
    float over;                   /* the share the dark part takes from the words */
    float pitch;                  /* the height of a band in design units */
    float dark;                   /* the share of a band that is dark */
    float edge;                   /* the design units a pane clears over at each edge */
} MwuiGlass;

/* The design units one source texel of a skin covers. */
static inline float mwui_skin_texel(const MwuiSkinSpec *spec)
{
    return spec->texel > 0.0f ? spec->texel : 1.0f;
}

/* Spacing in design units. The layout multiplies each by the one uniform scale of the window. */
typedef struct {
    float pad;       /* between a panel's border and its children */
    float gap;       /* between two siblings in a box */
    float row_h;     /* the height of a label, button or slider row */
    float caption_h; /* the height of a line of a notice: with the gap, the line pitch of the archive's notices */
    float compact_h; /* the height of a row of a page under Options: its words at their full size and a little air */
    float slider_w;  /* the least width of a slider */
    float scroll_w;  /* the width of a scroll bar */
    float panel_min_w; /* the least width of a centred panel, in design units of the 426 by 240 design */
    float panel_max_w; /* the widest a centred panel grows, in the same units */
    float font_px;     /* the design units one archive font pixel covers in a menu row */
    float glass_font_px; /* the same in a row of glass */
} MwuiSpacing;

typedef struct {
    const char *name;
    float design_w, design_h; /* the design units of the window every screen is laid for: both above zero */
    MwuiSkinSpec skin[MWUI_SKIN_COUNT];
    MwuiSkinPad skin_pad[MWUI_SKIN_COUNT]; /* the pad a container wearing the skin keeps, 0 for the theme's pad */
    uint32_t color[MWUI_COLOR_COUNT]; /* 0xAARRGGBB */
    MwuiSpacing spacing;
    MwuiGlass glass;
} MwuiTheme;

/* The one theme table every screen reads. */
const MwuiTheme *mwui_theme_shared(void);

/* The skin spec of an id, or NULL for MWUI_SKIN_NONE and an id out of range. */
const MwuiSkinSpec *mwui_theme_skin(const MwuiTheme *theme, MwuiSkin skin);

/* The Artist audit. Writes one line per defect into report (when not NULL, always NUL ended, cut at capacity) and returns
 * the defect count. A clean table answers 0. It checks that each skin has a pack path and a size, that its insets are not
 * negative and leave a centre, that no two skins share a pack path, that every color is visible, that the focus color
 * differs from the plain one, that every spacing number is above zero, that the panel width range is not inverted and that
 * the glass keeps between none and all of the stone. */
int mwui_theme_audit(const MwuiTheme *theme, char *report, int capacity);

#ifdef __cplusplus
}
#endif

#endif
