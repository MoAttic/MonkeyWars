/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A map of places and the ways between them. See map_graph.h.
 */
#include "ui/screens/map_graph.h"

#include <math.h>
#include <stddef.h>

#include "ui/archive_art.h"

/** The width of a line and of the rim of a portrait in cells. */
static constexpr float LINE_WIDE = 3.0f, RIM = 3.0f;
/** The cells an upright leaves clear on its left, which the bars of a frame keep off its corner. */
static constexpr float SIDE_CLEAR = 1.0f;
/** The most a place may take the pointer from past its edge, in design units. */
static constexpr float SNAP = 12.0f;
/** The part of the way left a glide goes in a second, as a rate, and how near to its aim it stands. */
static constexpr float GLIDE_RATE = 5.2306f, GLIDE_STANDS = 0.004f;

/** The half size of each look in cells. */
static const MapPoint k_half[MAP_LOOK_COUNT] = {[MAP_LOOK_RING] = {4.0f, 4.0f},
                                                [MAP_LOOK_WIDE_RING] = {8.0f, 6.0f},
                                                [MAP_LOOK_PORTRAIT] = {10.5f, 15.5f},
                                                [MAP_LOOK_SMALL_PORTRAIT] = {7.5f, 11.0f},
                                                [MAP_LOOK_ARCHES] = {4.8f, 5.6f}};

/** The bends of the archive, which leave a place level and lean to the next one. The longest slope one is drawn for, which is no steeper
 * than it is wide, and how far its picture runs past the ends of the line, in cells. The slope it has in the archive, which it keeps at
 * least, and the slope under which a line is level. */
static const char k_bend_down[] = "0188", k_bend_up[] = "0191";
static constexpr float BEND_WIDE = 17.0f, BEND_HIGH = 12.0f, BEND_PAST = 1.0f, BEND_LEAN = 0.5f, BEND_LEAST = 1.0f;
/** The cap at the end of a way that turns to a portrait: how deep it is along the way, how wide across it, and how much of a frame it
 * holds when the way comes in just past a corner of it. */
static constexpr float CAP_DEEP = 3.0f, CAP_WIDE = 4.0f, CAP_HOLD = 2.0f;

/** A sloped wire of the archive, from corner to corner of its picture. */
typedef struct Wire {
    const char *key;
    float w, h;
} Wire;

/** Those that fall to the right, and those that rise. */
enum { FALLING = 3, RISING = 6 };
static const Wire k_falling[FALLING] = {{"0040", 35, 32}, {"0064", 34, 17}, {"0066", 35, 15}};
static const Wire k_rising[RISING] = {{"0017", 35, 72}, {"0018", 35, 58}, {"0039", 35, 42}, {"0050", 34, 30}, {"0065", 35, 17}, {"0076", 35, 14}};

/** The map being built and where its nodes go. */
typedef struct Drawing {
    const MapGraph *map;
    float size, line; /* the scale of the places and the width of a line */
    MwuiNode *node;
    int count, room;
} Drawing;

/** Adds a node. One past the room is counted, so the build refuses the map. */
static void add(Drawing *draw, MwuiNode node) {
    if (draw->count < draw->room) {
        draw->node[draw->count] = node;
    }
    draw->count++;
}

/** Adds a picture stretched over a box. */
static MwuiNode picture(const Drawing *draw, const char *key, MwuiCells cells, int alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = alpha, .cells = cells, .soft = draw->map->pane};
}

/** Tells whether rows of cells show between the ends of the pane. */
static bool in_view(const Drawing *draw, float top, float bottom) {
    const MwuiSoft *pane = &draw->map->pane;
    const bool scrolls = pane->rows > 0.0f, between = bottom > pane->top && top < pane->bottom;
    return !scrolls || between;
}

/** Finds the half size of a place. */
static MapPoint half_of(const Drawing *draw, const MapPlace *place) {
    return (MapPoint){k_half[place->look].x * draw->size, k_half[place->look].y * draw->size};
}

/** Tells whether a place is a portrait, which has straight sides. */
static bool is_portrait(const MapPlace *place) {
    return place->look == MAP_LOOK_PORTRAIT || place->look == MAP_LOOK_SMALL_PORTRAIT;
}

