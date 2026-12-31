/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel parts of the select pages. See steel_tile.h.
 */
#include "ui/screens/steel_tile.h"

#include "ui/archive_art.h"
#include "ui/ui_text.h"

/** The alpha of a solid box. */
enum { SOLID = 255 };
/** The rim of a plate and the light along its top edge, in cells. */
static constexpr float RIM = 0.5f, EDGE = 0.8f;
/** The light along the foot of a tile: how far it stands in from the sides and the foot, and its height. */
static constexpr float FOOT_IN = 1.2f, FOOT_UP = 0.6f, FOOT_HIGH = 0.9f;
/** The border of a tile, as wide as a corner of it in cells. It is cut from the steel of the left console, a texel and a half of that
 * picture to a corner and two to a side, so a side ends in the middle of the clear texel inside and fades into the floor. */
static constexpr float BORDER = 1.4f, BORDER_DEEP = BORDER * 2.0f / 1.5f;
/** The width of the frame of a picked tile. */
static constexpr float FRAME = 0.8f;
/** The word of a name plate and its way to the ends of it. */
static constexpr float WORD_LETTERS = 1.3f, WORD_IN = 1.0f;

/** The colours of the steel, as 0xRRGGBB. */
enum {
    STEEL_RIM = 0x0E0F12,
    STEEL_IDLE = 0x4A4D53,
    STEEL_IDLE_EDGE = 0x74787F,
    STEEL_LIT = 0x767A82,
    STEEL_LIT_EDGE = 0xB4B9C1,
    CUT_IDLE = 0x24262B, /* the floor of a cut with no light behind it */
    FOOT_DARK = 0x1C1D21,
    NAME_FACE = 0x08080A
};
/** The alpha of a name plate, which the portrait shows through. */
enum { NAME_ALPHA = 179 };

/** Mixes two colours, from the first at 0 of 256 to the second at 256. */
static uint32_t mix_rgb(uint32_t from, uint32_t to, uint32_t share) {
    uint32_t mixed = 0;
    for (uint32_t shift = 0; shift < 24; shift += 8) {
        const uint32_t a = from >> shift & 0xFFU, b = to >> shift & 0xFFU;
        mixed |= (a * (256U - share) + b * share) / 256U << shift;
    }
    return mixed;
}

/** Builds a solid box. */
static MwuiNode box(MwuiCells cells, uint32_t rgb) {
    return (MwuiNode){.kind = MWUI_FILL, .rgb = rgb, .alpha = SOLID, .cells = cells};
}

/** Builds an ink in a colour that fills its box. */
static MwuiNode ink(const char *key, MwuiCells cells, uint32_t rgb, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .rgb = rgb, .alpha = alpha, .cells = cells};
}

SteelPaint SteelTile_Paint(SteelFace face) {
    return face == STEEL_FACE_LIT ? (SteelPaint){STEEL_LIT, STEEL_LIT_EDGE} : (SteelPaint){STEEL_IDLE, STEEL_IDLE_EDGE};
}

int SteelTile_BuildPlate(MwuiCells cells, SteelPaint paint, MwuiNode out[STEEL_PLATE_NODES]) {
    const MwuiCells inner = {cells.x + RIM, cells.y + RIM, cells.w - 2.0f * RIM, cells.h - 2.0f * RIM};
    if (!(inner.w > 0.0f) || !(inner.h > EDGE)) {
        return 0;
    }
    out[0] = box(cells, STEEL_RIM);
    out[1] = box(inner, paint.face);
    out[2] = box((MwuiCells){inner.x, inner.y, inner.w, EDGE}, paint.light);
    return STEEL_PLATE_NODES;
}

/** Finds the row of lights along the foot of a part. */
static MwuiCells foot_of(MwuiCells cells) {
    return (MwuiCells){cells.x + FOOT_IN, cells.y + cells.h - RIM - FOOT_UP - FOOT_HIGH, cells.w - 2.0f * FOOT_IN, FOOT_HIGH};
}

