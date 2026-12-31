/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lines of the menus, drawn from the pictures of the menu archive: the ways of a map (map_graph.h) and the wire from an
 * icon of a rack to the dot of its 3D weapon (weapon_select.h).
 *
 * A line runs between two points wherever they are. A level or an upright one is a bar, a short slope is a bend and a long slope is
 * the archive wire that leans most like it, cut to its length so it keeps its width. The lines of a way meet at its corners.
 */
#ifndef UI_SCREENS_WIRE_LINE_H
#define UI_SCREENS_WIRE_LINE_H

#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The width of a line of the archive in cells, and the cells its upright leaves clear on its left. */
static constexpr float WIRE_WIDE = 3.0f, WIRE_CLEAR = 1.0f;
/** How much of a frame the cap of a way holds when the way comes in just past a corner of it. */
static constexpr float WIRE_CAP_HOLD = 2.0f;

/** A point of the page in cells of the menu grid. */
typedef struct WirePoint {
    float x, y;
} WirePoint;

/** What the lines are made of. */
typedef enum WireLook {
    WIRE_LOOK_LINK, /* the ways of a map, whose slopes end at the edge of a place */
    WIRE_LOOK_LEAD, /* the wire of a rack, whose slope goes on from a level wire and is as wide as that at both ends */
    WIRE_LOOK_COUNT
} WireLook;

/** Where lines are drawn, and how. The nodes are valid as long as their room is. */
typedef struct WirePen {
    MwuiNode *node;
    int count, room; /* a node past the room is counted and not kept, so the owner can refuse the page */
    WireLook look;
    float size;    /* how much larger than in the archive the joints are */
    float line;    /* the width of a line in cells */
    int alpha;
    MwuiSoft pane; /* the pane the lines scroll behind, all zeros for lines that stand */
    MwuiHold hold; /* where the ends of a line stay on a wide page, and what they do with the cells its bays gain */
    MwuiGrow grow;
} WirePen;

/** The rows of the frame of a portrait a way ends at. */
typedef struct WireFrame {
    float middle, half;
} WireFrame;

/** A way of lines round some corners. */
typedef struct WireWay {
    const WirePoint *point;
    int points;
    const WireFrame *from, *to; /* the frame at each end that has a cap, nullptr for none */
} WireWay;

/** The most nodes a way takes: a line between each two points and two caps. */
#define WIRE_WAY_NODES(points) ((points) - 1 + 2)

/** A wire from a part at the inner edge of a bay to a point in the middle of the page. */
typedef struct WireLead {
    WirePoint from, to;
    float elbow; /* the column it bends at */
    float gives; /* the share of the cells of a wide window the bay takes (bay_motion.h) */
} WireLead;

/** The most nodes a lead takes. */
enum { WIRE_LEAD_NODES = 2 };

/** Adds a node. */
void WirePen_Put(WirePen *pen, MwuiNode node);

/**
 * Builds a picture stretched over a box, behind the pane of the pen.
 * @param pen The pen.
 * @param key The image key.
 * @param cells The box.
 * @param alpha The draw alpha.
 * @return The node.
 */
MwuiNode WirePen_Picture(const WirePen *pen, const char *key, MwuiCells cells, int alpha);

/**
 * Tells whether rows of cells show between the ends of the pane.
 * @param pen The pen.
 * @param top The first row.
 * @param bottom The last row.
 * @return True for rows that show, and for a pen with no pane.
 */
bool WirePen_Shows(const WirePen *pen, float top, float bottom);

/**
 * Adds one line.
 * @param pen The pen.
 * @param a One end.
 * @param b The other end.
 */
void WirePen_Line(WirePen *pen, WirePoint a, WirePoint b);

/**
 * Adds a way: its lines, which fill its corners, and the caps on the frames at its ends.
 * @param pen The pen.
 * @param way The way.
 */
void WirePen_Way(WirePen *pen, const WireWay *way);

/**
 * Adds a lead. Its level piece stays with the bay and its slope widens from the elbow to the middle of the page, so it bends beside
 * its bay in every window. A lead whose ends are no further apart than it is wide runs level as one piece.
 * @param pen The pen, whose hold and grow it leaves as they are.
 * @param lead The lead, from the left or from the right.
 */
void WirePen_Lead(WirePen *pen, const WireLead *lead);

#ifdef __cplusplus
}
#endif

#endif