/**
 * Finds where a line from another point meets the edge of a place. A line round a corner meets a portrait straight on, so it stays level
 * or upright. A level one that comes in just past the head or the foot of its frame stays level too, and its cap reaches the frame.
 * @param draw The drawing.
 * @param place The place.
 * @param to The other point.
 * @param corner Whether that is a corner of the link.
 * @return The point on the edge.
 */
static MapPoint edge_of(const Drawing *draw, const MapPlace *place, MapPoint to, bool corner) {
    const MapPoint half = half_of(draw, place), from = place->at;
    const float dx = to.x - from.x, dy = to.y - from.y;
    float share = 0.0f;
    if (is_portrait(place) && corner) {
        const float past = fabsf(dy) - half.y;
        const bool beside = fabsf(dx) > half.x && past < CAP_HOLD * draw->size + 0.5f * draw->line;
        return (MapPoint){fminf(fmaxf(to.x, from.x - half.x), from.x + half.x),
                          beside ? to.y : fminf(fmaxf(to.y, from.y - half.y), from.y + half.y)};
    }
    if (is_portrait(place)) {
        const float across = dx != 0.0f ? half.x / fabsf(dx) : 1.0f;
        const float down = dy != 0.0f ? half.y / fabsf(dy) : 1.0f;
        share = fminf(across, down);
    } else if (half.x > 0.0f) {
        const float reach = sqrtf(dx * dx / (half.x * half.x) + dy * dy / (half.y * half.y));
        share = reach > 0.0f ? 1.0f / reach : 0.0f;
    }
    share = fminf(share, 1.0f);
    return (MapPoint){from.x + dx * share, from.y + dy * share};
}

/** Finds the wire that leans most like a line. */
static const Wire *wire_like(const Wire *wires, int count, float lean) {
    const Wire *best = &wires[0];
    for (int i = 1; i < count; i++) {
        if (fabsf(logf(lean * wires[i].w / wires[i].h)) < fabsf(logf(lean * best->w / best->h))) {
            best = &wires[i];
        }
    }
    return best;
}

/**
 * Adds a line: a bar, an upright, a bend for a short slope, or the wire that leans most like a long one, cut to the length of the line so
 * it keeps its width.
 * @param draw The drawing.
 * @param a One end.
 * @param b The other end.
 * @param alpha The draw alpha.
 */
static void add_line(Drawing *draw, MapPoint a, MapPoint b, int alpha) {
    const float x = fminf(a.x, b.x), y = fminf(a.y, b.y), w = fabsf(a.x - b.x), h = fabsf(a.y - b.y), wide = draw->line;
    const bool rises = (b.x - a.x) * (b.y - a.y) < 0.0f;
    const bool gentle = h <= w, near = w <= BEND_WIDE * draw->size && h <= BEND_HIGH * draw->size;
    const bool leans = h >= BEND_LEAST * draw->size && w >= wide;
    if (!in_view(draw, y - wide, y + h + wide)) {
        return;
    }
    if (gentle && near && leans) {
        const float past = BEND_PAST * draw->size, high = fmaxf(h, BEND_LEAN * w) + wide;
        add(draw, picture(draw, rises ? k_bend_up : k_bend_down, (MwuiCells){x - past, y + 0.5f * (h - high), w + 2.0f * past, high}, alpha));
        return;
    }
    if (h < wide && w >= h) {
        add(draw, picture(draw, UI_ART_LINK_BAR, (MwuiCells){x, y + 0.5f * (h - wide), fmaxf(w, 1.0f), wide}, alpha));
        return;
    }
    if (w < wide) { /* also a stub shorter than a line is wide */
        add(draw, picture(draw, UI_ART_LINK_UPRIGHT, (MwuiCells){x + 0.5f * (w - wide), y, wide, h}, alpha));
        return;
    }
    const Wire *wire = rises ? wire_like(k_rising, RISING, h / w) : wire_like(k_falling, FALLING, h / w);
    const float lean = wire->h / wire->w;
    const float part_w = fminf(wire->w, sqrtf(w * h / lean) * LINE_WIDE / draw->line), part_h = part_w * lean;
    MwuiNode node = picture(draw, wire->key, (MwuiCells){x, y, w, h}, alpha);
    /* A wire that rises runs through the lower left corner of its picture, one that falls through the upper left. */
    node.part = (MwuiCells){0.0f, rises ? wire->h - part_h : 0.0f, part_w, part_h};
    add(draw, node);
}

