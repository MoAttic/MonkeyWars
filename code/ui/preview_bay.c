/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 3D bays of the menus. See preview_bay.h. */
#include "preview_bay.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

/* The rules of the two widths. */
static const PreviewBayRule k_rules[PREVIEW_BAY_WIDTHS] = {
    [PREVIEW_BAY_NARROW] = {.across = 1.0f, .trim = 0.15f, .bare = 1.0f / 3.0f},
    [PREVIEW_BAY_WIDE] = {.across = 2.0f, .trim = 0.20f, .bare = 0.12f},
};
/* The shape of the wider two of the four bays of the cartridge, 35 by 79 cells. */
static constexpr float CLASSIC = 35.0f / 79.0f;
/* The free room over a head and beside it, as shares of the bay. A bust is measured in one pose, and the head of the liveliest
 * one rises by 7 percent of the bay as it breathes, so the room over it is that and a little more. */
static constexpr float SKY = 0.09f, SIDE = 0.03f;
/* The share of a bust at its lower end that stays under the floor of the bay, since that end is ragged and moves too. */
static constexpr float RIM = 0.04f;
/* The least heads a wide bay is tall, however far it moves in on a narrow bust. */
static constexpr float LEAST_HEADS = 1.25f;
/* A bust up to this many times as wide as its bay stands in the middle of it. A wider one is cut at the sides anyway, and there
 * the head stands in the middle. */
static constexpr float FITS = 1.15f;
/* The panel of a pack character shows this share of the height of its head tag, and twice what stands over the tag, so a high
 * feather gets its room. Its top stands the last share of the panel under the top of it. */
static constexpr float PACK_BUST = 0.21f, PACK_CROWN = 2.0f, PACK_ROOM = 0.05f;

/** Tells whether a length is finite and over zero. */
static bool above_zero(float length) {
    return isfinite(length) && length > 0.0f;
}

/** Tells whether a box has a place and a size. */
static bool has_room(MwuiRect box) {
    const bool placed = isfinite(box.x0) && isfinite(box.y0);
    return placed && above_zero(box.x1 - box.x0) && above_zero(box.y1 - box.y0);
}

/** Gives the value a share of the way from one to another. */
static float mix(float from, float to, float share) {
    return from + share * (to - from);
}

/** Tells how far a bay is open, 0 for a narrow one and 1 for a wide one. */
static float openness(const PreviewBayRule *rule) {
    const float narrow = k_rules[PREVIEW_BAY_NARROW].across, wide = k_rules[PREVIEW_BAY_WIDE].across;
    return (rule->across - narrow) / (wide - narrow);
}

/** Gives the rule of a bay by its width over its height. A bay narrower or wider than the two keeps the nearer rule. */
static PreviewBayRule rule_of(float aspect) {
    const PreviewBayRule *narrow = &k_rules[PREVIEW_BAY_NARROW], *wide = &k_rules[PREVIEW_BAY_WIDE];
    PreviewBayRule rule = {.across = fminf(fmaxf(aspect / CLASSIC, narrow->across), wide->across)};
    const float open = openness(&rule);
    rule.trim = mix(narrow->trim, wide->trim, open);
    rule.bare = mix(narrow->bare, wide->bare, open);
    return rule;
}

int PreviewBay_Open(MoTechViewportSize target, MwuiRect box, MwuiRect panel, PreviewBay *out) {
    const bool sized = target.width > 0 && target.height > 0;
    if (!out || !sized)
        return MOTECH_ERR_INVALID;
    if (!has_room(box) || !has_room(panel))
        return MOTECH_ERR_INVALID;
    const float column = PREVIEW_PICTURE / PREVIEW_GRID_COLUMNS, row = 1.0f / PREVIEW_GRID_ROWS;
    const MoTechViewportRect at = {box.x0, box.y0, box.x1 - box.x0, box.y1 - box.y0};
    *out = (PreviewBay){.target = target,
                        .box = at,
                        .panel = {panel.x0 * column, panel.y0 * row, panel.x1 * column, panel.y1 * row},
                        .rule = rule_of(at.w / at.h)};
    return MOTECH_OK;
}

int PreviewBay_OpenPage(MoTechViewportSize target, MwuiRect box, PreviewBay *out) {
    static const MwuiRect grid = {0.0f, 0.0f, PREVIEW_GRID_COLUMNS, PREVIEW_GRID_ROWS};
    PreviewBay bay;
    const int status = PreviewBay_Open(target, box, grid, &bay);
    if (status != MOTECH_OK)
        return status;
    const float w = (float)target.width, h = (float)target.height;
    bay.frame = (PreviewFrame){0.5f * PREVIEW_PICTURE, 0.5f, 1.0f};
    /* The box is whole pixels, so its shape is a hair off that of the picture, which takes every edge of it all the same. */
    bay.fit = (MoTechSubViewportFit){.scale_x = bay.box.w / w,
                                     .scale_y = bay.box.h / h,
                                     .offset_x = (box.x0 + box.x1) / w - 1.0f,
                                     .offset_y = 1.0f - (box.y0 + box.y1) / h};
    *out = bay;
    return MOTECH_OK;
}

float PreviewBay_Closer(const PreviewBay *bay) {
    return sqrtf(bay->rule.across);
}

int PreviewBay_ShowFrame(PreviewBay *bay, PreviewFrame frame) {
    if (!bay || !above_zero(bay->box.h) || !above_zero(frame.height))
        return MOTECH_ERR_INVALID;
    const float tall = bay->box.h / frame.height; /* the whole picture, in target pixels */
    const MoTechViewportRect picture = {.x = bay->box.x + 0.5f * bay->box.w - frame.x * tall,
                                        .y = bay->box.y + 0.5f * bay->box.h - frame.y * tall,
                                        .w = PREVIEW_PICTURE * tall,
                                        .h = tall};
    const MoTechSubViewportCamera whole = {.panel = {0.0f, 0.0f, 1.0f, 1.0f}, .aspect = PREVIEW_PICTURE};
    const int status = motech_viewport_embed_fit(bay->target, picture, &whole, &bay->fit);
    if (status == MOTECH_OK)
        bay->frame = frame;
    return status;
}

