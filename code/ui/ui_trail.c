/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A line of round dots. See ui_trail.h.
 */
#include "ui/ui_trail.h"

#include <math.h>
#include <stdint.h>

#include "motech/status.h"
#include "qcommon/com_curves.h"
#include "ui/ui_shade.h"

/** How far the edge of a line may sink between two dots, in cells, and the least way between two of them in pixels. */
static constexpr float SINK = 0.08f, STEP_LEAST = 1.0f;

/** What a trail is drawn with. */
typedef struct Brush {
    const MoTechRendererApi *r;
    const MoTechImage *dot;
    const MwuiBox *box;
    float cell; /* window pixels */
    uint8_t alpha;
} Brush;

/** Scales one part of a colour by a light from 0 to 1. */
static uint8_t lit(uint32_t part, float light) {
    return (uint8_t)lroundf((float)(part & 0xFFU) * fminf(fmaxf(light, 0.0f), 1.0f));
}

/** Draws one dot. */
static int put_dot(const Brush *brush, MwuiTrailPoint at) {
    /* the picture is clear outside its round part, so it is drawn larger by as much */
    static constexpr float PAST = (float)UI_SHADE_DOT_SIDE / (float)(UI_SHADE_DOT_SIDE - 2);
    const float half = at.half * brush->cell * PAST;
    const uint32_t rgb = brush->box->node->rgb;
    const MoTechQuad quad = {.dst = {brush->box->rect.x0 + at.x * brush->cell - half, brush->box->rect.y0 + at.y * brush->cell - half,
                                     2.0f * half, 2.0f * half},
                             .image = brush->dot,
                             .color = {lit(rgb >> 16U, at.light), lit(rgb >> 8U, at.light), lit(rgb, at.light), brush->alpha}};
    return half > 0.0f ? brush->r->draw_quad(brush->r->self, &quad) : MOTECH_OK;
}

/** Gives a point a share of the way from one to another. */
static MwuiTrailPoint between(MwuiTrailPoint a, MwuiTrailPoint b, float share) {
    return (MwuiTrailPoint){.x = a.x + (b.x - a.x) * share, .y = a.y + (b.y - a.y) * share, .half = a.half + (b.half - a.half) * share,
                            .light = a.light + (b.light - a.light) * share};
}

/** Draws the dots after one point up to the next one. */
static int draw_piece(const Brush *brush, MwuiTrailPoint a, MwuiTrailPoint b) {
    const float long_way = Com_Diagonal(b.x - a.x, b.y - a.y), half = fminf(a.half, b.half);
    const float sink = fminf(SINK, half); /* two circles that far apart meet no deeper than this */
    const float step = fmaxf(2.0f * sqrtf(half * half - (half - sink) * (half - sink)), STEP_LEAST / brush->cell);
    const float whole = ceilf(long_way / step);
    const int dots = (int)whole;
    for (int i = 1; i <= dots; i++) {
        const int status = put_dot(brush, between(a, b, (float)i / (float)dots));
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return MOTECH_OK;
}

int UI_TrailDraw(const MoTechRendererApi *r, const MoTechImage *dot, const MwuiBox *box, uint8_t alpha) {
    const MwuiTrail *trail = box->node->trail;
    if (trail == nullptr || !(box->node->cells.h > 0.0f)) {
        return MOTECH_ERR_CONTRACT;
    }
    const Brush brush = {.r = r, .dot = dot, .box = box, .cell = (box->rect.y1 - box->rect.y0) / box->node->cells.h, .alpha = alpha};
    if (!(brush.cell > 0.0f)) {
        return MOTECH_OK; /* a box with no area shows nothing */
    }
    for (int i = 0; i < trail->points; i++) {
        const MwuiTrailPoint at = trail->point[i];
        const bool starts = i == 0 || at.starts;
        const int status = starts ? put_dot(&brush, at) : draw_piece(&brush, trail->point[i - 1], at);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return MOTECH_OK;
}