/** Lengthens a level line past a corner to the outer edge of the line that goes on from it, whose picture is clear on its left. */
static void fill_corner(const Drawing *draw, MapPoint *end, MapPoint other) {
    const float half = 0.5f * draw->line, clear = SIDE_CLEAR * draw->line / LINE_WIDE;
    if (fabsf(end->y - other.y) < 2.0f * half && end->x != other.x) {
        end->x += end->x > other.x ? half : clear - half;
    }
}

/** Shortens a level line that ends at a portrait to the outer part of its cap, which stands off the frame. */
static void stop_at_cap(const Drawing *draw, MapPoint *end, MapPoint from) {
    const float back = fminf((CAP_DEEP - SIDE_CLEAR) * draw->size, fabsf(end->x - from.x));
    if (fabsf(end->x - from.x) > fabsf(end->y - from.y)) {
        end->x += end->x > from.x ? -back : back;
    }
}

/**
 * Adds the cap where a way that turns ends at a portrait. One beside the head or the foot of the frame reaches along it.
 * @param draw The drawing.
 * @param place The portrait.
 * @param end The point on its edge.
 * @param from The corner before it.
 * @param alpha The draw alpha.
 */
static void add_cap(Drawing *draw, const MapPlace *place, MapPoint end, MapPoint from, int alpha) {
    const float deep = CAP_DEEP * draw->size, across = CAP_WIDE * draw->size;
    if (!in_view(draw, end.y - across, end.y + across)) {
        return;
    }
    if (fabsf(end.x - from.x) > fabsf(end.y - from.y)) {
        const float half = half_of(draw, place).y, hold = CAP_HOLD * draw->size;
        const float top = fminf(end.y - 0.5f * across, place->at.y + half - hold), foot = fmaxf(end.y + 0.5f * across, place->at.y - half + hold);
        add(draw, picture(draw, UI_ART_LINK_UPRIGHT, (MwuiCells){from.x < end.x ? end.x - deep : end.x, top, deep, foot - top}, alpha));
    } else {
        add(draw, picture(draw, UI_ART_LINK_BAR, (MwuiCells){end.x - 0.5f * across, from.y < end.y ? end.y - deep : end.y, across, deep}, alpha));
    }
}

/**
 * Finds the points of a link: the edge of its first place, its corners and the edge of its last place.
 * @param draw The drawing.
 * @param link The link.
 * @param point Receives the points, two more than it has corners.
 * @return False for a straight link between two places that touch, which has no line.
 */
static bool points_of(const Drawing *draw, const MapLink *link, MapPoint point[MAP_CORNERS + 2]) {
    const MapPlace *from = &draw->map->place[link->from], *to = &draw->map->place[link->to];
    const int last = link->corners + 1;
    const bool turns = link->corners > 0;
    for (int i = 1; i < last; i++) {
        point[i] = link->corner[i - 1];
    }
    point[0] = edge_of(draw, from, turns ? point[1] : to->at, turns);
    point[last] = edge_of(draw, to, turns ? point[last - 1] : from->at, turns);
    const float ahead = (point[last].x - point[0].x) * (to->at.x - from->at.x) + (point[last].y - point[0].y) * (to->at.y - from->at.y);
    return turns || ahead > 0.0f;
}

/** Fits an end of a line to what it meets there: a cap, or the line that goes on from a corner. */
static void fit_end(const Drawing *draw, MapPoint *end, MapPoint other, bool corner, bool cap) {
    if (corner) {
        fill_corner(draw, end, other);
    } else if (cap) {
        stop_at_cap(draw, end, other);
    }
}