/**
 * Finds the height of the part of the picture a bust fills.
 * @param bay The bay.
 * @param shape The bust.
 * @param body Its height down to the ragged end.
 * @return The height.
 */
static float height_of(const PreviewBay *bay, const PreviewShape *shape, float body) {
    const PreviewBayRule *rule = &bay->rule;
    const float aspect = bay->box.w / bay->box.h, head = shape->chin - shape->top;
    /* as tall as its heads, or less for a bust that ends sooner */
    const float tall = fminf(body / (1.0f - SKY), PREVIEW_HEADS / PreviewBay_Closer(bay) * head);
    /* as wide as the whole head, or less where that would leave too much of the bay empty */
    const float whole = shape->width / (1.0f - 2.0f * SIDE) / aspect;
    const float least = fmaxf((1.0f - 2.0f * rule->trim) * shape->width / aspect, body / (1.0f - rule->bare));
    const float height = fmaxf(tall, fminf(whole, least));
    if (!(shape->right > shape->left))
        return height;
    /* a wide bay moves in on a bust that ends before its sides, as far as the whole head stays in it */
    const float sides = fmaxf((shape->right - shape->left) / aspect, LEAST_HEADS * head);
    return mix(height, fminf(height, fmaxf(sides, whole)), openness(rule));
}

/**
 * Finds the part of the picture that frames a bust.
 * @param bay The bay.
 * @param shape The bust.
 * @return The part.
 */
static PreviewFrame frame_bust(const PreviewBay *bay, const PreviewShape *shape) {
    const float body = (1.0f - RIM) * (shape->floor - shape->top);
    const float height = height_of(bay, shape, body);
    /* the floor of the bay is over the end of the bust, never under it */
    const float bottom = shape->top + fminf(body, (1.0f - SKY) * height);
    /* A head so wide that the bay stands emptier than allowed even with its sides cut rises from the floor to the middle as the
     * bay narrows. On the floor it would lie at the foot of a black bay. */
    const float empty = 1.0f - body / height;
    const float lift = fmaxf(fminf(empty - k_rules[PREVIEW_BAY_NARROW].bare, 0.5f * empty), 0.0f) * height;
    const float across = height * bay->box.w / bay->box.h, wide = shape->right - shape->left;
    float middle = shape->middle;
    if (wide > 0.0f && wide <= FITS * across) {
        /* on the middle of the bust, as far as the whole head stays inside */
        const float room = fmaxf(0.5f * (across - shape->width) - SIDE * across, 0.0f);
        middle += fminf(fmaxf(0.5f * (shape->left + shape->right) - middle, -room), room);
    }
    return (PreviewFrame){.x = middle, .y = bottom - 0.5f * height + lift, .height = height};
}

/**
 * Finds the part of the picture that frames a pack character: its panel, and in a wider bay the part of it around the head. The
 * move its pack gave it is as long in a wide bay as in a narrow one.
 * @param bay The bay.
 * @param subject The character.
 * @return The part.
 */
static PreviewFrame frame_pack(const PreviewBay *bay, const PreviewSubject *subject) {
    const float part = 1.0f / PreviewBay_Closer(bay);
    const float across = bay->panel.x1 - bay->panel.x0, down = bay->panel.y1 - bay->panel.y0;
    return (PreviewFrame){.x = 0.5f * (bay->panel.x0 + bay->panel.x1) + subject->aside * across * (1.0f - part),
                          .y = bay->panel.y0 + 0.5f * down * part - subject->up * down * (1.0f - part),
                          .height = part * fmaxf(down, across * bay->box.h / bay->box.w)};
}

/** Tells whether a bust can be framed. */
static bool framable(const PreviewShape *shape) {
    const float lines[] = {shape->top, shape->chin, shape->floor, shape->middle, shape->width, shape->left, shape->right};
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i)
        if (!isfinite(lines[i]))
            return false;
    return PreviewShape_HasSize(shape);
}

int PreviewBay_Show(PreviewBay *bay, const PreviewSubject *subject) {
    if (!bay || !subject || !above_zero(bay->rule.across))
        return MOTECH_ERR_INVALID;
    if (!subject->bust)
        return PreviewBay_ShowFrame(bay, frame_pack(bay, subject));
    if (!framable(subject->bust))
        return MOTECH_ERR_INVALID;
    return PreviewBay_ShowFrame(bay, frame_bust(bay, subject->bust));
}

int PreviewBay_Stand(const PreviewBay *bay, const PreviewFigure *figure, PreviewStand *out) {
    if (!bay || !figure || !out)
        return MOTECH_ERR_INVALID;
    if (!above_zero(figure->head) || !above_zero(figure->zoom))
        return MOTECH_ERR_INVALID;
    const float shown = PACK_BUST * figure->head + PACK_CROWN * figure->crown; /* metres in the height of the panel */
    const float share = PACK_ROOM + figure->crown * figure->zoom / shown - figure->up; /* the head tag, from the top */
    const MwuiRect panel = bay->panel;
    *out = (PreviewStand){.x = 0.5f * (panel.x0 + panel.x1) + figure->right * (panel.x1 - panel.x0),
                          .y = panel.y0 + share * (panel.y1 - panel.y0),
                          .metre = (panel.y1 - panel.y0) * figure->zoom / shown};
    return MOTECH_OK;
}
