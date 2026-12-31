/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_wire_line.c
 * @brief A line takes the picture of its slope, a way fills its corners and caps its frames, and a lead bends beside its rack.
 */
#include <math.h>
#include <string.h>

#include "test_check.h"
#include "ui/archive_art.h"
#include "ui/screens/wire_line.h"
#include "wire_art.h"

enum { ROOM = 8 };
static MwuiNode s_nodes[ROOM];

/** Gives a pen of a look at the size of the archive. */
static WirePen pen_of(WireLook look, float line) {
    memset(s_nodes, 0, sizeof s_nodes);
    return (WirePen){.node = s_nodes, .room = ROOM, .look = look, .size = 1.0f, .line = line, .alpha = 200};
}

/** Tells whether two numbers are the same to a hundredth of a cell. */
static bool near(float a, float b) {
    return fabsf(a - b) < 0.01f;
}

/** Each kind of line, drawn from either end. */
static void check_kinds(void) {
    static const struct {
        WirePoint a, b;
        const char *key;
    } lines[] = {{{10, 20}, {50, 20}, UI_ART_LINK_BAR},
                 {{10, 20}, {10, 60}, UI_ART_LINK_UPRIGHT},
                 {{10, 20}, {24, 27}, "0188"},
                 {{10, 27}, {24, 20}, "0191"},
                 {{10, 20}, {45, 52}, "0040"},
                 {{10, 92}, {45, 20}, "0017"},
                 {{10, 34}, {45, 20}, "0076"}};
    for (size_t i = 0; i < 2 * (sizeof lines / sizeof lines[0]); i++) {
        const WirePoint a = i % 2 ? lines[i / 2].b : lines[i / 2].a, b = i % 2 ? lines[i / 2].a : lines[i / 2].b;
        WirePen pen = pen_of(WIRE_LOOK_LINK, WIRE_WIDE);
        WirePen_Line(&pen, a, b);
        Test_Check(pen.count == 1 && strcmp(s_nodes[0].text_key, lines[i / 2].key) == 0, "a line is the picture of its slope");
        Test_Check(s_nodes[0].alpha == 200 && s_nodes[0].hold == MWUI_HOLD_PAGE, "with the light and the hold of its pen");
        Test_Check(s_nodes[0].cells.w > 0.0f && s_nodes[0].cells.h > 0.0f, "and a size");
        Test_Check(WireArt_Draws(&s_nodes[0]), "and no more than the picture");
    }
}

/** A slope is cut from the corner its wire runs through, so a wider pen takes less of the picture. */
static void check_cut(void) {
    WirePen thin = pen_of(WIRE_LOOK_LINK, WIRE_WIDE);
    WirePen_Line(&thin, (WirePoint){10, 92}, (WirePoint){45, 20});
    const MwuiCells whole = s_nodes[0].part;
    Test_Check(near(whole.w, 35) && near(whole.h, 72) && near(whole.y, 0), "a line as long as the wire takes all of it");
    WirePen thick = pen_of(WIRE_LOOK_LINK, 2.0f * WIRE_WIDE);
    WirePen_Line(&thick, (WirePoint){10, 92}, (WirePoint){45, 20});
    const MwuiCells part = s_nodes[0].part;
    Test_Check(near(part.w, 17.5f) && near(part.y + part.h, 72), "one twice as wide takes half, from the lower left corner");
}

/** A way round a corner has a cap on each frame, and its lines meet. */
static void check_way(void) {
    static const WirePoint points[] = {{40, 20}, {80, 20}, {80, 60}};
    static const WireFrame first = {20, 15}, last = {75, 15};
    WirePen pen = pen_of(WIRE_LOOK_LINK, WIRE_WIDE);
    WirePen_Way(&pen, &(const WireWay){.point = points, .points = 3, .from = &first, .to = &last});
    Test_Check(pen.count == WIRE_WAY_NODES(3), "two lines and two caps");
    const MwuiCells level = s_nodes[0].cells, upright = s_nodes[1].cells;
    Test_Check(near(level.x, 42) && near(level.x + level.w, upright.x + upright.w), "the level line runs from its cap to the outer edge of the corner");
    Test_Check(near(upright.y, 20) && near(upright.y + upright.h, 60), "the upright one goes on from there");
    Test_Check(near(s_nodes[2].cells.x, 40) && near(s_nodes[2].cells.h, 4) && near(s_nodes[3].cells.y + s_nodes[3].cells.h, 60),
               "and the caps lie on the frames");
    WirePen bare = pen_of(WIRE_LOOK_LINK, WIRE_WIDE);
    WirePen_Way(&bare, &(const WireWay){.point = points, .points = 3});
    Test_Check(bare.count == 2 && near(s_nodes[0].cells.x, 40), "a way with no frames has no caps");
}