/** Adds the lines of a link and its caps. */
static void add_link(Drawing *draw, const MapLink *link) {
    const MapPlace *from = &draw->map->place[link->from], *to = &draw->map->place[link->to];
    MapPoint point[MAP_CORNERS + 2];
    const int last = link->corners + 1, alpha = from->alpha < to->alpha ? from->alpha : to->alpha;
    if (alpha == 0 || !points_of(draw, link, point)) {
        return;
    }
    const bool cap_from = link->corners > 0 && is_portrait(from), cap_to = link->corners > 0 && is_portrait(to);
    for (int i = 0; i < last; i++) {
        MapPoint a = point[i], b = point[i + 1];
        fit_end(draw, &a, point[i + 1], i > 0, cap_from);
        fit_end(draw, &b, point[i], i + 1 < last, cap_to);
        add_line(draw, a, b, alpha);
    }
    if (cap_from) {
        add_cap(draw, from, point[0], point[1], alpha);
    }
    if (cap_to) {
        add_cap(draw, to, point[last], point[last - 1], alpha);
    }
}

/** Finds the box of a place. */
static MwuiCells box_of(const Drawing *draw, const MapPlace *place) {
    const MapPoint half = half_of(draw, place);
    return (MwuiCells){place->at.x - half.x, place->at.y - half.y, 2.0f * half.x, 2.0f * half.y};
}

/** The ring of the arches under the pointer, and the size of the picture in them as shares of their height. */
enum { ARCH_WHITE = 0xEEEEEC, FULL = 255 };
static constexpr float INSIDE_WIDE = 0.37f, INSIDE_HIGH = 0.43f;

/** Adds the tall ring of two arches, the picture in it and the white ring of the pointer over it. */
static void add_arches(Drawing *draw, const MapPlace *place, MwuiCells box) {
    static const char *const arch[2] = {UI_ART_ARCH_TOP, UI_ART_ARCH_FOOT}, *const lit[2] = {UI_ART_INK_ARCH_TOP, UI_ART_INK_ARCH_FOOT};
    const float half = 0.5f * box.h, wide = INSIDE_WIDE * box.h, high = INSIDE_HIGH * box.h;
    for (int i = 0; i < 2; i++) {
        const MwuiCells at = {box.x, box.y + (float)i * half, box.w, half};
        MwuiNode white = picture(draw, lit[i], at, FULL);
        white.rgb = ARCH_WHITE;
        white.id = place->row;
        white.lights = MWUI_LIGHTS_POINTED;
        add(draw, picture(draw, arch[i], at, place->alpha));
        if (place->row != 0) {
            add(draw, white);
        }
    }
    add(draw, picture(draw, place->portrait, (MwuiCells){place->at.x - 0.5f * wide, place->at.y - 0.5f * high, wide, high}, place->alpha));
}

/** Gives the mark of a look. */
static MwuiMark mark_of(const MapPlace *place) {
    if (place->look == MAP_LOOK_ARCHES) {
        return MWUI_MARK_BRACKETS;
    }
    return is_portrait(place) ? MWUI_MARK_FRAME : MWUI_MARK_RING;
}

/** Adds the picture of a place. */
static void add_place(Drawing *draw, const MapPlace *place) {
    const MwuiCells box = box_of(draw, place);
    const float rim = RIM * draw->size, middle = 0.5f * box.w;
    if (place->alpha == 0 || place->look == MAP_LOOK_NONE || !in_view(draw, box.y, box.y + box.h)) {
        return;
    }
    if (place->look == MAP_LOOK_RING) {
        add(draw, picture(draw, UI_ART_LINK_RING, box, place->alpha));
        return;
    }
    if (place->look == MAP_LOOK_WIDE_RING) {
        add(draw, picture(draw, UI_ART_LINK_LEFT, (MwuiCells){box.x, box.y, middle, box.h}, place->alpha));
        add(draw, picture(draw, UI_ART_LINK_RIGHT, (MwuiCells){box.x + middle, box.y, middle, box.h}, place->alpha));
        return;
    }
    if (place->look == MAP_LOOK_ARCHES) {
        add_arches(draw, place, box);
        return;
    }
    const float clear = SIDE_CLEAR * draw->size, inside = clear - 2.0f * rim; /* the picture runs under the clear edge of the far bars */
    MwuiNode face = picture(draw, place->portrait, (MwuiCells){box.x + rim, box.y + rim, box.w + inside, box.h + inside}, place->alpha);
    face.fit = MWUI_FIT_COVER;
    add(draw, face);
    for (int i = 0; i < 2; i++) {
        const float far = (float)i;
        add(draw, picture(draw, UI_ART_LINK_BAR, (MwuiCells){box.x + clear, box.y + far * (box.h - rim), box.w - clear, rim}, place->alpha));
        add(draw, picture(draw, UI_ART_LINK_UPRIGHT, (MwuiCells){box.x + far * (box.w - rim), box.y + rim, rim, box.h + inside}, place->alpha));
    }
}

