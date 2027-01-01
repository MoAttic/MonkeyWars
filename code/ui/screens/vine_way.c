/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shape of a way of The Netherscape. See vine_way.h.
 */
#include "ui/screens/vine_way.h"

#include <math.h>

#include "qcommon/com_curves.h"

/** The cells between two bends of the root, and the fewest and the most bends it has. */
static constexpr float BEND_STEP = 4.0f;
enum { BENDS_FEWEST = 2, BENDS_MOST = 26 };
/** Half the width of a root, of a torn one and of a shoot, in cells. */
static constexpr float ROOT_HALF = 0.95f, TORN_HALF = 0.75f, SHOOT_HALF = 0.45f;
/** What a loose root has left of its width and of its light at its end, and the light of a shoot beside the root. */
static constexpr float LOOSE_LEFT = 0.35f, SHOOT_LIGHT = 0.68f;
/** The cells of the way one shoot takes, how long it is along the way, and the most shoots of a way. */
static constexpr float SHOOT_EVERY = 11.0f, SHOOT_LONG = 9.0f;
enum { SHOOTS_MOST = 12 };
/** How long a splinter is in cells, and the most of a short way it takes, so those of both ends leave a gap. */
static constexpr float SPLINTER = 3.2f, SPLINTER_SHARE = 0.13f;
/** The cells the box of a way reaches past its points, so a dot at its edge is in it. */
static constexpr float MARGIN = 1.5f;

/** A way while it grows. */
typedef struct Growth {
    const VineWay *way;
    Vine *vine;
    WirePoint along, across; /* one cell on the way and one to its side */
    float length;
    uint32_t draws;
} Growth;

static_assert(4 * SHOOTS_MOST + 2 * BENDS_MOST <= (int)VINE_POINTS, "a whole way fits its points");
static_assert(2 * (2 * BENDS_MOST) + 2 * 6 <= (int)VINE_POINTS, "and so does a torn one");

/** Draws a number from -1 to 1. The next one differs, and a seed always gives the same ones. */
static float draw(Growth *growth) {
    uint32_t mixed = growth->way->seed + ++growth->draws * UINT32_C(0x9E3779B9);
    mixed = (mixed ^ mixed >> 16U) * UINT32_C(0x85EBCA6B);
    mixed = (mixed ^ mixed >> 13U) * UINT32_C(0xC2B2AE35);
    mixed ^= mixed >> 16U;
    return (float)(mixed >> 8U) / 8388607.5f - 1.0f;
}

/** Gives the light of a share of the way. */
static float light_at(const Growth *growth, float share) {
    return growth->way->light_from + (growth->way->light_to - growth->way->light_from) * share;
}

/** Adds a point that lies a share of the way on and some cells beside it. */
static void put(Growth *growth, float share, float aside, MwuiTrailPoint look) {
    MwuiTrail *trail = &growth->vine->trail;
    const float on = share * growth->length;
    look.x = growth->way->from.x + growth->along.x * on + growth->across.x * aside;
    look.y = growth->way->from.y + growth->along.y * on + growth->across.y * aside;
    growth->vine->point[trail->points++] = look;
}

/** A stretch of a root between two shares of its way. */
typedef struct Stretch {
    float from, to, half;
    int bends;
} Stretch;

/**
 * Adds a point of the root.
 * @param growth The way.
 * @param root The stretch.
 * @param bend How many bends of it lie before the point, with a fraction between two of them.
 * @param aside How far the point lies beside the way.
 */
static void put_root(Growth *growth, const Stretch *root, float bend, float aside) {
    const float done = bend / (float)root->bends, share = root->from + (root->to - root->from) * done;
    const float left = growth->way->form == VINE_LOOSE ? 1.0f - (1.0f - LOOSE_LEFT) * done : 1.0f;
    put(growth, share, aside, (MwuiTrailPoint){.half = root->half * left, .light = light_at(growth, share) * left, .starts = bend <= 0.0f});
}

/**
 * Grows a stretch of the root. It lies on the straight line where the way starts and ends, so it meets its places. Each bend between its
 * ends is cut to two points, which makes it round.
 * @param growth The way.
 * @param from The share of the way it starts at.
 * @param to The share it ends at.
 * @param half Half its width.
 */
static void grow_root(Growth *growth, float from, float to, float half) {
    static constexpr float CUT = 0.25f;
    const int wanted = (int)lroundf((to - from) * growth->length / BEND_STEP), bends = wanted < BENDS_FEWEST ? BENDS_FEWEST : wanted;
    const Stretch root = {.from = from, .to = to, .half = half, .bends = bends < BENDS_MOST ? bends : BENDS_MOST};
    float sway[BENDS_MOST + 1];
    for (int i = 0; i <= root.bends; i++) {
        const bool leaves = i == 0 && from <= 0.0f, arrives = i == root.bends && to >= 1.0f;
        const bool at_place = leaves || arrives;
        sway[i] = at_place ? 0.0f : draw(growth) * fminf(VINE_SWAY, 0.06f * growth->length);
    }
    put_root(growth, &root, 0.0f, sway[0]);
    for (int i = 1; i < root.bends; i++) {
        put_root(growth, &root, (float)i - CUT, sway[i] + (sway[i - 1] - sway[i]) * CUT);
        put_root(growth, &root, (float)i + CUT, sway[i] + (sway[i + 1] - sway[i]) * CUT);
    }
    put_root(growth, &root, (float)root.bends, sway[root.bends]);
}

