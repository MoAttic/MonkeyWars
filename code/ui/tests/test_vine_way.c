/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ways of The Netherscape (vine_way.c) over every length and lean a climb has, and their dots (ui_trail.c): a whole way runs from place
 * to place and winds on the way, one into the fog gives out, and a broken one has a gap that nothing crosses. */
#include <math.h>
#include <string.h>

#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/vine_way.h"
#include "ui/ui_shade.h"
#include "ui/ui_trail.h"

enum { SEEDS = 200, ENDS = 7, MOST_DOTS = 4096 };

/** Where the ways of the test lead to from the same place: short and long ones, level, upright and slanted ones, and the one to a far gate. */
static const WirePoint k_from = {150.0f, 120.0f};
static const WirePoint k_to[ENDS] = {{162, 120}, {150, 92}, {172, 90}, {105, 88}, {195, 120}, {150, 60}, {285, 90}};

/** Grows one way of the test. */
static void grow(VineForm form, int end, uint32_t seed, Vine *vine) {
    Vine_Grow(&(VineWay){.from = k_from, .to = k_to[end], .seed = seed, .form = form, .light_from = 1.0f, .light_to = 0.4f}, vine);
}

/** Gives how far a point lies on its way, as a share, and how far beside it in cells. */
static WirePoint on_way(const Vine *vine, int at, int end) {
    const float x = vine->point[at].x + vine->box.x - k_from.x, y = vine->point[at].y + vine->box.y - k_from.y;
    const float dx = k_to[end].x - k_from.x, dy = k_to[end].y - k_from.y, length = hypotf(dx, dy);
    return (WirePoint){(x * dx + y * dy) / (length * length), (y * dx - x * dy) / length};
}

/** Checks what holds for every way: its points are numbers in its box and it stays near the straight line. */
static void check_points(const Vine *vine, int end) {
    Test_Check(vine->trail.point == vine->point && vine->trail.points >= 3 && vine->trail.points <= (int)VINE_POINTS, "the way fits its points");
    Test_Check(vine->point[0].starts, "its first point starts a strand");
    for (int i = 0; i < vine->trail.points; i++) {
        const MwuiTrailPoint at = vine->point[i];
        Test_Check(isfinite(at.x) && isfinite(at.y) && at.half > 0.0f && at.half < 1.5f, "every point has a place and a width");
        Test_Check(at.light > 0.0f && at.light <= 1.0f, "and a light");
        Test_Check(at.x - at.half >= 0.0f && at.y - at.half >= 0.0f && at.x + at.half <= vine->box.w && at.y + at.half <= vine->box.h,
                   "the box holds it");
        Test_Check(fabsf(on_way(vine, i, end).y) <= VINE_REACH + 0.01f, "no shoot strays far from the way");
    }
}

/** Tells whether the way winds: a point of the root lies off the straight line. */
static bool winds(const Vine *vine, int first, int end) {
    for (int i = first; i < vine->trail.points; i++) {
        if (fabsf(on_way(vine, i, end).y) > 0.1f) {
            return true;
        }
    }
    return false;
}

/** Finds the first point of the last strand, which is the root. */
static int root_of(const Vine *vine) {
    int first = vine->trail.points - 1;
    while (!vine->point[first].starts) {
        first--;
    }
    return first;
}

static void check_whole(void) {
    static Vine vine, again, other;
    for (int end = 0; end < ENDS; end++) {
        for (uint32_t seed = 1; seed <= SEEDS; seed++) {
            grow(VINE_WHOLE, end, seed, &vine);
            check_points(&vine, end);
            const int first = root_of(&vine), last = vine.trail.points - 1;
            const WirePoint start = on_way(&vine, first, end), stop = on_way(&vine, last, end);
            Test_Check(fabsf(start.x) < 0.001f && fabsf(start.y) < 0.001f && fabsf(stop.x - 1.0f) < 0.001f && fabsf(stop.y) < 0.001f,
                       "the root runs from place to place");
            /* The first one is so short that a draw may leave it all but straight. */
            Test_Check(end == 0 || winds(&vine, first, end), "and winds on its way");
            Test_Check(vine.point[first].light > vine.point[last].light, "its light goes from that of one place to that of the other");
            for (int i = first; i <= last; i++) {
                Test_Check(fabsf(on_way(&vine, i, end).y) <= VINE_SWAY, "the root keeps near the line, so no way touches a room beside it");
                Test_Check(i == first || on_way(&vine, i, end).x > on_way(&vine, i - 1, end).x, "and never turns back");
            }
        }
    }
    grow(VINE_WHOLE, 2, 7, &vine);
    grow(VINE_WHOLE, 2, 7, &again);
    grow(VINE_WHOLE, 2, 8, &other);
    Test_Check(memcmp(vine.point, again.point, sizeof vine.point[0] * (size_t)vine.trail.points) == 0, "a seed draws the same way each time");
    Test_Check(vine.trail.points != other.trail.points || vine.point[2].x != other.point[2].x, "and another seed another one");
    Test_Check(root_of(&vine) > 0, "shoots grow beside the root, under it");
}

