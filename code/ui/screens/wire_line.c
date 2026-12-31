/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lines of the menus. See wire_line.h.
 */
#include "ui/screens/wire_line.h"

#include <math.h>
#include <stddef.h>

#include "ui/archive_art.h"

/** The bends of the archive, which leave a place level and lean to the next one. The longest slope one is drawn for, which is no steeper
 * than it is wide, and how far its picture runs past the ends of the line, in cells. The slope it has in the archive, which it keeps at
 * least, and the slope under which a line is level. */
static const char k_bend_down[] = "0188", k_bend_up[] = "0191";
static constexpr float BEND_WIDE = 17.0f, BEND_HIGH = 12.0f, BEND_PAST = 1.0f, BEND_LEAN = 0.5f, BEND_LEAST = 1.0f;
/** The cap at the end of a way that turns to a portrait: how deep it is along the way and how wide across it. */
static constexpr float CAP_DEEP = 3.0f, CAP_WIDE = 4.0f;

/** The level picture of each look, how wide its lines are drawn at the size of the archive, and whether a slope joins level lines. */
static const struct {
    const char *level;
    float wide;
    bool joins;
} k_looks[WIRE_LOOK_COUNT] = {[WIRE_LOOK_LINK] = {UI_ART_LINK_BAR, WIRE_WIDE, false}, [WIRE_LOOK_LEAD] = {UI_ART_WIRE, 4.0f, true}};

/** A sloped wire of the archive, from corner to corner of its picture. */
typedef struct Slope {
    const char *key;
    float w, h;
} Slope;

/** Those that fall to the right, and those that rise. */
enum { FALLING = 3, RISING = 6 };
static const Slope k_falling[FALLING] = {{"0040", 35, 32}, {"0064", 34, 17}, {"0066", 35, 15}};
static const Slope k_rising[RISING] = {{"0017", 35, 72}, {"0018", 35, 58}, {"0039", 35, 42}, {"0050", 34, 30}, {"0065", 35, 17}, {"0076", 35, 14}};

void WirePen_Put(WirePen *pen, MwuiNode node) {
    if (pen->count < pen->room) {
        pen->node[pen->count] = node;
    }
    pen->count++;
}

MwuiNode WirePen_Picture(const WirePen *pen, const char *key, MwuiCells cells, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = alpha, .hold = pen->hold, .grow = pen->grow,
                      .cells = cells, .soft = pen->pane};
}

bool WirePen_Shows(const WirePen *pen, float top, float bottom) {
    const MwuiSoft *pane = &pen->pane;
    const bool scrolls = pane->rows > 0.0f, between = bottom > pane->top && top < pane->bottom;
    return !scrolls || between;
}

/** Finds the wire that leans most like a line. */
static const Slope *slope_like(const Slope *slopes, int count, float lean) {
    const Slope *best = &slopes[0];
    for (int i = 1; i < count; i++) {
        if (fabsf(logf(lean * slopes[i].w / slopes[i].h)) < fabsf(logf(lean * best->w / best->h))) {
            best = &slopes[i];
        }
    }
    return best;
}

/**
 * Adds a long slope: a part of the wire that leans most like it.
 * @param pen The pen.
 * @param cells The box from one end to the other.
 * @param rises Whether it rises to the right.
 */
static void add_slope(WirePen *pen, MwuiCells cells, bool rises) {
    if (k_looks[pen->look].joins) { /* the ends of the picture are as high as the level lines there */
        cells.y -= 0.5f * pen->line;
        cells.h += pen->line;
    }
    const float slant = cells.h / cells.w;
    const Slope *slope = rises ? slope_like(k_rising, RISING, slant) : slope_like(k_falling, FALLING, slant);
    /* Both sides take one share of the picture, so neither passes it by the last bit of a float, which the renderer refuses. */
    const float share = fminf(1.0f, sqrtf(cells.w * cells.h / (slope->w * slope->h)) * k_looks[pen->look].wide / pen->line);
    const float part_w = slope->w * share, part_h = slope->h * share;
    MwuiNode node = WirePen_Picture(pen, slope->key, cells, pen->alpha);
    /* A wire that rises runs through the lower left corner of its picture, one that falls through the upper left. */
    node.part = (MwuiCells){0.0f, rises ? slope->h - part_h : 0.0f, part_w, part_h};
    WirePen_Put(pen, node);
}