/**
 * Grows a shoot from the root: a loop that comes back to it, or a thorn that stands off it.
 * @param growth The way.
 * @param from The share of the way it starts at.
 * @param wide The share it takes.
 */
static void grow_shoot(Growth *growth, float from, float wide) {
    const float side = draw(growth) < 0.0f ? -1.0f : 1.0f, far = 2.0f + 1.5f * fabsf(draw(growth));
    const bool thorn = draw(growth) < -0.3f;
    MwuiTrailPoint look = {.half = SHOOT_HALF, .light = light_at(growth, from) * SHOOT_LIGHT, .starts = true};
    put(growth, from, 0.0f, look);
    look.starts = false;
    if (thorn) {
        put(growth, from + 0.35f * wide, side * (far + 0.5f), look);
        return;
    }
    put(growth, from + 0.25f * wide, side * far, look);
    put(growth, from + 0.65f * wide, side * (far - 0.6f), look);
    put(growth, from + wide, 0.0f, look);
}

/** Grows the shoots of a way up to a share of it, one after the other. */
static void grow_shoots(Growth *growth, float end) {
    const int wanted = (int)floorf(end * growth->length / SHOOT_EVERY), shoots = wanted < SHOOTS_MOST ? wanted : SHOOTS_MOST;
    const float wide = fminf(SHOOT_LONG / growth->length, end / (float)(shoots + 1));
    for (int i = 0; i < shoots; i++) {
        const float middle = end * ((float)i + 0.5f) / (float)shoots;
        grow_shoot(growth, middle - 0.5f * wide, wide);
    }
}

/**
 * Splinters an end of a torn way: three short pieces that open toward the gap.
 * @param growth The way, whose last point is the end.
 * @param toward 1 for the end before the gap and -1 for the one after it.
 * @param end The end of the way there.
 */
static void splinter(Growth *growth, float toward, MwuiTrailPoint end) {
    static constexpr float TURNS[] = {-0.75f, 0.35f, 1.3f}; /* in radians off the way, never alike on both sides */
    const float far = fminf(SPLINTER, SPLINTER_SHARE * growth->length);
    for (int i = 0; i < 3; i++) {
        const float turn = TURNS[i] + 0.2f * draw(growth), on = toward * cosf(turn) * far, aside = sinf(turn) * far;
        MwuiTrail *trail = &growth->vine->trail;
        const MwuiTrailPoint tip = {.x = end.x + growth->along.x * on + growth->across.x * aside, .y = end.y + growth->along.y * on + growth->across.y * aside,
                              .half = SHOOT_HALF, .light = end.light};
        growth->vine->point[trail->points++] = (MwuiTrailPoint){.x = end.x, .y = end.y, .half = SHOOT_HALF, .light = end.light, .starts = true};
        growth->vine->point[trail->points++] = tip;
    }
}

/** Grows the two stumps of a torn way. */
static void grow_torn(Growth *growth) {
    grow_root(growth, 0.0f, VINE_TEAR_FROM, TORN_HALF);
    splinter(growth, 1.0f, growth->vine->point[growth->vine->trail.points - 1]);
    const int second = growth->vine->trail.points;
    grow_root(growth, VINE_TEAR_TO, 1.0f, TORN_HALF);
    splinter(growth, -1.0f, growth->vine->point[second]);
}

/** Fits the box round the points and counts them from its corner. */
static void fit_box(Vine *vine) {
    MwuiTrailPoint *const point = vine->point;
    float left = point[0].x, top = point[0].y, right = left, foot = top;
    for (int i = 1; i < vine->trail.points; i++) {
        left = fminf(left, point[i].x);
        right = fmaxf(right, point[i].x);
        top = fminf(top, point[i].y);
        foot = fmaxf(foot, point[i].y);
    }
    vine->box = (MwuiCells){left - MARGIN, top - MARGIN, right - left + 2.0f * MARGIN, foot - top + 2.0f * MARGIN};
    for (int i = 0; i < vine->trail.points; i++) {
        point[i].x -= vine->box.x;
        point[i].y -= vine->box.y;
    }
}

void Vine_Grow(const VineWay *way, Vine *vine) {
    const float dx = way->to.x - way->from.x, dy = way->to.y - way->from.y, length = fmaxf(Com_Diagonal(dx, dy), 1.0f);
    Growth growth = {.way = way, .vine = vine, .along = {dx / length, dy / length}, .across = {-dy / length, dx / length}, .length = length};
    vine->trail = (MwuiTrail){.point = vine->point};
    if (way->form == VINE_TORN) {
        grow_torn(&growth);
    } else {
        const float end = way->form == VINE_LOOSE ? VINE_LOOSE_END : 1.0f;
        grow_shoots(&growth, end);
        grow_root(&growth, 0.0f, end, ROOT_HALF);
    }
    fit_box(vine);
}