static void check_loose(void) {
    static Vine vine;
    for (int end = 0; end < ENDS; end++) {
        for (uint32_t seed = 1; seed <= SEEDS; seed++) {
            grow(VINE_LOOSE, end, seed, &vine);
            check_points(&vine, end);
            const int first = root_of(&vine), last = vine.trail.points - 1;
            Test_Check(fabsf(on_way(&vine, last, end).x - VINE_LOOSE_END) < 0.001f, "a way into the fog ends before its room");
            Test_Check(vine.point[last].half < 0.5f * vine.point[first].half && vine.point[last].light < 0.5f * vine.point[first].light,
                       "and gets thin and dark");
            for (int i = 0; i < vine.trail.points; i++) {
                Test_Check(on_way(&vine, i, end).x <= VINE_LOOSE_END + 0.001f, "nothing of it gives the room away");
            }
        }
    }
}

static void check_torn(void) {
    static Vine vine;
    for (int end = 0; end < ENDS; end++) {
        for (uint32_t seed = 1; seed <= SEEDS; seed++) {
            grow(VINE_TORN, end, seed, &vine);
            check_points(&vine, end);
            const float length = hypotf(k_to[end].x - k_from.x, k_to[end].y - k_from.y);
            int before = 0, after = 0, starts = 0;
            float from = 0.0f, to = 1.0f;
            for (int i = 0; i < vine.trail.points; i++) {
                const float share = on_way(&vine, i, end).x;
                before += share < 0.5f;
                after += share > 0.5f;
                starts += vine.point[i].starts;
                from = share < 0.5f ? fmaxf(from, share) : from;
                to = share > 0.5f ? fminf(to, share) : to;
                Test_Check(i == 0 || vine.point[i].starts || (share < 0.5f) == (on_way(&vine, i - 1, end).x < 0.5f), "no strand crosses the gap");
            }
            Test_Check(before > 4 && after > 4 && starts == 2 + 6, "both ends of a broken way stand, with three splinters each");
            Test_Check((to - from) * length > 0.5f, "and a gap is between them");
        }
    }
}

/* ---- the dots ------------------------------------------------------------------------------------------------------------- */

static MoTechQuad s_dots[MOST_DOTS];
static int s_count, s_refuse_at = -1;

static int take_dot(void *self, const MoTechQuad *quad) {
    (void)self;
    if (s_count == s_refuse_at) {
        return MOTECH_ERR_IO;
    }
    Test_Check(s_count < MOST_DOTS, "a way takes no flood of dots");
    s_dots[s_count++] = *quad;
    return MOTECH_OK;
}

static void check_dots(void) {
    static const uint8_t white[4] = {255, 255, 255, 255};
    static const MoTechImage picture = {1, 1, white};
    static const MoTechRendererApi api = {.draw_quad = take_dot};
    static const float cells[] = {0.5f, 2.2f, 4.865f, 9.73f};
    static Vine vine;
    grow(VINE_WHOLE, 6, 3, &vine);
    const MwuiNode node = {.kind = MWUI_FILL, .trail = &vine.trail, .rgb = 0xF29800, .cells = vine.box};
    for (size_t i = 0; i < sizeof cells / sizeof cells[0]; i++) {
        const float cell = cells[i];
        const MwuiBox box = {.node = &node, .rect = {40, 30, 40 + vine.box.w * cell, 30 + vine.box.h * cell}};
        s_count = 0;
        Test_Check(UI_TrailDraw(&api, &picture, &box, 200) == MOTECH_OK && s_count > vine.trail.points, "the way draws");
        const int root = root_of(&vine);
        int strands = 0;
        for (int k = 0; k < s_count; k++) {
            const MoTechRect at = s_dots[k].dst;
            Test_Check(s_dots[k].image == &picture && s_dots[k].color.a == 200 && s_dots[k].color.b == 0, "each dot has the colour of the way");
            Test_Check(s_dots[k].color.r > s_dots[k].color.g, "which is amber at every light");
            Test_Check(fabsf(at.w - at.h) < 0.001f, "and is round");
            if (k > 0) {
                const MoTechRect last = s_dots[k - 1].dst;
                const float gap = hypotf(at.x + 0.5f * at.w - last.x - 0.5f * last.w, at.y + 0.5f * at.h - last.y - 0.5f * last.h);
                strands += gap > 0.9f * fminf(at.w, last.w) && gap > 1.01f;
            }
        }
        int starts = 0;
        for (int k = 1; k <= root; k++) {
            starts += vine.point[k].starts;
        }
        Test_Check(strands <= starts, "the dots of a strand run into each other, so the line has no holes");
    }
    const MwuiBox box = {.node = &node, .rect = {0, 0, vine.box.w, vine.box.h}}, flat = {.node = &node};
    s_count = 0;
    s_refuse_at = 5;
    Test_Check(UI_TrailDraw(&api, &picture, &box, 255) == MOTECH_ERR_IO && s_count == 5, "a refusal ends it");
    s_refuse_at = -1;
    s_count = 0;
    Test_Check(UI_TrailDraw(&api, &picture, &flat, 255) == MOTECH_OK && s_count == 0, "a box with no area shows nothing");
    const MwuiNode bare = {.kind = MWUI_FILL, .cells = vine.box};
    const MwuiBox none = {.node = &bare, .rect = {0, 0, 10, 10}};
    Test_Check(UI_TrailDraw(&api, &picture, &none, 255) == MOTECH_ERR_CONTRACT, "a fill with no trail is refused");
}

/**
 * Runs the checks.
 * @return 0 when every check passed.
 */
int main(void) {
    check_whole();
    check_loose();
    check_torn();
    check_dots();
    return 0;
}