/** A line behind an end of the pane is left out, and a node past the room is counted and not written. */
static void check_bounds(void) {
    WirePen pen = pen_of(WIRE_LOOK_LINK, WIRE_WIDE);
    pen.pane = (MwuiSoft){.top = 30, .bottom = 90, .rows = 8};
    WirePen_Line(&pen, (WirePoint){10, 10}, (WirePoint){50, 10});
    Test_Check(pen.count == 0, "a line over the pane is not drawn");
    WirePen_Line(&pen, (WirePoint){10, 60}, (WirePoint){50, 60});
    Test_Check(pen.count == 1 && s_nodes[0].soft.rows > 0.0f, "one behind it clears with it");
    pen.room = 1;
    WirePen_Line(&pen, (WirePoint){10, 70}, (WirePoint){50, 70});
    Test_Check(pen.count == 2 && s_nodes[1].text_key == nullptr, "one past the room is counted alone");
}

/** A lead from every row of either side to a dot: it bends at its elbow, its pieces meet and it ends at the dot. */
static void check_leads(void) {
    static constexpr float WIDE = 4.0f, DOT_Y = 100.0f, GIVES = 0.5f;
    for (int i = 0; i < 2 * 160; i++) {
        const bool right = i % 2 != 0;
        const int row = 20 + i / 2;
        const float y = (float)row, edge = right ? 199.0f : 85.0f, elbow = right ? 177.0f : 107.0f;
        WirePen pen = pen_of(WIRE_LOOK_LEAD, WIDE);
        WirePen_Lead(&pen, &(const WireLead){.from = {edge, y}, .to = {141, DOT_Y}, .elbow = elbow, .gives = GIVES});
        const bool level = fabsf(y - DOT_Y) < WIDE;
        Test_Check(pen.count == (level ? 1 : WIRE_LEAD_NODES) && pen.count <= WIRE_LEAD_NODES, "a lead is a level piece and a slope, or one piece");
        Test_Check(pen.hold == MWUI_HOLD_PAGE && !(pen.grow.w < 0.0f), "the pen is as it was");
        const MwuiNode *start = &s_nodes[0], *end = &s_nodes[pen.count - 1];
        Test_Check(strcmp(start->text_key, UI_ART_WIRE) == 0 && near(start->cells.y + 0.5f * start->cells.h, y) && near(start->cells.h, WIDE),
                   "it leaves its icon level");
        Test_Check(near(right ? start->cells.x + start->cells.w : start->cells.x, edge), "at the edge of the rack");
        Test_Check(near(right ? end->cells.x : end->cells.x + end->cells.w, 141), "and ends at the column of the dot");
        Test_Check(end->hold == (right ? MWUI_HOLD_CENTRE_RIGHT : MWUI_HOLD_LEFT_CENTRE) && near(end->grow.w, -GIVES) &&
                       near(end->grow.x, right ? 0.0f : GIVES),
                   "its last piece gives way to the bay and stays at the middle");
        if (level) {
            continue;
        }
        const MwuiCells slope = end->cells;
        Test_Check(start->hold == (right ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT) && near(start->grow.x, right ? -GIVES : GIVES) && near(start->grow.w, 0.0f),
                   "its first piece moves with the bay");
        Test_Check(near(right ? start->cells.x : start->cells.x + start->cells.w, elbow) && near(right ? slope.x + slope.w : slope.x, elbow),
                   "the two meet at the elbow");
        const bool down = y < DOT_Y;
        Test_Check(near(down ? slope.y : slope.y + slope.h, down ? y - 0.5f * WIDE : y + 0.5f * WIDE) &&
                       near(down ? slope.y + slope.h : slope.y, down ? DOT_Y + 0.5f * WIDE : DOT_Y - 0.5f * WIDE),
                   "with no step, and the slope is as wide as the level piece at both ends");
        Test_Check(slope.h > 0.0f && end->part.w > 0.0f && end->part.h > 0.0f, "whatever its slope is");
        Test_Check(WireArt_Draws(end), "and the renderer draws it");
    }
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void) {
    check_kinds();
    check_cut();
    check_way();
    check_bounds();
    check_leads();
    return 0;
}
