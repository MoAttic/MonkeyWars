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
/** The brackets in cells: how thick they are, the longest arm across and down, and the step cut out of each corner. */
static constexpr float BRACKET = 2.2f, ARM_X = 6.0f, ARM_Y = 5.0f, NOTCH = 0.7f;
/** The longest arm as a share of the side it lies on, which keeps a gap between two brackets. */
static constexpr float ARM_SHARE = 0.36f;
/** The width of the frame of a portrait as a share of its width. */
static constexpr float FRAME = 0.1f;
/** The frame of a link row as shares of its height: its line, the side of the sign at its right end, how far that stands from
 * the end and its stroke. */
static constexpr float LINK_LINE = 0.02f, LINK_SIGN = 0.37f, LINK_END = 0.34f, LINK_STROKE = 0.045f;
/** The sign as shares of its side: how far its open box runs along the two sides the arrow leaves through, where the shaft of
 * the arrow starts, and how long the two strokes of its head are. */
static constexpr float SIGN_BOX = 0.3f, SIGN_SHAFT = 0.36f, SIGN_HEAD = 0.42f;
/** The alpha of the dark ground of a link row and the steps of the shaft of its arrow. */
enum { LINK_GROUND = 110, LINK_STEPS = 12 };
/** The steps of a round corner, and the layers of the light behind the chosen stage with the alpha of each. */
enum { STEPS = 4, HALOS = 3, HALO_ALPHA = 20 };

/** The three tones of a part: its lit edge, its body and its shaded edge. */
typedef struct Tones {
    uint32_t light, body, shade;
} Tones;

static const Tones k_gold = {0xFFFFB9, 0xFFC424, 0xB96701};
static const Tones k_white = {0xFFFFFF, 0xE8EAEC, 0x96989C};
static const Tones k_done = {0xF0A018, 0xE28900, 0x8A5000};
static const uint32_t k_black = 0x000000, k_hole = 0x251C0E;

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
 * Draws the four sides of a frame.
 * @param pen The pen.
 * @param at The outer box.
 * @param width The width of a side in pixels.
 * @param light The colour of the upper and the left side.
 * @param shade The colour of the lower and the right side.
 */
static void sides(Pen *pen, MwuiRect at, float width, uint32_t light, uint32_t shade) {
    block(pen, (MwuiRect){at.x0, at.y1 - width, at.x1, at.y1}, shade);
    block(pen, (MwuiRect){at.x1 - width, at.y0, at.x1, at.y1}, shade);
    block(pen, (MwuiRect){at.x0, at.y0, at.x1 - width, at.y0 + width}, light);
    block(pen, (MwuiRect){at.x0, at.y0, at.x0 + width, at.y1 - width}, light);
}

/**
 * Draws one arm of a bracket, given by its ends counted from the corner inward.
 * @param pen The pen.
 * @param corner The corner of the brackets, as a box with no area.
 * @param way Which way is inward: 1 or -1 across and down.
 * @param arm The arm from the corner.
 * @param rgb Its colour.
 */
static void arm_at(Pen *pen, MoTechPointerPoint corner, MoTechPointerPoint way, MwuiRect arm, uint32_t rgb) {
    const float xa = corner.x + way.x * roundf(arm.x0), xb = corner.x + way.x * roundf(arm.x1);
    const float ya = corner.y + way.y * roundf(arm.y0), yb = corner.y + way.y * roundf(arm.y1);
    block(pen, (MwuiRect){fminf(xa, xb), fminf(ya, yb), fmaxf(xa, xb), fmaxf(ya, yb)}, rgb);
}

/**
 * Draws the four brackets around a stage.
 * @param pen The pen.
 * @param stage The box of the stage.
 */
