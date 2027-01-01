/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A map of places and the ways between them. See map_graph.h.
 */
#include "ui/screens/map_graph.h"

#include <math.h>
#include <stddef.h>

#include "ui/archive_art.h"
#include "ui/ui_shade.h"

/** The width of the rim of a portrait in cells. */
static constexpr float RIM = 3.0f;

/** The half size of each look in cells. */
static const MapPoint k_half[MAP_LOOK_COUNT] = {[MAP_LOOK_RING] = {4.0f, 4.0f},
                                                [MAP_LOOK_WIDE_RING] = {8.0f, 6.0f},
                                                [MAP_LOOK_PORTRAIT] = {10.5f, 15.5f},
                                                [MAP_LOOK_SMALL_PORTRAIT] = {7.5f, 11.0f},
                                                [MAP_LOOK_ARCHES] = {4.8f, 5.6f}};

/** The map being built and the pen that draws it, which holds the scale of the places and where the nodes go. */
typedef struct Drawing {
    const MapGraph *map;
    WirePen pen;
} Drawing;

/** Finds the half size of a place. */
static MapPoint half_of(const Drawing *draw, const MapPlace *place) {
    return (MapPoint){k_half[place->look].x * draw->pen.size, k_half[place->look].y * draw->pen.size};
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
        const bool beside = fabsf(dx) > half.x && past < WIRE_CAP_HOLD * draw->pen.size + 0.5f * draw->pen.line;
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

/** The colour of a way that winds, which is that of the rings of the archive in full light, and the light of one with none left. */
static constexpr uint32_t VINE_RGB = 0xF29800;
static constexpr float VINE_DIM = 0.25f;

/** Gives the light of a way that winds where it meets a place. */
static float vine_light(const MapPlace *place) {
    return VINE_DIM + (1.0f - VINE_DIM) * fminf((float)place->alpha / (float)MAP_ALPHA_DONE, 1.0f);
}

/** Adds a link that winds. It is solid, so its dots do not show where they lie over each other, and its light is in its colour. */
static void add_vine(Drawing *draw, const MapLink *link, MapVine *vine) {
    const MapPlace *from = &draw->map->place[link->from], *to = &draw->map->place[link->to];
    MapPoint point[MAP_CORNERS + 2];
    const bool dark = from->alpha == 0 || to->alpha == 0;
    if (dark || !points_of(draw, link, point)) {
        return;
    }
    const VineWay way = {.from = point[0], .to = point[1], .seed = vine->seed, .form = vine->form, .light_from = vine_light(from),
                         .light_to = vine_light(to)};
    const float top = fminf(way.from.y, way.to.y) - VINE_REACH, foot = fmaxf(way.from.y, way.to.y) + VINE_REACH;
    if (!WirePen_Shows(&draw->pen, top, foot)) {
        return;
    }
    Vine_Grow(&way, &vine->grown);
    WirePen_Put(&draw->pen, (MwuiNode){.kind = MWUI_FILL, .trail = &vine->grown.trail, .rgb = VINE_RGB, .cells = vine->grown.box,
                                       .soft = draw->map->pane});
}

/** Adds the lines of a link and its caps. */
static void add_link(Drawing *draw, const MapLink *link) {
    const MapPlace *from = &draw->map->place[link->from], *to = &draw->map->place[link->to];
    MapPoint point[MAP_CORNERS + 2];
    const int alpha = from->alpha < to->alpha ? from->alpha : to->alpha;
    if (alpha == 0 || !points_of(draw, link, point)) {
        return;
    }
    const WireFrame first = {from->at.y, half_of(draw, from).y}, last = {to->at.y, half_of(draw, to).y};
    WireWay way = {.point = point, .points = link->corners + 2};
    if (link->corners > 0 && is_portrait(from)) {
        way.from = &first;
    }
    if (link->corners > 0 && is_portrait(to)) {
        way.to = &last;
    }
    draw->pen.alpha = alpha;
    WirePen_Way(&draw->pen, &way);
}

/** Adds a link as the ways of its map are. */
static void add_way(Drawing *draw, int index) {
    const MapGraph *map = draw->map;
    if (map->vine != nullptr) {
        add_vine(draw, &map->link[index], &map->vine[index]);
    } else {
        add_link(draw, &map->link[index]);
    }
}

/** Finds the box of a place. */
static MwuiCells box_of(const Drawing *draw, const MapPlace *place) {
    const MapPoint half = half_of(draw, place);
    return (MwuiCells){place->at.x - half.x, place->at.y - half.y, 2.0f * half.x, 2.0f * half.y};
}

/** The size of the picture in the arches as shares of their height. */
static constexpr float INSIDE_WIDE = 0.37f, INSIDE_HIGH = 0.43f;

/**
 * Adds a picture of a place that lights up: it pulses while the cursor stands on the row, and its light over it does under the pointer. Both
 * are the picture of the archive, filtered as every other, so the light is as soft as the ring.
 */
static void add_lit(Drawing *draw, const MapPlace *place, const char *key, MwuiCells at) {
    MwuiNode picture = WirePen_Picture(&draw->pen, key, at, place->alpha);
    picture.id = place->row;
    WirePen_Put(&draw->pen, picture);
    if (place->row != 0) {
        picture.lights = MWUI_LIGHTS_POINTED;
        WirePen_Put(&draw->pen, picture);
    }
}

/**
 * Adds the soft light behind a place while the cursor or the pointer is on it. It reaches past the place on every side, so it shows round
 * a picture with no clear part.
 */
static void add_glow(Drawing *draw, const MapPlace *place, MwuiCells box, MwuiLights lights) {
    static constexpr float REACH = (float)UI_SHADE_GLOW_REACH;
    WirePen_Put(&draw->pen, (MwuiNode){.kind = MWUI_FILL, .id = place->row, .glow = REACH, .lights = lights, .soft = draw->map->pane,
                                       .cells = {box.x - REACH, box.y - REACH, box.w + 2.0f * REACH, box.h + 2.0f * REACH}});
}

/** Adds the tall ring of two arches and the picture in it. */
static void add_arches(Drawing *draw, const MapPlace *place, MwuiCells box) {
    const float half = 0.5f * box.h, wide = INSIDE_WIDE * box.h, high = INSIDE_HIGH * box.h;
    add_lit(draw, place, UI_ART_ARCH_TOP, (MwuiCells){box.x, box.y, box.w, half});
    add_lit(draw, place, UI_ART_ARCH_FOOT, (MwuiCells){box.x, box.y + half, box.w, half});
    add_lit(draw, place, place->portrait, (MwuiCells){place->at.x - 0.5f * wide, place->at.y - 0.5f * high, wide, high});
}

/** Tells whether the picture of a place lights up itself. */
static bool is_lit(const Drawing *draw, const MapPlace *place) {
    const bool ring = draw->map->lights && place->look == MAP_LOOK_RING;
    return ring || place->look == MAP_LOOK_ARCHES;
}

/** Adds the picture of a place. */
static void add_place(Drawing *draw, const MapPlace *place) {
    const MwuiCells box = box_of(draw, place);
    const float rim = RIM * draw->pen.size, middle = 0.5f * box.w;
    if (place->alpha == 0 || place->look == MAP_LOOK_NONE || !WirePen_Shows(&draw->pen, box.y, box.y + box.h)) {
        return;
    }
    const bool glows = is_portrait(place) || is_lit(draw, place);
    if (place->row != 0 && glows) {
        add_glow(draw, place, box, MWUI_LIGHTS_CHOSEN);
    }
    if (place->row != 0 && is_portrait(place)) {
        add_glow(draw, place, box, MWUI_LIGHTS_POINTED); /* a ring has a light of its own under the pointer */
    }
    if (place->look == MAP_LOOK_RING && is_lit(draw, place)) {
        add_lit(draw, place, UI_ART_LINK_RING, box);
        return;
    }
    if (place->look == MAP_LOOK_RING) {
        WirePen_Put(&draw->pen, WirePen_Picture(&draw->pen, UI_ART_LINK_RING, box, place->alpha));
        return;
    }
    if (place->look == MAP_LOOK_WIDE_RING) {
        WirePen_Put(&draw->pen, WirePen_Picture(&draw->pen, UI_ART_LINK_LEFT, (MwuiCells){box.x, box.y, middle, box.h}, place->alpha));
        WirePen_Put(&draw->pen, WirePen_Picture(&draw->pen, UI_ART_LINK_RIGHT, (MwuiCells){box.x + middle, box.y, middle, box.h}, place->alpha));
        return;
    }
    if (place->look == MAP_LOOK_ARCHES) {
        add_arches(draw, place, box);
        return;
    }
    const float clear = WIRE_CLEAR * draw->pen.size, inside = clear - 2.0f * rim; /* the picture runs under the clear edge of the far bars */
    MwuiNode face = WirePen_Picture(&draw->pen, place->portrait, (MwuiCells){box.x + rim, box.y + rim, box.w + inside, box.h + inside}, place->alpha);
    face.fit = MWUI_FIT_COVER;
    WirePen_Put(&draw->pen, face);
    for (int i = 0; i < 2; i++) {
        const float far = (float)i;
        WirePen_Put(&draw->pen, WirePen_Picture(&draw->pen, UI_ART_LINK_BAR, (MwuiCells){box.x + clear, box.y + far * (box.h - rim), box.w - clear, rim}, place->alpha));
        WirePen_Put(&draw->pen, WirePen_Picture(&draw->pen, UI_ART_LINK_UPRIGHT, (MwuiCells){box.x + far * (box.w - rim), box.y + rim, rim, box.h + inside}, place->alpha));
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
    const MwuiPress moves = draw->map->hovers ? MWUI_PRESS_FOCUSES : MWUI_PRESS_PICKS;
    const MwuiPress press = draw->map->marks ? MWUI_PRESS_KEEPS : moves;
    WirePen_Put(&draw->pen, (MwuiNode){.kind = MWUI_BUTTON, .id = place->row, .bare = 1, .wheels = draw->map->wheels, .press = press,
                         .step = place->step, .cells = shown ? box_of(draw, place) : (MwuiCells){place->at.x, y, 0.0f, 0.0f}});
}

/** Adds the mark of a ring that takes the cursor or is finished. A portrait and a place that lights up have their glow instead. */
static void add_mark(Drawing *draw, const MapPlace *place) {
    const MwuiCells box = box_of(draw, place);
    const bool marked = place->row != 0 || place->done, ringed = place->look == MAP_LOOK_RING || place->look == MAP_LOOK_WIDE_RING;
    const bool has_mark = marked && ringed && !is_lit(draw, place);
    if (!has_mark || !WirePen_Shows(&draw->pen, box.y, box.y + box.h)) {
        return;
    }
    WirePen_Put(&draw->pen, (MwuiNode){.kind = MWUI_MARK, .id = place->row, .mark = MWUI_MARK_RING, .done = place->done, .cells = box,
                                       .soft = draw->map->pane});
}

/** Tells whether every link of a map joins two places it has. */
static bool links_known(const MapGraph *map) {
    for (int i = 0; i < map->links; i++) {
        const MapLink *link = &map->link[i];
        const bool from = link->from >= 0 && link->from < map->places, to = link->to >= 0 && link->to < map->places;
        const bool bent = link->corners >= 0 && link->corners <= (map->vine != nullptr ? 0 : MAP_CORNERS);
        if (!from || !to || !bent) {
            return false;
        }
    }
    return true;
}

bool MapGraph_Build(const MapGraph *map, MwuiNode *nodes, int room, MwuiNode pages[MAP_PAGES]) {
    static void (*const place_parts[MAP_PAGES])(Drawing *, const MapPlace *) = {
        [MAP_PAGE_PLACES] = add_place, [MAP_PAGE_ROWS] = add_row, [MAP_PAGE_MARKS] = add_mark};
    const float size = map->size > 0.0f ? map->size : 1.0f;
    Drawing draw = {.map = map,
                    .pen = {.node = nodes,
                            .room = room,
                            .look = WIRE_LOOK_LINK,
                            .size = size,
                            .line = map->line > 0.0f ? map->line : WIRE_WIDE * size,
                            .pane = map->pane}};
    const bool known = links_known(map);
    for (int page = 0; page < MAP_PAGES; page++) {
        const int first = draw.pen.count;
        for (int i = 0; known && page == MAP_PAGE_LINKS && i < map->links; i++) {
            add_way(&draw, i);
        }
        for (int i = 0; known && page != MAP_PAGE_LINKS && i < map->places; i++) {
            place_parts[page](&draw, &map->place[i]);
        }
        pages[page] = (MwuiNode){.kind = MWUI_PAGE, .children = nodes + first, .child_count = draw.pen.count - first};
    }
    const bool fits = known && draw.pen.count <= room;
    for (int i = 0; fits && i < draw.pen.count; i++) {
        nodes[i].cells.x -= map->left;
    }
    for (int page = 0; !fits && page < MAP_PAGES; page++) {
        pages[page] = (MwuiNode){.kind = MWUI_PAGE};
    }
    return fits;
}
