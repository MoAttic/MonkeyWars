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
/** How far the lower edge of a cut catches the light and its upper edge throws its shade, in cells. */
static constexpr float CUT_LIGHT = 0.45f, CUT_SHADE = 0.35f;
/** The width of the frame of a picked tile. */
static constexpr float FRAME = 0.8f;
/** The arrows of a selector: their size, how far they stand in from its ends and the share of it that takes a press on one. */
static constexpr float ARROW_WIDE = 2.6f, ARROW_HIGH = 5.6f, ARROW_IN = 2.2f, ARROW_ZONE = 0.3f;
/** The word of a selector and the gap between two of its lights. */
static constexpr float WORD_LETTERS = 0.85f, LIGHT_GAP = 0.8f;
/** The alpha of an arrow with no choice on its side. */
enum { ARROW_SHUT = 60 };

/** The colours of the steel, as 0xRRGGBB. */
enum {
    STEEL_RIM = 0x0E0F12,
    STEEL_IDLE = 0x4A4D53,
    STEEL_IDLE_EDGE = 0x74787F,
    STEEL_LIT = 0x767A82,
    STEEL_LIT_EDGE = 0xB4B9C1,
    CUT_EDGE = 0xD2D7DE, /* the lower edge of a cut */
    CUT_DEEP = 0x08090B, /* its upper edge */
    CUT_IDLE = 0x24262B, /* the floor of one with no light behind it */
    FOOT_DARK = 0x1C1D21
};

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

/** Builds an ink in a colour. */
static MwuiNode ink(const char *key, MwuiCells cells, uint32_t rgb, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .rgb = rgb, .alpha = alpha, .cells = cells};
}

/** Moves a box. */
static MwuiCells moved(MwuiCells cells, float x, float y) {
    return (MwuiCells){cells.x + x, cells.y + y, cells.w, cells.h};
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

int SteelTile_Build(const SteelTile *tile, MwuiNode out[STEEL_TILE_NODES]) {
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
        out[count++] = ink(tile->shape, moved(tile->shape_cells, CUT_LIGHT, CUT_LIGHT), CUT_EDGE, 120);
        out[count++] = ink(tile->shape, moved(tile->shape_cells, -CUT_SHADE, -CUT_SHADE), CUT_DEEP, SOLID);
        out[count++] = ink(tile->shape, tile->shape_cells, floor, SOLID);
    }
    return count;
}

void SteelTile_BuildFrame(MwuiCells cells, uint32_t rgb, MwuiNode out[STEEL_FRAME_NODES]) {
    out[0] = box((MwuiCells){cells.x, cells.y, cells.w, FRAME}, rgb);
    out[1] = box((MwuiCells){cells.x, cells.y + cells.h - FRAME, cells.w, FRAME}, rgb);
    out[2] = box((MwuiCells){cells.x, cells.y + FRAME, FRAME, cells.h - 2.0f * FRAME}, rgb);
    out[3] = box((MwuiCells){cells.x + cells.w - FRAME, cells.y + FRAME, FRAME, cells.h - 2.0f * FRAME}, rgb);
}

/** Builds the arrow of one side of a selector. */
static MwuiNode arrow(const SteelSelector *selector, bool after) {
    const MwuiCells at = selector->cells;
    const float x = after ? at.x + at.w - ARROW_IN - ARROW_WIDE : at.x + ARROW_IN;
    const float y = at.y + 0.5f * (at.h - FOOT_UP - FOOT_HIGH - ARROW_HIGH);
    const bool leads = after ? selector->after : selector->before;
    const char *key = after ? UI_ART_INK_ARROW_RIGHT : UI_ART_INK_ARROW_LEFT;
    return ink(key, (MwuiCells){x, y, ARROW_WIDE, ARROW_HIGH}, selector->rgb, leads ? SOLID : ARROW_SHUT);
}

/** Tells whether the light of a choice is on. */
static bool light_on(const SteelSelector *selector, int choice) {
    return selector->fills ? choice <= selector->chosen : choice == selector->chosen;
}

int SteelTile_BuildSelector(const SteelSelector *selector, MwuiNode out[STEEL_SELECTOR_NODES]) {
    const MwuiCells at = selector->cells;
    int count = SteelTile_BuildPlate(at, SteelTile_Paint(STEEL_FACE_IDLE), out);
    if (count == 0 || selector->count < 1 || selector->count > STEEL_SELECTOR_MOST) {
        return 0;
    }
    const float side = ARROW_IN + ARROW_WIDE;
    out[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = selector->word, .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_WHITE,
                              .align = MWUI_ALIGN_CENTRE, .letters = WORD_LETTERS,
                              .cells = {at.x + side, at.y, at.w - 2.0f * side, at.h - FOOT_UP - FOOT_HIGH}};
    if (selector->turns) {
        out[count++] = arrow(selector, false);
        out[count++] = arrow(selector, true);
    }
    const MwuiCells foot = foot_of(at);
    const float wide = (foot.w - LIGHT_GAP * (float)(selector->count - 1)) / (float)selector->count;
    for (int i = 0; i < selector->count; i++) {
        const MwuiCells light = {foot.x + (wide + LIGHT_GAP) * (float)i, foot.y, wide, foot.h};
        out[count++] = box(light, light_on(selector, i) ? selector->rgb : (uint32_t)FOOT_DARK);
    }
    return count;
}

MwuiCells SteelTile_ArrowZone(MwuiCells cells, bool after) {
    const float wide = ARROW_ZONE * cells.w;
    return (MwuiCells){after ? cells.x + cells.w - wide : cells.x, cells.y, wide, cells.h};
}
