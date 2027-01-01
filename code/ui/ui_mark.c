/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mark of a stage on a map of the Trials. See ui_mark.h.
 */
#include "ui_mark.h"

#include <math.h>
#include <stdint.h>

#include "motech/status.h"

/** The parts of a mark as shares of the shorter side of its stage: the ring, and how far in its center starts. */
static constexpr float RING = 0.17f, CENTER = 0.30f;
/** The black line around every part and the light and dark edge on it, in cells. */
static constexpr float OUTLINE = 0.6f, EDGE = 0.5f;
/** The sign at the right end of a link row as shares of the height of the row: its side, how far it stands from the end and its stroke. */
static constexpr float LINK_SIGN = 0.37f, LINK_END = 0.34f, LINK_STROKE = 0.045f;
/** The sign as shares of its side: how far its open box runs along the two sides the arrow leaves through, where the shaft of
 * the arrow starts, and how long the two strokes of its head are. */
static constexpr float SIGN_BOX = 0.3f, SIGN_SHAFT = 0.36f, SIGN_HEAD = 0.42f;
/** The alpha of the dark ground of a link row and the steps of the shaft of its arrow. */
enum { LINK_GROUND = 110, LINK_STEPS = 12 };
/** The steps of a round corner, and the layers of the light behind a stage with the alpha of each. */
enum { STEPS = 4, HALOS = 5, HALO_ALPHA = 24 };

/** The three tones of a part: its lit edge, its body and its shaded edge. */
typedef struct Tones {
    uint32_t light, body, shade;
} Tones;

static const Tones k_gold = {0xFFFFB9, 0xFFC424, 0xB96701};
static const Tones k_white = {0xFFFFFF, 0xE8EAEC, 0x96989C};
static const Tones k_done = {0xF0A018, 0xE28900, 0x8A5000};
static const uint32_t k_black = 0x000000, k_hole = 0x251C0E, k_halo = 0xFFB030;

/** Where a mark draws. The first refusal of the renderer ends it. */
typedef struct Pen {
    const MoTechRendererApi *r;
    float cell; /* window pixels */
    float glow;
    int alpha;
    int status;
} Pen;

/**
 * Makes a box smaller on every side, by whole pixels, so the two halves of a mark stay alike.
 * @param at The box.
 * @param by How much in pixels, below 0 for larger.
 * @return The box.
 */
static MwuiRect inset(MwuiRect at, float by) {
    by = roundf(by);
    return (MwuiRect){at.x0 + by, at.y0 + by, at.x1 - by, at.y1 - by};
}

/**
 * Draws a rectangle on whole pixels. One with no pixel draws nothing.
 * @param pen The pen.
 * @param at The rectangle.
 * @param rgb Its colour.
 */
static void block(Pen *pen, MwuiRect at, uint32_t rgb) {
    const float x0 = floorf(at.x0 + 0.5f), y0 = floorf(at.y0 + 0.5f), x1 = floorf(at.x1 + 0.5f), y1 = floorf(at.y1 + 0.5f);
    if (pen->status != MOTECH_OK || !(x1 > x0) || !(y1 > y0)) {
        return;
    }
    const float glow = pen->glow;
    const MoTechQuad quad = {.dst = {x0, y0, x1 - x0, y1 - y0},
                             .color = {(uint8_t)lroundf((float)(rgb >> 16U & 0xFFU) * glow),
                                       (uint8_t)lroundf((float)(rgb >> 8U & 0xFFU) * glow),
                                       (uint8_t)lroundf((float)(rgb & 0xFFU) * glow), (uint8_t)pen->alpha}};
    pen->status = pen->r->draw_quad(pen->r->self, &quad);
}

/**
 * Draws a filled shape with round ends in steps: a round one in a square box and a long one in a wide box.
 * @param pen The pen.
 * @param at The box.
 * @param rgb Its colour.
 */
static void pill(Pen *pen, MwuiRect at, uint32_t rgb) {
    const float corner = 0.5f * fminf(at.x1 - at.x0, at.y1 - at.y0), step = corner / (float)STEPS;
    if (!(corner > 0.0f)) {
        return;
    }
    for (int i = 0; i < STEPS; i++) {
        const float up = ((float)(STEPS - i) - 0.5f) / (float)STEPS;
        const float in = roundf(corner * (1.0f - sqrtf(1.0f - up * up)));
        const float from = roundf(step * (float)i), to = roundf(step * (float)(i + 1));
        block(pen, (MwuiRect){at.x0 + in, at.y0 + from, at.x1 - in, at.y0 + to}, rgb);
        block(pen, (MwuiRect){at.x0 + in, at.y1 - to, at.x1 - in, at.y1 - from}, rgb);
    }
    block(pen, (MwuiRect){at.x0, at.y0 + roundf(corner), at.x1, at.y1 - roundf(corner)}, rgb);
}

/**
 * Draws a filled shape with a black line around it, lit from the upper left.
 * @param pen The pen.
 * @param at The box.
 * @param tones Its colours.
 */
static void raised(Pen *pen, MwuiRect at, const Tones *tones) {
    const float edge = roundf(fminf(EDGE * pen->cell, 0.2f * (at.y1 - at.y0)));
    pill(pen, inset(at, -OUTLINE * pen->cell), k_black);
    pill(pen, at, tones->shade);
    pill(pen, (MwuiRect){at.x0, at.y0, at.x1 - edge, at.y1 - edge}, tones->light);
    pill(pen, inset(at, edge), tones->body);
}