/** Builds the border of the 3D view round a box: the gold lip, the foot, the two sides and the corners over their ends. */
static void build_border(MwuiCells at, MwuiNode out[STEEL_BORDER_NODES]) {
    /* the parts of the picture of the console, in its own pixels */
    static const MwuiCells parts[STEEL_BORDER_NODES] = {
        {50.0f, 11.5f, 32.0f, 2.0f}, {50.0f, 91.5f, 32.0f, 2.0f}, {14.5f, 13.0f, 2.0f, 79.0f},  {81.5f, 13.0f, 2.0f, 79.0f},
        {14.5f, 11.5f, 1.5f, 1.5f},  {82.0f, 11.5f, 1.5f, 1.5f},  {14.5f, 92.0f, 1.5f, 1.5f},   {82.0f, 92.0f, 1.5f, 1.5f}};
    const float wide = at.w - 2.0f * BORDER, high = at.h - 2.0f * BORDER;
    const float right = at.x + at.w - BORDER, foot = at.y + at.h - BORDER;
    const MwuiCells boxes[STEEL_BORDER_NODES] = {{at.x + BORDER, at.y, wide, BORDER_DEEP},
                                                 {at.x + BORDER, at.y + at.h - BORDER_DEEP, wide, BORDER_DEEP},
                                                 {at.x, at.y + BORDER, BORDER_DEEP, high},
                                                 {at.x + at.w - BORDER_DEEP, at.y + BORDER, BORDER_DEEP, high},
                                                 {at.x, at.y, BORDER, BORDER},
                                                 {right, at.y, BORDER, BORDER},
                                                 {at.x, foot, BORDER, BORDER},
                                                 {right, foot, BORDER, BORDER}};
    for (int i = 0; i < STEEL_BORDER_NODES; i++) {
        out[i] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_CONSOLE_LEFT, .fit = MWUI_FIT_STRETCH, .alpha = SOLID,
                            .part = parts[i], .cells = boxes[i]};
    }
}

int SteelTile_Build(const SteelTile *tile, MwuiNode out[STEEL_TILE_NODES]) {
    if (!(tile->cells.w > 2.0f * BORDER) || !(tile->cells.h > 2.0f * BORDER)) {
        return 0;
    }
    int count = SteelTile_BuildPlate(tile->cells, SteelTile_Paint(tile->lit ? STEEL_FACE_LIT : STEEL_FACE_IDLE), out);
    if (count == 0) {
        return 0;
    }
    if (tile->glow != 0) {
        /* a light that is off keeps enough of its colour to tell the ammunition */
        out[count++] = box(foot_of(tile->cells), tile->lit ? tile->glow : mix_rgb(FOOT_DARK, tile->glow, 140));
    }
    if (tile->shape != nullptr) {
        const uint32_t behind = tile->glow != 0 ? tile->glow : (uint32_t)STEEL_LIT_EDGE; /* the light a lit cut lets through */
        const uint32_t floor = tile->lit ? mix_rgb(behind, 0xFFFFFF, 90) : (uint32_t)CUT_IDLE;
        /* the icon of a pack may be of any shape, so a cut keeps its proportion */
        out[count] = ink(tile->shape, tile->shape_cells, floor, SOLID);
        out[count++].fit = MWUI_FIT_CONTAIN;
    }
    build_border(tile->cells, out + count);
    return count + STEEL_BORDER_NODES;
}

void SteelTile_BuildFrame(MwuiCells cells, uint32_t rgb, MwuiNode out[STEEL_FRAME_NODES]) {
    out[0] = box((MwuiCells){cells.x, cells.y, cells.w, FRAME}, rgb);
    out[1] = box((MwuiCells){cells.x, cells.y + cells.h - FRAME, cells.w, FRAME}, rgb);
    out[2] = box((MwuiCells){cells.x, cells.y + FRAME, FRAME, cells.h - 2.0f * FRAME}, rgb);
    out[3] = box((MwuiCells){cells.x + cells.w - FRAME, cells.y + FRAME, FRAME, cells.h - 2.0f * FRAME}, rgb);
}

int SteelTile_BuildName(MwuiCells cells, const char *word, MwuiNode out[STEEL_NAME_NODES]) {
    int count = 0;
    out[count] = box(cells, NAME_FACE);
    out[count++].alpha = NAME_ALPHA;
    if (word != nullptr) {
        out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = word, .bare = 1, .thin = 1, .fits = 1, .bank = UI_FONT_STYLE_THIN_WHITE,
                                  .align = MWUI_ALIGN_CENTRE, .letters = WORD_LETTERS,
                                  .cells = {cells.x + WORD_IN, cells.y, cells.w - 2.0f * WORD_IN, cells.h}};
    }
    return count;
}