static void brackets(Pen *pen, MwuiRect stage) {
    const float cell = pen->cell, thick = BRACKET * cell, notch = NOTCH * cell, line = OUTLINE * cell, edge = EDGE * cell;
    const float out_x = roundf(UI_MARK_REACH_X * cell), out_y = roundf(UI_MARK_REACH_Y * cell);
    const MwuiRect at = {stage.x0 - out_x, stage.y0 - out_y, stage.x1 + out_x, stage.y1 + out_y};
    const float across = fminf(ARM_X * cell, ARM_SHARE * (at.x1 - at.x0)), down = fminf(ARM_Y * cell, ARM_SHARE * (at.y1 - at.y0));
    const MwuiRect flat = {notch, 0.0f, across, thick}, upright = {0.0f, notch, thick, down};
    for (int i = 0; i < 4; i++) {
        const bool right = i % 2 != 0, low = i > 1;
        const float corner_x[2] = {at.x0, at.x1}, corner_y[2] = {at.y0, at.y1}, inward[2] = {1.0f, -1.0f};
        const MoTechPointerPoint corner = {corner_x[right], corner_y[low]}, way = {inward[right], inward[low]};
        arm_at(pen, corner, way, inset(flat, -line), k_black);
        arm_at(pen, corner, way, inset(upright, -line), k_black);
        arm_at(pen, corner, way, flat, k_gold.body);
        arm_at(pen, corner, way, upright, k_gold.body);
        /* The outer edge of an upper or a left arm is lit, the one of a lower or a right arm is in the shade. */
        arm_at(pen, corner, way, (MwuiRect){flat.x0, 0.0f, flat.x1, edge}, low ? k_gold.shade : k_gold.light);
        arm_at(pen, corner, way, (MwuiRect){0.0f, upright.y0, edge, upright.y1}, right ? k_gold.shade : k_gold.light);
    }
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
 * Draws the frame of a portrait, which leaves the picture in it alone.
 * @param pen The pen.
 * @param at The box of the stage.
 * @param hovered Whether the pointer is on it.
 */
static void frame(Pen *pen, MwuiRect at, bool hovered) {
    const Tones *tones = hovered ? &k_white : &k_gold;
    const float width = roundf(FRAME * (at.x1 - at.x0)), line = roundf(OUTLINE * pen->cell), edge = roundf(EDGE * pen->cell);
    const float glow = pen->glow;
    pen->glow = hovered ? 1.0f : glow;
    sides(pen, inset(at, -line), width + 2.0f * line, k_black, k_black);
    sides(pen, at, width, tones->light, tones->shade);
    sides(pen, inset(at, edge), width - edge, tones->body, tones->body);
    pen->glow = glow;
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
 * Draws the frame of a link row over its dark ground, with the sign at its right end.
 * @param r The renderer.
 * @param at The box of the row.
 * @param rgb The colour of its words.
 * @return MOTECH_OK or the refusal of a draw.
 */
static int link_row(const MoTechRendererApi *r, MwuiRect at, uint32_t rgb) {
    const float tall = at.y1 - at.y0;
    if (!(at.x1 > at.x0) || !(tall > 0.0f)) {
        return MOTECH_OK;
    }
    Pen pen = {.r = r, .glow = 1.0f, .alpha = LINK_GROUND, .status = MOTECH_OK};
    block(&pen, at, k_black);
    pen.alpha = 255;
    sides(&pen, at, fmaxf(1.0f, roundf(LINK_LINE * tall)), rgb, rgb);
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
    const bool pointed = state.hovered && node->mark != MWUI_MARK_BRACKETS, solid = node->done && node->mark == MWUI_MARK_RING;
    const bool lit = state.focused || pointed || solid;
    return room && lit;
}

int UI_MarkDraw(const MoTechRendererApi *r, const MwuiBox *box, UI_MarkState state) {
    const MwuiNode *node = box->node;
    const MwuiRect at = box->rect;
    if (node->mark == MWUI_MARK_LINK) {
        return link_row(r, at, state.words);
    }
    if (!shows(node, at, state)) {
        return MOTECH_OK;
    }
    Pen pen = {.r = r, .cell = (at.y1 - at.y0) / node->cells.h, .glow = 1.0f, .alpha = HALO_ALPHA, .status = MOTECH_OK};
    /* A light over a portrait would tint its picture. */
    const bool glows = state.focused && node->mark != MWUI_MARK_FRAME;
    for (int i = HALOS; glows && i > 0; i--) {
        pill(&pen, inset(at, -(float)i * UI_MARK_REACH_X / (float)HALOS * pen.cell), k_done.body);
    }
    pen.alpha = 255;
    pen.glow = state.focused ? state.glow : 1.0f;
    if (state.focused) {
        brackets(&pen, at);
    }
    if (node->mark == MWUI_MARK_RING) {
        ring(&pen, at, state, node->done != 0);
    } else if (node->mark == MWUI_MARK_FRAME) {
        frame(&pen, at, state.hovered);
    }
    return pen.status;
}