void WirePen_Line(WirePen *pen, WirePoint a, WirePoint b) {
    const float x = fminf(a.x, b.x), y = fminf(a.y, b.y), w = fabsf(a.x - b.x), h = fabsf(a.y - b.y), wide = pen->line;
    const bool rises = (b.x - a.x) * (b.y - a.y) < 0.0f;
    const bool gentle = h <= w, near = w <= BEND_WIDE * pen->size && h <= BEND_HIGH * pen->size;
    const bool leans = h >= BEND_LEAST * pen->size && w >= wide;
    if (!WirePen_Shows(pen, y - wide, y + h + wide)) {
        return;
    }
    if (gentle && near && leans) {
        const float past = BEND_PAST * pen->size, high = fmaxf(h, BEND_LEAN * w) + wide;
        const MwuiCells bend = {x - past, y + 0.5f * (h - high), w + 2.0f * past, high};
        WirePen_Put(pen, WirePen_Picture(pen, rises ? k_bend_up : k_bend_down, bend, pen->alpha));
    } else if (h < wide && w >= h) {
        const MwuiCells level = {x, y + 0.5f * (h - wide), fmaxf(w, 1.0f), wide};
        WirePen_Put(pen, WirePen_Picture(pen, k_looks[pen->look].level, level, pen->alpha));
    } else if (w < wide) { /* also a stub shorter than a line is wide */
        const MwuiCells upright = {x + 0.5f * (w - wide), y, wide, h};
        WirePen_Put(pen, WirePen_Picture(pen, UI_ART_LINK_UPRIGHT, upright, pen->alpha));
    } else {
        add_slope(pen, (MwuiCells){x, y, w, h}, rises);
    }
}

/** Lengthens a level line past a corner to the outer edge of the line that goes on from it, whose picture is clear on its left. */
static void fill_corner(const WirePen *pen, WirePoint *end, WirePoint other) {
    const float half = 0.5f * pen->line, clear = WIRE_CLEAR * pen->line / WIRE_WIDE;
    if (fabsf(end->y - other.y) < 2.0f * half && end->x != other.x) {
        end->x += end->x > other.x ? half : clear - half;
    }
}

/** Shortens a level line that ends at a portrait to the outer part of its cap, which stands off the frame. */
static void stop_at_cap(const WirePen *pen, WirePoint *end, WirePoint from) {
    const float back = fminf((CAP_DEEP - WIRE_CLEAR) * pen->size, fabsf(end->x - from.x));
    if (fabsf(end->x - from.x) > fabsf(end->y - from.y)) {
        end->x += end->x > from.x ? -back : back;
    }
}

/** Fits an end of a line to what it meets there: a cap, or the line that goes on from a corner. */
static void fit_end(const WirePen *pen, WirePoint *end, WirePoint other, bool corner, bool cap) {
    if (corner) {
        fill_corner(pen, end, other);
    } else if (cap) {
        stop_at_cap(pen, end, other);
    }
}

/**
 * Adds the cap where a way ends at a frame. One beside the head or the foot of the frame reaches along it.
 * @param pen The pen.
 * @param frame The rows of the frame.
 * @param end The point on its edge.
 * @param from The point before it.
 */
static void add_cap(WirePen *pen, const WireFrame *frame, WirePoint end, WirePoint from) {
    const float deep = CAP_DEEP * pen->size, across = CAP_WIDE * pen->size;
    if (!WirePen_Shows(pen, end.y - across, end.y + across)) {
        return;
    }
    if (fabsf(end.x - from.x) > fabsf(end.y - from.y)) {
        const float hold = WIRE_CAP_HOLD * pen->size;
        const float top = fminf(end.y - 0.5f * across, frame->middle + frame->half - hold);
        const float foot = fmaxf(end.y + 0.5f * across, frame->middle - frame->half + hold);
        const MwuiCells beside = {from.x < end.x ? end.x - deep : end.x, top, deep, foot - top};
        WirePen_Put(pen, WirePen_Picture(pen, UI_ART_LINK_UPRIGHT, beside, pen->alpha));
    } else {
        const MwuiCells over = {end.x - 0.5f * across, from.y < end.y ? end.y - deep : end.y, across, deep};
        WirePen_Put(pen, WirePen_Picture(pen, UI_ART_LINK_BAR, over, pen->alpha));
    }
}

void WirePen_Way(WirePen *pen, const WireWay *way) {
    const WirePoint *point = way->point;
    const int last = way->points - 1;
    for (int i = 0; i < last; i++) {
        WirePoint a = point[i], b = point[i + 1];
        fit_end(pen, &a, point[i + 1], i > 0, way->from != nullptr);
        fit_end(pen, &b, point[i], i + 1 < last, way->to != nullptr);
        WirePen_Line(pen, a, b);
    }
    if (way->from) {
        add_cap(pen, way->from, point[0], point[1]);
    }
    if (way->to) {
        add_cap(pen, way->to, point[last], point[last - 1]);
    }
}

void WirePen_Lead(WirePen *pen, const WireLead *lead) {
    const bool right = lead->from.x > lead->to.x;
    const MwuiHold hold = pen->hold;
    const MwuiGrow grow = pen->grow;
    WirePoint start = lead->from, end = lead->to;
    if (fabsf(end.y - start.y) < pen->line) {
        end.y = start.y;
    } else {
        const WirePoint elbow = {lead->elbow, start.y};
        pen->hold = right ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT;
        pen->grow = (MwuiGrow){.x = right ? -lead->gives : lead->gives};
        WirePen_Line(pen, start, elbow);
        start = elbow;
    }
    /* its end at the bay moves inward and its end in the middle stays */
    pen->hold = right ? MWUI_HOLD_CENTRE_RIGHT : MWUI_HOLD_LEFT_CENTRE;
    pen->grow = (MwuiGrow){.x = right ? 0.0f : lead->gives, .w = -lead->gives};
    WirePen_Line(pen, start, end);
    pen->hold = hold;
    pen->grow = grow;
}