/** Adds the row of a place. One whose middle is behind an end of the pane has no area. */
static void add_row(Drawing *draw, const MapPlace *place) {
    const MwuiSoft *pane = &draw->map->pane;
    const bool scrolls = pane->rows > 0.0f, between = place->at.y > pane->top && place->at.y < pane->bottom;
    const bool shown = !scrolls || between;
    if (place->row == 0) {
        return;
    }
    const float y = scrolls ? fminf(fmaxf(place->at.y, pane->top), pane->bottom) : place->at.y;
    add(draw, (MwuiNode){.kind = MWUI_BUTTON, .id = place->row, .bare = 1, .wheels = draw->map->wheels, .press = MWUI_PRESS_PICKS, .snap = SNAP,
                         .step = place->step, .cells = shown ? box_of(draw, place) : (MwuiCells){place->at.x, y, 0.0f, 0.0f}});
}

/** Adds the mark of a place that takes the cursor or is finished. */
static void add_mark(Drawing *draw, const MapPlace *place) {
    const MwuiCells box = box_of(draw, place);
    const bool marked = place->row != 0 || place->done;
    if (marked && place->look != MAP_LOOK_NONE && in_view(draw, box.y, box.y + box.h)) {
        add(draw, (MwuiNode){.kind = MWUI_MARK, .id = place->row, .mark = mark_of(place), .done = place->done,
                             .cells = box, .soft = draw->map->pane});
    }
}

/** Tells whether every link of a map joins two places it has. */
static bool links_known(const MapGraph *map) {
    for (int i = 0; i < map->links; i++) {
        const MapLink *link = &map->link[i];
        const bool from = link->from >= 0 && link->from < map->places, to = link->to >= 0 && link->to < map->places;
        const bool bent = link->corners >= 0 && link->corners <= MAP_CORNERS;
        if (!from || !to || !bent) {
            return false;
        }
    }
    return true;
}

bool MapGraph_Build(const MapGraph *map, MwuiNode *nodes, int room, MwuiNode pages[MAP_PAGES]) {
    static void (*const place_parts[MAP_PAGES])(Drawing *, const MapPlace *) = {
        [MAP_PAGE_PLACES] = add_place, [MAP_PAGE_ROWS] = add_row, [MAP_PAGE_MARKS] = add_mark};
    Drawing draw = {.map = map, .size = map->size > 0.0f ? map->size : 1.0f, .node = nodes, .room = room};
    draw.line = map->line > 0.0f ? map->line : LINE_WIDE * draw.size;
    const bool known = links_known(map);
    for (int page = 0; page < MAP_PAGES; page++) {
        const int first = draw.count;
        for (int i = 0; known && page == MAP_PAGE_LINKS && i < map->links; i++) {
            add_link(&draw, &map->link[i]);
        }
        for (int i = 0; known && page != MAP_PAGE_LINKS && i < map->places; i++) {
            place_parts[page](&draw, &map->place[i]);
        }
        pages[page] = (MwuiNode){.kind = MWUI_PAGE, .children = nodes + first, .child_count = draw.count - first};
    }
    const bool fits = known && draw.count <= room;
    for (int page = 0; !fits && page < MAP_PAGES; page++) {
        pages[page] = (MwuiNode){.kind = MWUI_PAGE};
    }
    return fits;
}

bool MapGlide_Step(MapGlide *glide, double seconds) {
    if (glide->at == glide->aim) {
        return false;
    }
    glide->at += (glide->aim - glide->at) * (1.0f - expf(-GLIDE_RATE * (float)seconds));
    if (fabsf(glide->aim - glide->at) < GLIDE_STANDS) {
        glide->at = glide->aim;
    }
    return true;
}