/**
 * Draws the ring of a stage and what stands in it.
 * @param pen The pen.
 * @param at The box of the stage.
 * @param state What the mark shows.
 * @param done Whether the stage is finished.
 */
static void ring(Pen *pen, MwuiRect at, UI_MarkState state, bool done) {
    const float side = fminf(at.x1 - at.x0, at.y1 - at.y0);
    if (state.focused || state.hovered) {
        const float glow = pen->glow;
        pen->glow = state.hovered ? 1.0f : glow; /* the white does not pulse */
        raised(pen, at, state.hovered ? &k_white : &k_gold);
        pill(pen, inset(at, RING * side), k_black);
        pill(pen, inset(at, RING * side + OUTLINE * pen->cell), k_hole);
        pen->glow = glow;
    }
    if (done) {
        raised(pen, inset(at, CENTER * side), state.focused ? &k_gold : &k_done);
    }
}

/**
 * Draws the sign for a page that opens outside the game: a box open at its upper right corner and an arrow out of it.
 * @param pen The pen.
 * @param at The square the sign fills.
 * @param stroke The width of its strokes in pixels.
 * @param rgb Its colour.
 */
static void outside_sign(Pen *pen, MwuiRect at, float stroke, uint32_t rgb) {
    const float side = at.x1 - at.x0, box = SIGN_BOX * side, head = SIGN_HEAD * side;
    block(pen, (MwuiRect){at.x0, at.y0, at.x0 + stroke, at.y1}, rgb);
    block(pen, (MwuiRect){at.x0, at.y1 - stroke, at.x1, at.y1}, rgb);
    block(pen, (MwuiRect){at.x0, at.y0, at.x0 + box, at.y0 + stroke}, rgb);
    block(pen, (MwuiRect){at.x1 - stroke, at.y1 - box, at.x1, at.y1}, rgb);
    block(pen, (MwuiRect){at.x1 - head, at.y0, at.x1, at.y0 + stroke}, rgb);
    block(pen, (MwuiRect){at.x1 - stroke, at.y0, at.x1, at.y0 + head}, rgb);
    const float run = side * (1.0f - SIGN_SHAFT) - stroke;
    for (int i = 0; i < LINK_STEPS; i++) {
        const float up = run * (float)i / (float)(LINK_STEPS - 1);
        const float x = at.x0 + SIGN_SHAFT * side + up, y = at.y1 - SIGN_SHAFT * side - stroke - up;
        block(pen, (MwuiRect){x, y, x + stroke, y + stroke}, rgb);
    }
}

/**
 * Draws the dark ground of a link row with the sign at its right end. The chosen row has the yellow background of every row in place of
 * the dark one.
 * @param r The renderer.
 * @param at The box of the row.
 * @param rgb The colour of its words.
 * @param focused Whether it is the chosen row.
 * @return MOTECH_OK or the refusal of a draw.
 */
static int link_row(const MoTechRendererApi *r, MwuiRect at, uint32_t rgb, bool focused) {
    const float tall = at.y1 - at.y0;
    if (!(at.x1 > at.x0) || !(tall > 0.0f)) {
        return MOTECH_OK;
    }
    Pen pen = {.r = r, .glow = 1.0f, .alpha = LINK_GROUND, .status = MOTECH_OK};
    if (!focused) {
        block(&pen, at, k_black);
    }
    pen.alpha = 255;
    const float side = roundf(LINK_SIGN * tall), x1 = roundf(at.x1 - LINK_END * tall);
    const float y0 = roundf(at.y0 + 0.5f * (tall - side));
    outside_sign(&pen, (MwuiRect){x1 - side, y0, x1, y0 + side}, fmaxf(1.0f, roundf(LINK_STROKE * tall)), rgb);
    return pen.status;
}

/**
 * Tells whether a mark shows anything.
 * @param node The mark.
 * @param at Its box.
 * @param state What it shows.
 * @return False for a stage at rest and for a box with no area.
 */
static bool shows(const MwuiNode *node, MwuiRect at, UI_MarkState state) {
    const bool room = node->cells.h > 0.0f && at.x1 > at.x0 && at.y1 > at.y0;
    const bool lit = state.focused || state.hovered || node->done;
    return room && lit;
}

int UI_MarkDraw(const MoTechRendererApi *r, const MwuiBox *box, UI_MarkState state) {
    const MwuiNode *node = box->node;
    const MwuiRect at = box->rect;
    if (node->mark == MWUI_MARK_LINK) {
        return link_row(r, at, state.words, state.focused);
    }
    if (!shows(node, at, state)) {
        return MOTECH_OK;
    }
    Pen pen = {.r = r, .cell = (at.y1 - at.y0) / node->cells.h, .glow = 1.0f, .alpha = HALO_ALPHA, .status = MOTECH_OK};
    const bool lit = state.focused || state.hovered;
    for (int i = HALOS; lit && i > 0; i--) {
        pill(&pen, inset(at, -(float)i * UI_MARK_REACH / (float)HALOS * pen.cell), k_halo);
    }
    pen.alpha = 255;
    pen.glow = state.focused ? state.glow : 1.0f;
    ring(&pen, at, state, node->done != 0);
    return pen.status;
}
