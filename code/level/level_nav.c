/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Turns the baked polygons and off mesh links of an arena into the point graph the game steers by.
 * The game walks straight from point to point, so two points are joined only where MoTech finds
 * such a straight way. Where the mesh is walkable and the points still fall apart, they are joined
 * along the polygons between them. */
#include "level/level_nav.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <motech/nav.h>

#include "level/level_items.h"
#include "level/level_mesh.h"
#include "level/level_root.h"
#include "qcommon/com_json.h"

/* A link names its ends in 16 bits, which is the one bound on the points of a graph. The game collects at most 64
 * neighbours of a point. */
enum { POINT_MOST = UINT16_MAX, NEIGHBOUR_LIMIT = 64 };

/* Point flags, in the high half of the attribute word. */
static constexpr uint32_t POINT_ITEM = 0x01U << 16U;
static constexpr uint32_t POINT_WATER = 0x10U << 16U;
static constexpr uint32_t POINT_DEEP = 0x20U << 16U;
static constexpr uint32_t POINT_TIGHT = 0x100U << 16U; /* a bot gets to it before it turns to the next one */
static constexpr uint32_t POINT_PLATFORM = 0x200U << 16U;

/* Link kinds of the game. */
enum { WALK = 1, INTO_WATER = 2, FALL = 3, CLIMB = 4, PLATFORM = 5, SWIM = 7, LEAP = 8 };

/* Lengths in game units. */
static constexpr float JOIN_REACH = 1365.0F; /* the longest straight link */
static constexpr float CLEARANCE = 40.0F;    /* a point this near a line stands on it */
static constexpr float EYE_HEIGHT = 75.0F;
static constexpr float LEAP_RISE = 256.0F; /* the highest jump */
static constexpr float TURN_REACH = 100.0F; /* this far from a point that is not tight a bot turns to the next */
static constexpr float PART_REACH = 8.0F * LEVEL_UNITS_PER_METRE;
static constexpr float SHORE_APART = 4.0F * LEVEL_UNITS_PER_METRE;

static constexpr float GROUND_REACH = 0.7F; /* metres that a polygon may miss the ground by */

/* The snap reach of the bake, metres: sideways, down and up. */
static const MoTechNavReach REACH = {1.7F, 2.0F, 0.5F};

typedef struct Point {
    float at[3]; /* units */
    uint32_t attributes;
    MoTechNavPoint place; /* on the mesh, metres */
    int part; /* the polygons joined over shared edges, -1 for a point under water off the mesh */
    MoTechNavArea area;
} Point;

typedef struct Link {
    uint16_t first, second;
    uint8_t kind, unused;
} Link;

typedef struct PointRow {
    float at[3];
    uint32_t attributes;
} PointRow;

static_assert(sizeof(PointRow) == 16 && sizeof(Link) == 6, "the record forms of the game");

typedef struct Graph {
    const LevelSource *source;
    MoTechNavMesh *nav;
    int *part; /* one for each polygon */
    int polys;
    Point *point; /* point and degree have room for point_room rows */
    uint8_t *degree;
    uint32_t points, point_room;
    Link *link;
    uint32_t links, link_room;
    uint32_t *start;
    uint32_t starts;
    int way_on[2 * LEVEL_ROOT_PADS]; /* the point of each pad */
    int way_off[LEVEL_ROOT_PADS]; /* the points where bots come out on a teleporter */
    uint32_t ways_on, ways_off;
    char *why;
    size_t capacity;
} Graph;

typedef struct Join {
    float length;
    uint16_t first, second;
    uint8_t kind;
} Join;

/**
 * Writes the reason of a refusal.
 * @param g The graph.
 * @param file The file of the arena that is at fault.
 * @param reason What is wrong with it.
 * @return MOTECH_ERR_FORMAT.
 */
static int refuse(const Graph *g, const char *file, const char *reason) {
    (void)snprintf(g->why, g->capacity, "%s/%s: %s", g->source->arena->directory, file, reason);
    return MOTECH_ERR_FORMAT;
}

/**
 * Reads one file of the arena.
 * @param g The graph.
 * @param file The file name.
 * @param bytes Receives the buffer, freed with motech_vfs_free.
 * @param size Receives its size.
 * @return MOTECH_OK or the status of the read.
 */
static int read_file(const Graph *g, const char *file, void **bytes, size_t *size) {
    char path[PACK_DIR_BYTES + 32];
    (void)snprintf(path, sizeof(path), "%s/%s", g->source->arena->directory, file);
    const int status = motech_vfs_read(g->source->vfs, path, bytes, size);
    if (status != MOTECH_OK)
        (void)refuse(g, file, "cannot be read");
    return status;
}

/**
 * Reads a JSON document of the arena and checks its schema name.
 * @param g The graph.
 * @param file The file name.
 * @param schema The schema the document must name.
 * @param out Receives the document.
 * @return MOTECH_OK or a negative status.
 */
static int read_json(const Graph *g, const char *file, const char *schema, Com_Json **out) {
    void *bytes = nullptr;
    size_t size = 0;
    const int status = read_file(g, file, &bytes, &size);
    if (status != MOTECH_OK)
        return status;
    *out = size <= COM_JSON_MAX_DOCUMENT_BYTES ? Com_JsonParse(bytes, size) : nullptr;
    motech_vfs_free(bytes);
    const char *named = Com_JsonGetString(Com_JsonMember(*out, "schema"), nullptr);
    if (named && strcmp(named, schema) == 0)
        return MOTECH_OK;
    Com_JsonFree(*out);
    return refuse(g, file, "is not a document of its schema");
}

/**
 * Turns a place in metres into game units.
 * @param at The place.
 * @param out Receives the units.
 */
static void units(MoTechVec3 at, float out[3]) {
    out[0] = at.x * LEVEL_UNITS_PER_METRE;
    out[1] = at.y * LEVEL_UNITS_PER_METRE;
    out[2] = at.z * LEVEL_UNITS_PER_METRE;
}

/**
 * The distance of two places in game units.
 * @param a One place.
 * @param b The other.
 * @return The distance.
 */
static float distance(const float a[3], const float b[3]) {
    return hypotf(hypotf(a[0] - b[0], a[1] - b[1]), a[2] - b[2]);
}

/**
 * Finds the polygon under a place.
 * @param g The graph.
 * @param at The place in metres.
 * @param areas The areas that may take it.
 * @param out Receives the place on the mesh.
 * @return True when a polygon is in reach.
 */
static bool snap(const Graph *g, MoTechVec3 at, unsigned areas, MoTechNavPoint *out) {
    const MoTechNavSnap query = {at, REACH, areas};
    return motech_nav_snap(g->nav, &query, out) == MOTECH_OK;
}

/**
 * Makes room for more points.
 * @param g The graph.
 * @param more How many are about to be added.
 * @return False after a refusal: the graph is past what a link can name, or there is no memory.
 */
static bool point_space(Graph *g, uint32_t more) {
    if (g->points + more > POINT_MOST) {
        (void)refuse(g, "navmesh.bin", "the graph needs more points than a link can name");
        return false;
    }
    if (g->points + more <= g->point_room)
        return true;
    const uint32_t room = g->point_room ? g->point_room * 2 : 128;
    Point *point = realloc(g->point, sizeof(*point) * room);
    if (point)
        g->point = point;
    uint8_t *degree = point ? realloc(g->degree, room) : nullptr;
    if (!degree) {
        (void)refuse(g, "navmesh.bin", "there is no memory for the graph");
        return false;
    }
    memset(degree + g->point_room, 0, room - g->point_room);
    g->degree = degree;
    g->point_room = room;
    return true;
}

/**
 * Adds a point on the mesh. A point of the same part and area within the merge distance takes it
 * in, unless both are items.
 * @param g The graph.
 * @param place The place on the mesh.
 * @param attributes Flags and object id.
 * @param merge The merge distance.
 * @return The index of the point, or -1 after a refusal.
 */
static int add_point_within(Graph *g, MoTechNavPoint place, uint32_t attributes, float merge) {
    Point made = {.attributes = attributes,
                  .place = place,
                  .part = g->part[place.poly],
                  .area = motech_nav_poly(g->nav, place.poly)->area};
    units(place.position, made.at);
    if (made.area == MOTECH_NAV_SWIM)
        made.attributes |= POINT_WATER;
    for (uint32_t i = 0; i < g->points; i++) {
        Point *p = &g->point[i];
        if (p->part == made.part && p->area == made.area && distance(p->at, made.at) <= merge &&
            (p->attributes & made.attributes & POINT_ITEM) == 0) {
            p->attributes |= made.attributes;
            return (int)i;
        }
    }
    if (!point_space(g, 1))
        return -1;
    g->point[g->points] = made;
    return (int)g->points++;
}

/**
 * Adds a point on the mesh, taken in by a point within the clearance.
 * @param g The graph.
 * @param place The place on the mesh.
 * @param attributes Flags and object id.
 * @return The index of the point, or -1 after a refusal.
 */
static int add_point(Graph *g, MoTechNavPoint place, uint32_t attributes) {
    return add_point_within(g, place, attributes, CLEARANCE);
}

/**
 * Tells whether the way from one place to another is one straight walk or swim.
 * @param g The graph.
 * @param from One place.
 * @param to The other.
 * @return 1 for a straight way, 0 for none, MOTECH_ERR_NOMEM.
 */
static int straight(const Graph *g, const MoTechNavPoint *from, const MoTechNavPoint *to) {
    MoTechNavWaypoint way[2];
    MoTechNavPath path = {way, 2, 0};
    const int found = motech_nav_find_path(g->nav, from, to, &path);
    if (found == MOTECH_ERR_NOMEM)
        return found;
    return found == MOTECH_OK && path.count == 2 && way[0].link == MOTECH_NAV_LINK_NONE;
}

/**
 * Adds a link, once.
 * @param g The graph.
 * @param first The point it starts at.
 * @param second The point it ends at.
 * @param kind The link kind.
 * @return False after a refusal: one end has no room for another neighbour, or there is no memory.
 */
static bool add_link(Graph *g, int first, int second, uint8_t kind) {
    for (uint32_t i = 0; i < g->links; i++)
        if (g->link[i].first == first && g->link[i].second == second && g->link[i].kind == kind)
            return true;
    if (g->degree[first] == NEIGHBOUR_LIMIT || g->degree[second] == NEIGHBOUR_LIMIT) {
        (void)refuse(g, "navmesh.bin", "a point has more than 64 neighbours");
        return false;
    }
    if (g->links == g->link_room) {
        const uint32_t room = g->link_room ? g->link_room * 2 : 512;
        Link *link = realloc(g->link, sizeof(*link) * room);
        if (!link) {
            (void)refuse(g, "navmesh.bin", "there is no memory for the graph");
            return false;
        }
        g->link = link;
        g->link_room = room;
    }
    g->degree[first]++;
    g->degree[second]++;
    g->link[g->links++] = (Link){(uint16_t)first, (uint16_t)second, kind, 0};
    return true;
}

/**
 * The height of a solid triangle over or under a place.
 * @param file The arena files.
 * @param i The triangle.
 * @param at The place in metres.
 * @param out Receives the height.
 * @return True when the triangle is solid and the place lies in it, seen from above.
 */
static bool solid_height(const Pack_ArenaFile *file, uint32_t i, MoTechVec3 at, float *out) {
    const Pack_CollisionMesh *solid = &file->solid;
    const float *a = solid->verts[solid->tris[i][0]];
    const float *b = solid->verts[solid->tris[i][1]];
    const float *c = solid->verts[solid->tris[i][2]];
    const float det = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
    if (!file->surfaces[solid->surface[i]].solid || fabsf(det) <= 1e-9F)
        return false;
    const float u = ((b[2] - c[2]) * (at.x - c[0]) + (c[0] - b[0]) * (at.z - c[2])) / det;
    const float v = ((c[2] - a[2]) * (at.x - c[0]) + (a[0] - c[0]) * (at.z - c[2])) / det;
    *out = u * a[1] + v * b[1] + (1.0F - u - v) * c[1];
    return fminf(fminf(u, v), 1.0F - u - v) >= -0.01F;
}

/**
 * The height of the highest solid triangle under a place and below a ceiling.
 * @param file The arena files.
 * @param at The place in metres.
 * @param ceiling The height the triangle must be below.
 * @return The height, or -INFINITY where there is none.
 */
static float bed_under(const Pack_ArenaFile *file, MoTechVec3 at, float ceiling) {
    float best = -INFINITY;
    for (uint32_t i = 0; i < file->solid.tri_count; i++) {
        float height = 0.0F;
        if (solid_height(file, i, at, &height) && height < ceiling && height > best)
            best = height;
    }
    return best;
}

/**
 * Joins two water surfaces of different height through the opening under water: one deep point
 * below each end.
 * @param g The graph.
 * @param ends The two points on the surfaces.
 * @return MOTECH_OK or a negative status.
 */
static int add_dive(Graph *g, const int ends[2]) {
    const MoTechVec3 a = g->point[ends[0]].place.position;
    const MoTechVec3 b = g->point[ends[1]].place.position;
    const float ceiling = fminf(a.y, b.y) - 0.01F;
    const float under_a = bed_under(g->source->file, a, ceiling);
    const float under_b = bed_under(g->source->file, b, ceiling);
    if (!isfinite(under_a) || !isfinite(under_b))
        return refuse(g, "collision.bin", "a dive has no floor under one of its ends");
    if (!point_space(g, 2))
        return MOTECH_ERR_FORMAT;
    const float middle = (fminf(a.y, b.y) + fmaxf(under_a, under_b)) / 2.0F * LEVEL_UNITS_PER_METRE;
    const int deep = (int)g->points;
    for (int i = 0; i < 2; i++) {
        const float *top = g->point[ends[i]].at;
        g->point[g->points++] =
            (Point){.at = {top[0], middle, top[2]}, .attributes = POINT_DEEP, .part = -1, .area = MOTECH_NAV_SWIM};
    }
    return add_link(g, deep, deep + 1, SWIM) && add_link(g, deep, ends[0], SWIM) &&
                   add_link(g, deep + 1, ends[1], SWIM)
               ? MOTECH_OK
               : MOTECH_ERR_FORMAT;
}

/**
 * The distance of a place to a stop of a lift.
 * @param at The place in metres.
 * @param stop The stop.
 * @return The distance in metres.
 */
static float from_stop(MoTechVec3 at, const float stop[3]) {
    return hypotf(hypotf(at.x - stop[0], at.y - stop[1]), at.z - stop[2]);
}

/**
 * Finds the lift of a lift link. The link starts beside its place of rest.
 * @param g The graph.
 * @param link The link.
 * @return The lift whose stops are the nearest to both ends, or null for an arena without lifts.
 */
static const Pack_Lift *lift_of(const Graph *g, const MoTechNavLink *link) {
    const Pack_ArenaFile *file = g->source->file;
    const Pack_Lift *best = nullptr;
    float nearest = INFINITY;
    for (uint32_t i = 0; i < file->lift_count; i++) {
        const Pack_Lift *lift = &file->lifts[i];
        const float away = from_stop(link->start, lift->stops[0]) + from_stop(link->end, lift->stops[1]);
        if (away < nearest) {
            nearest = away;
            best = lift;
        }
    }
    return best;
}

/**
 * Adds the links of a lift. One that is ridden leaves its place of rest only under a rider, so it never comes to a bot
 * that waits at the other stop, and no link leads back.
 * @param g The graph.
 * @param link The off mesh link.
 * @param end The points at its start and its end.
 * @return False after a refusal.
 */
static bool add_lift(Graph *g, const MoTechNavLink *link, const int end[2]) {
    const Pack_Lift *lift = lift_of(g, link);
    if (!lift) {
        (void)refuse(g, "navmesh.bin", "a lift link has no lift");
        return false;
    }
    const bool there = add_link(g, end[0], end[1], PLATFORM);
    if (!there || lift->ridden)
        return there;
    return add_link(g, end[1], end[0], PLATFORM);
}

/**
 * Adds the game links of one off mesh link.
 * @param g The graph.
 * @param link The off mesh link.
 * @return MOTECH_OK or a negative status.
 */
static int add_off_mesh(Graph *g, const MoTechNavLink *link) {
    int end[2];
    for (int i = 0; i < 2; i++) {
        MoTechNavPoint place;
        if (!snap(g, i ? link->end : link->start, MOTECH_NAV_ANY_AREA, &place))
            return refuse(g, "navmesh.bin", "a link ends on no polygon");
        end[i] = add_point(g, place, link->kind == MOTECH_NAV_LINK_LIFT ? POINT_PLATFORM : 0);
        if (end[i] < 0)
            return MOTECH_ERR_FORMAT;
    }
    const int low = g->point[end[0]].at[1] <= g->point[end[1]].at[1] ? 0 : 1;
    const int lower = end[low];
    const int upper = end[1 - low];
    const bool wet = g->point[end[0]].area == MOTECH_NAV_SWIM;
    const bool other_wet = g->point[end[1]].area == MOTECH_NAV_SWIM;
    bool fit = false;
    switch (link->kind) {
    case MOTECH_NAV_LINK_JUMP:
        if (g->point[upper].at[1] - g->point[lower].at[1] > LEAP_RISE)
            return refuse(g, "navmesh.bin", "a jump rises more than 256 units");
        fit = add_link(g, lower, upper, LEAP) && add_link(g, upper, lower, FALL);
        break;
    case MOTECH_NAV_LINK_DROP:
        fit = add_link(g, end[0], end[1], FALL);
        break;
    case MOTECH_NAV_LINK_SHORE:
        if (wet == other_wet)
            return refuse(g, "navmesh.bin", "a shore does not join floor and water");
        fit =
            add_link(g, end[wet], end[!wet], INTO_WATER) && add_link(g, end[!wet], end[wet], LEAP);
        break;
    case MOTECH_NAV_LINK_LIFT:
        fit = add_lift(g, link, end);
        break;
    case MOTECH_NAV_LINK_DIVE:
        if (!wet || !other_wet)
            return refuse(g, "navmesh.bin", "a dive does not join two water surfaces");
        return add_dive(g, end);
    case MOTECH_NAV_LINK_NONE:
        return refuse(g, "navmesh.bin", "an off mesh link has no kind");
    }
    return fit ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/**
 * Adds the links of the mesh. Their ends come first, so that they keep their places.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int add_links(Graph *g) {
    int status = MOTECH_OK;
    const MoTechNavLink *link = nullptr;
    for (int i = 0; status == MOTECH_OK && (link = motech_nav_link(g->nav, i)) != nullptr; i++)
        status = add_off_mesh(g, link);
    return status;
}

/**
 * Adds the ladders of the arena, each a climb that the game takes both ways.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int add_ladders(Graph *g) {
    const Pack_ArenaFile *file = g->source->file;
    for (uint32_t i = 0; i < file->ladder_count; i++) {
        const float *const at[2] = {file->ladders[i].foot, file->ladders[i].head};
        int end[2];
        for (int k = 0; k < 2; k++) {
            MoTechNavPoint place;
            if (!snap(g, motech_vec3(at[k][0], at[k][1], at[k][2]), MOTECH_NAV_ANY_AREA, &place))
                return refuse(g, "level.json", "a ladder ends on no polygon");
            end[k] = add_point(g, place, 0);
            if (end[k] < 0)
                return MOTECH_ERR_FORMAT;
        }
        if (!add_link(g, end[0], end[1], CLIMB))
            return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * Tells whether a place lies in a box.
 * @param low The low corner of the box, metres.
 * @param high The high corner.
 * @param at The place, metres.
 * @return True inside.
 */
static bool in_box(const float low[3], const float high[3], MoTechVec3 at) {
    const bool x = at.x >= low[0] && at.x <= high[0];
    const bool y = at.y >= low[1] && at.y <= high[1];
    const bool z = at.z >= low[2] && at.z <= high[2];
    return x && y && z;
}

/**
 * Tells whether a place lies in the box of a teleporter.
 * @param g The graph.
 * @param at The place, metres.
 * @return True inside.
 */
static bool in_teleporter(const Graph *g, MoTechVec3 at) {
    const Pack_ArenaFile *file = g->source->file;
    for (uint32_t i = 0; i < file->teleporter_count; i++)
        if (in_box(file->teleporters[i].low, file->teleporters[i].high, at))
            return true;
    return false;
}

/**
 * Tells whether a place lies in the box of any pad, where no bot walks to and stays.
 * @param g The graph.
 * @param at The place, metres.
 * @return True inside.
 */
static bool in_pad(const Graph *g, MoTechVec3 at) {
    const Pack_ArenaFile *file = g->source->file;
    for (uint32_t i = 0; i < file->spring_count; i++)
        if (in_box(file->springs[i].low, file->springs[i].high, at))
            return true;
    return in_teleporter(g, at);
}

/**
 * Adds a point that belongs to a pad. It is of no part, so no walk joins it, and add_pad_steps gives it its links.
 * @param g The graph.
 * @param place The place on the mesh.
 * @return The index of the point, or -1 after a refusal.
 */
static int add_lone_point(Graph *g, MoTechNavPoint place) {
    if (!point_space(g, 1))
        return -1;
    Point *made = &g->point[g->points];
    *made = (Point){.attributes = POINT_TIGHT,
                    .place = place,
                    .part = -1,
                    .area = motech_nav_poly(g->nav, place.poly)->area};
    units(place.position, made->at);
    return (int)g->points++;
}

/**
 * Adds the point of a pad: the floor in the middle of its box. The floor lies within the height of the box and its polygon may miss it,
 * so the lowest polygon of that span is the one.
 * @param g The graph.
 * @param low The low corner of the box, metres.
 * @param high The high corner.
 * @return MOTECH_OK or a negative status.
 */
static int add_pad_point(Graph *g, const float low[3], const float high[3]) {
    const MoTechVec3 bottom = motech_vec3((low[0] + high[0]) * 0.5F, low[1] - GROUND_REACH, (low[2] + high[2]) * 0.5F);
    const MoTechNavReach span = {REACH.side, 0.0F, high[1] - low[1] + 2.0F * GROUND_REACH};
    const MoTechNavSnap query = {bottom, span, MOTECH_NAV_ANY_AREA};
    MoTechNavPoint place;
    const bool found = motech_nav_snap(g->nav, &query, &place) == MOTECH_OK;
    const bool within_x = found && place.position.x >= low[0] && place.position.x <= high[0];
    const bool within_z = found && place.position.z >= low[2] && place.position.z <= high[2];
    if (!within_x || !within_z)
        return refuse(g, "level.json", "a pad has no polygon under the middle of its box");
    const int point = add_lone_point(g, place);
    if (point < 0)
        return MOTECH_ERR_FORMAT;
    g->way_on[g->ways_on++] = point;
    return MOTECH_OK;
}

/**
 * Adds the point where a pad leads to. On another teleporter it is a point of its own, from which a bot only steps off.
 * @param g The graph.
 * @param to The place, metres.
 * @return The index of the point, or -1 after a refusal.
 */
static int add_pad_end(Graph *g, const float to[3]) {
    const MoTechVec3 at = motech_vec3(to[0], to[1], to[2]);
    MoTechNavPoint place;
    if (!snap(g, at, MOTECH_NAV_ANY_AREA, &place)) {
        (void)refuse(g, "level.json", "a pad leads to no polygon");
        return -1;
    }
    if (!in_teleporter(g, at) && !in_teleporter(g, place.position))
        return add_point(g, place, 0);
    if (g->ways_off == LEVEL_ROOT_PADS) {
        (void)refuse(g, "level.json", "more pads lead onto teleporters than there are teleporters");
        return -1;
    }
    const int point = add_lone_point(g, place);
    if (point >= 0)
        g->way_off[g->ways_off++] = point;
    return point;
}

/**
 * Adds the teleporters and the springs of the arena. The ends come first: a bot takes the first of two points in one place as its own,
 * and it stands on the end when it comes out.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int add_pads(Graph *g) {
    const Pack_ArenaFile *file = g->source->file;
    int ends[2 * LEVEL_ROOT_PADS];
    const uint32_t count = file->teleporter_count + file->spring_count;
    if (file->teleporter_count > LEVEL_ROOT_PADS || file->spring_count > LEVEL_ROOT_PADS)
        return refuse(g, "level.json", "too many teleporters or springs");
    for (uint32_t i = 0; i < count; i++) {
        const bool teleports = i < file->teleporter_count;
        ends[i] = add_pad_end(g, teleports ? file->teleporters[i].destination : file->springs[i - file->teleporter_count].landing);
        if (ends[i] < 0)
            return MOTECH_ERR_FORMAT;
    }
    for (uint32_t i = 0; i < count; i++) {
        const bool teleports = i < file->teleporter_count;
        const Pack_Spring *spring = teleports ? nullptr : &file->springs[i - file->teleporter_count];
        const int status = teleports ? add_pad_point(g, file->teleporters[i].low, file->teleporters[i].high)
                                     : add_pad_point(g, spring->low, spring->high);
        if (status != MOTECH_OK)
            return status;
        if (distance(g->point[g->way_on[i]].at, g->point[ends[i]].at) <= 1.0F)
            return refuse(g, "level.json", "a pad leads to itself");
        if (!add_link(g, g->way_on[i], ends[i], teleports ? LEVEL_LINK_TELEPORTER : LEVEL_LINK_SPRING))
            return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * The middle of a polygon.
 * @param poly The polygon.
 * @return The mean of its corners.
 */
static MoTechVec3 centre(const MoTechNavPoly *poly) {
    MoTechVec3 sum = {0};
    for (int i = 0; i < poly->vert_count; i++)
        sum = motech_vec3_add(sum, poly->verts[i]);
    return motech_vec3_scale(sum, 1.0F / (float)poly->vert_count);
}

/**
 * Where shallow floor and water share an edge there is no off mesh link, and no straight way
 * crosses the change of area. Such an edge is a shore: a point on each side, at most one pair each
 * four metres.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int add_shallows(Graph *g) {
    float (*made)[3] = nullptr;
    uint32_t count = 0, room = 0;
    int status = MOTECH_OK;
    for (int p = 0; status == MOTECH_OK && p < g->polys; p++) {
        const MoTechNavPoly *dry = motech_nav_poly(g->nav, p);
        for (int e = 0; status == MOTECH_OK && dry->area == MOTECH_NAV_WALK && e < dry->vert_count; e++) {
            const int n = dry->neighbours[e];
            const MoTechNavPoly *wet = motech_nav_poly(g->nav, n);
            if (!wet || wet->area != MOTECH_NAV_SWIM)
                continue;
            const MoTechVec3 mid = motech_vec3_scale(
                motech_vec3_add(dry->verts[e], dry->verts[(e + 1) % dry->vert_count]), 0.5F);
            float at[3];
            units(mid, at);
            bool taken = false;
            for (uint32_t i = 0; i < count && !taken; i++)
                taken = distance(made[i], at) < SHORE_APART;
            if (taken)
                continue;
            const int a = add_point(
                g, (MoTechNavPoint){p, motech_vec3_scale(motech_vec3_add(mid, centre(dry)), 0.5F)},
                0);
            const int b = add_point(
                g, (MoTechNavPoint){n, motech_vec3_scale(motech_vec3_add(mid, centre(wet)), 0.5F)},
                0);
            if (a < 0 || b < 0 || !add_link(g, a, b, INTO_WATER) || !add_link(g, b, a, LEAP)) {
                status = MOTECH_ERR_FORMAT;
                break;
            }
            if (count == room) {
                room = room ? room * 2 : 32;
                float (*grown)[3] = realloc(made, sizeof(*made) * room);
                if (!grown) {
                    status = MOTECH_ERR_NOMEM;
                    break;
                }
                made = grown;
            }
            memcpy(made[count++], at, sizeof(at));
        }
    }
    free(made);
    return status;
}

/**
 * The place of a row's "kind" in a name list.
 * @param row The row.
 * @param names The names, null terminated.
 * @return The index, the index of the terminator for an unknown or missing kind.
 */
static size_t kind_of(const Com_Json *row, const char *const *names) {
    const char *kind = Com_JsonGetString(Com_JsonMember(row, "kind"), nullptr);
    size_t i = 0;
    while (names[i] && (!kind || strcmp(kind, names[i]) != 0))
        i++;
    return i;
}

/**
 * Adds the point of a row that has a "position" in metres.
 * @param g The graph.
 * @param file The file of the row.
 * @param row The row.
 * @param areas The areas it may stand on.
 * @param attributes Flags and object id.
 * @return The index of the point, or -1 after a refusal.
 */
static int add_row(Graph *g, const char *file, const Com_Json *row, unsigned areas,
                   uint32_t attributes) {
    const Com_Json *value = Com_JsonMember(row, "position");
    float f[3] = {0};
    bool sound = Com_JsonIsArray(value) && Com_JsonSize(value) == 3;
    for (size_t i = 0; sound && i < 3; i++) {
        f[i] = (float)Com_JsonGetNumber(Com_JsonAt(value, i));
        sound = Com_JsonIsNumber(Com_JsonAt(value, i)) && isfinite(f[i]);
    }
    MoTechNavPoint place;
    if (!sound || !snap(g, motech_vec3(f[0], f[1], f[2]), areas, &place)) {
        (void)refuse(g, file, "a row has no position on a polygon of its kind");
        return -1;
    }
    return add_point(g, place, attributes);
}

/**
 * Adds the items of spawns.json. The items of one kind take the base items of that kind in turn.
 * @param g The graph.
 * @param items The "items" array.
 * @return MOTECH_OK or a negative status.
 */
static int add_items(Graph *g, const Com_Json *items) {
    static const char *const kinds[] = {"health", "ammo", "weapon", nullptr};
    static_assert(LEVEL_PICKUP_HEALTH == 0 && LEVEL_PICKUP_AMMO == 1 && LEVEL_PICKUP_WEAPON == 2);
    uint32_t turn[3] = {0};
    if (!Com_JsonIsArray(items))
        return refuse(g, "spawns.json", "has no item list");
    for (size_t i = 0; i < Com_JsonSize(items); i++) {
        const Com_Json *row = Com_JsonAt(items, i);
        const size_t k = kind_of(row, kinds);
        if (!kinds[k])
            return refuse(g, "spawns.json", "an item has a kind this game does not hold");
        const LevelPickup pickup = LevelPickup_Of((LevelPickupKind)k, turn[k]++);
        if (add_row(g, "spawns.json", row, MOTECH_NAV_ANY_AREA, POINT_ITEM | pickup.object) < 0)
            return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * Adds the flag and the bases of spawns.json, which bots go for in Capture the Flag.
 * @param g The graph.
 * @param doc The document, whose flag and bases LevelRoot_Spawns has checked.
 * @return MOTECH_OK or a negative status.
 */
static int add_capture(Graph *g, const Com_Json *doc) {
    const Com_Json *flag = Com_JsonMember(doc, "flag"), *bases = Com_JsonMember(doc, "bases");
    if (flag && add_row(g, "spawns.json", flag, MOTECH_NAV_ANY_AREA, POINT_ITEM | (uint32_t)LEVEL_FLAG_PICKUP) < 0)
        return MOTECH_ERR_FORMAT;
    for (size_t i = 0; i < Com_JsonSize(bases); i++)
        if (add_row(g, "spawns.json", Com_JsonAt(bases, i), MOTECH_NAV_ANY_AREA,
                    POINT_ITEM | (uint32_t)LEVEL_BASE_TYPE) < 0)
            return MOTECH_ERR_FORMAT;
    return MOTECH_OK;
}

/**
 * Tells whether an object holds only the named members.
 * @param object The object.
 * @param names The allowed names, null terminated.
 * @return True for an object with no other member.
 */
static bool only(const Com_Json *object, const char *const *names) {
    for (size_t i = 0; i < Com_JsonSize(object); i++) {
        const char *const *name = names;
        while (*name && strcmp(Com_JsonKeyAt(object, i, nullptr), *name) != 0)
            name++;
        if (!*name)
            return false;
    }
    return Com_JsonIsObject(object);
}

/**
 * Tells whether a row of a list lies on a pad. A row without a sound place does not, and add_row refuses it.
 * @param g The graph.
 * @param row The row.
 * @return True on a pad.
 */
static bool row_on_pad(const Graph *g, const Com_Json *row) {
    const Com_Json *value = Com_JsonMember(row, "position");
    float at[3] = {0};
    if (!Com_JsonIsArray(value) || Com_JsonSize(value) != 3)
        return false;
    for (size_t i = 0; i < 3; i++)
        at[i] = (float)Com_JsonGetNumber(Com_JsonAt(value, i));
    return in_pad(g, motech_vec3(at[0], at[1], at[2]));
}

/**
 * Adds the points of waypoints.json. A swim point must stand on water.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int add_waypoints(Graph *g) {
    static const char *const kinds[] = {"item", "sight", "cover", "roam", "swim", nullptr};
    static const char *const members[] = {"schema", "points", nullptr};
    static const char *const fields[] = {"kind", "position", "facing", "radius", nullptr};
    Com_Json *doc = nullptr;
    int status = read_json(g, "waypoints.json", "motech.waypoints/1", &doc);
    if (status != MOTECH_OK)
        return status;
    const Com_Json *points = Com_JsonMember(doc, "points");
    if (!only(doc, members) || !Com_JsonIsArray(points) || Com_JsonSize(points) == 0)
        status = refuse(g, "waypoints.json", "has no point list or an unknown member");
    for (size_t i = 0; status == MOTECH_OK && i < Com_JsonSize(points); i++) {
        const Com_Json *row = Com_JsonAt(points, i);
        const size_t k = kind_of(row, kinds);
        const unsigned areas = k == 4 ? 1U << (unsigned)(MOTECH_NAV_SWIM - 1) : MOTECH_NAV_ANY_AREA;
        if (!kinds[k] || !only(row, fields))
            status = refuse(g, "waypoints.json", "a point has no known kind or an unknown member");
        else if (!row_on_pad(g, row) && add_row(g, "waypoints.json", row, areas, 0) < 0)
            status = MOTECH_ERR_FORMAT;
    }
    Com_JsonFree(doc);
    return status;
}

/**
 * Adds the items, the flag and the bases, then the waypoints, then the starts.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int add_places(Graph *g) {
    Com_Json *doc = nullptr;
    int status = read_json(g, "spawns.json", "motech.spawns/1", &doc);
    if (status != MOTECH_OK)
        return status;
    status = add_items(g, Com_JsonMember(doc, "items"));
    if (status == MOTECH_OK)
        status = add_capture(g, doc);
    if (status == MOTECH_OK)
        status = add_waypoints(g);
    const Com_Json *starts = Com_JsonMember(doc, "starts");
    if (status == MOTECH_OK && (!Com_JsonIsArray(starts) || Com_JsonSize(starts) == 0 ||
                                Com_JsonSize(starts) > POINT_MOST))
        status = refuse(g, "spawns.json", "has no sound start list");
    if (status == MOTECH_OK) {
        g->start = malloc(sizeof(*g->start) * Com_JsonSize(starts));
        status = g->start ? MOTECH_OK : MOTECH_ERR_NOMEM;
    }
    for (size_t i = 0; status == MOTECH_OK && i < Com_JsonSize(starts); i++) {
        const int point = add_row(g, "spawns.json", Com_JsonAt(starts, i), MOTECH_NAV_ANY_AREA, 0);
        if (point < 0)
            status = MOTECH_ERR_FORMAT;
        else
            g->start[g->starts++] = (uint32_t)point;
    }
    Com_JsonFree(doc);
    return status;
}

/**
 * Adds polygon centres until each polygon has a point of its own part within eight metres that
 * walks straight to its middle. A point behind a wall does not count.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int add_centres(Graph *g) {
    for (int p = 0; p < g->polys; p++) {
        const MoTechNavPoint middle = {p, centre(motech_nav_poly(g->nav, p))};
        float at[3];
        units(middle.position, at);
        int covered = in_pad(g, middle.position);
        for (uint32_t i = 0; i < g->points && !covered; i++)
            if (g->point[i].part == g->part[p] && distance(g->point[i].at, at) <= PART_REACH)
                covered = straight(g, &g->point[i].place, &middle);
        if (covered < 0)
            return covered;
        if (!covered && add_point(g, middle, 0) < 0)
            return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * Tells whether another point of the mesh stands on the line between two points.
 * @param g The graph.
 * @param a One end.
 * @param b The other end.
 * @return True when a third point, clear of both ends, is within the clearance of the line.
 */
static bool crowded(const Graph *g, uint32_t a, uint32_t b) {
    const float *from = g->point[a].at;
    const float *to = g->point[b].at;
    const float d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    const float length = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
    for (uint32_t i = 0; i < g->points; i++) {
        const float *at = g->point[i].at;
        if (i == a || i == b || g->point[i].part < 0 || distance(at, from) <= CLEARANCE ||
            distance(at, to) <= CLEARANCE)
            continue;
        const float t =
            ((at[0] - from[0]) * d[0] + (at[1] - from[1]) * d[1] + (at[2] - from[2]) * d[2]) /
            length;
        const float on[3] = {from[0] + t * d[0], from[1] + t * d[1], from[2] + t * d[2]};
        if (t > 0.0F && t < 1.0F && distance(at, on) <= CLEARANCE)
            return true;
    }
    return false;
}

/**
 * Tells whether a line passes through a box that holds neither of its ends.
 * @param low The low corner of the box, metres.
 * @param high The high corner.
 * @param from One end in game units.
 * @param to The other end.
 * @return True when a fighter on the line enters and leaves the box.
 */
static bool passes(const float low[3], const float high[3], const float from[3], const float to[3]) {
    float enter = 0.0F, leave = 1.0F;
    for (int k = 0; k < 3; k++) {
        const float way = to[k] - from[k];
        const float near = low[k] * LEVEL_UNITS_PER_METRE - from[k];
        const float far = high[k] * LEVEL_UNITS_PER_METRE - from[k];
        if (way == 0.0F) {
            if (near > 0.0F || far < 0.0F)
                return false;
            continue;
        }
        enter = fmaxf(enter, fminf(near / way, far / way));
        leave = fminf(leave, fmaxf(near / way, far / way));
    }
    const bool ends_outside = enter > 0.0F && leave < 1.0F;
    return enter <= leave && ends_outside;
}

/**
 * Tells whether the line between two points crosses a pad, which would carry a bot off its way.
 * @param g The graph.
 * @param a One end.
 * @param b The other end.
 * @return True when a pad lies between them.
 */
static bool crosses_pad(const Graph *g, uint32_t a, uint32_t b) {
    const Pack_ArenaFile *file = g->source->file;
    const float *from = g->point[a].at;
    const float *to = g->point[b].at;
    for (uint32_t i = 0; i < file->teleporter_count; i++)
        if (passes(file->teleporters[i].low, file->teleporters[i].high, from, to))
            return true;
    for (uint32_t i = 0; i < file->spring_count; i++)
        if (passes(file->springs[i].low, file->springs[i].high, from, to))
            return true;
    return false;
}

/**
 * Tells whether the line between two points is no way of its own: another point stands on it or a pad lies across it.
 * @param g The graph.
 * @param a One end.
 * @param b The other end.
 * @return True when no straight link may join them.
 */
static bool obstructed(const Graph *g, uint32_t a, uint32_t b) {
    return crowded(g, a, b) || crosses_pad(g, a, b);
}

/**
 * Orders joins by length, then by their ends.
 * @param left One join.
 * @param right The other.
 * @return The order.
 */
static int by_length(const void *left, const void *right) {
    const Join *a = left;
    const Join *b = right;
    const int ends = a->first != b->first ? a->first - b->first : a->second - b->second;
    if (a->length != b->length)
        return a->length < b->length ? -1 : 1;
    return ends;
}

/**
 * Joins the points that have a straight way between them, the shortest first, while both ends have
 * room.
 * @param g The graph.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int add_straight(Graph *g) {
    Join *joins = malloc(sizeof(*joins) * (size_t)g->points * (g->points - 1) / 2 + 1);
    if (!joins)
        return MOTECH_ERR_NOMEM;
    size_t count = 0;
    int status = MOTECH_OK;
    for (uint32_t a = 0; a < g->points && status == MOTECH_OK; a++) {
        for (uint32_t b = a + 1; b < g->points && status == MOTECH_OK; b++) {
            const Point *from = &g->point[a];
            const Point *to = &g->point[b];
            const float length = distance(from->at, to->at);
            if (from->part < 0 || to->part < 0 || from->area != to->area || length > JOIN_REACH ||
                obstructed(g, a, b))
                continue;
            const int found = straight(g, &from->place, &to->place);
            if (found < 0)
                status = found;
            else if (found)
                joins[count++] = (Join){length, (uint16_t)a, (uint16_t)b,
                                        from->area == MOTECH_NAV_SWIM ? SWIM : WALK};
        }
    }
    qsort(joins, count, sizeof(*joins), by_length);
    for (size_t i = 0; i < count && status == MOTECH_OK; i++) {
        const Join *j = &joins[i];
        if (g->degree[j->first] < NEIGHBOUR_LIMIT && g->degree[j->second] < NEIGHBOUR_LIMIT)
            (void)add_link(g, j->first, j->second, j->kind);
    }
    free(joins);
    return status;
}

/* What join_splits knows of a polygon: the point whose spread reached it first, and from where. */
typedef struct Reached {
    int point, from; /* -1 for not reached, and for the polygon the point stands on */
} Reached;

/**
 * The root of the group of a point.
 * @param group The group links.
 * @param i The point.
 * @return The root.
 */
static int group_of(int *group, int i) {
    while (group[i] != i)
        i = group[i] = group[group[i]];
    return i;
}

/**
 * The middle of the edge a polygon shares with its neighbour.
 * @param poly The polygon.
 * @param next The neighbour.
 * @return The middle of the edge.
 */
static MoTechVec3 portal(const MoTechNavPoly *poly, int next) {
    int e = 0;
    while (poly->neighbours[e] != next)
        e++;
    return motech_vec3_scale(
        motech_vec3_add(poly->verts[e], poly->verts[(e + 1) % poly->vert_count]), 0.5F);
}

/**
 * Writes the places from the middle of a polygon back to the polygon of the point that reached it:
 * middles and shared edges in turn, so that two neighbours in the list lie in one convex polygon.
 * @param g The graph.
 * @param reached The spread.
 * @param p The polygon to start at.
 * @param out Receives the places.
 * @return Their count.
 */
static size_t way_back(const Graph *g, const Reached *reached, int p, MoTechNavPoint *out) {
    size_t n = 0;
    out[n++] = (MoTechNavPoint){p, centre(motech_nav_poly(g->nav, p))};
    for (int from = reached[p].from; from >= 0; p = from, from = reached[p].from) {
        const MoTechNavPoly *poly = motech_nav_poly(g->nav, from);
        out[n++] = (MoTechNavPoint){from, portal(poly, p)};
        out[n++] = (MoTechNavPoint){from, centre(poly)};
    }
    return n;
}

/**
 * Links two points along a list of places, skipping every place that a straight way passes.
 * @param g The graph.
 * @param way The places, from the first point to the second, neighbours in one polygon.
 * @param count Their count.
 * @param ends The two points.
 * @return MOTECH_OK or a negative status.
 */
static int link_way(Graph *g, const MoTechNavPoint *way, size_t count, const int ends[2]) {
    const uint8_t kind = g->point[ends[0]].area == MOTECH_NAV_SWIM ? SWIM : WALK;
    int last = ends[0];
    for (size_t i = 0, j = 0; i + 1 < count; i = j) {
        float from[3];
        units(way[i].position, from);
        for (j = count - 1; j > i + 1; j--) {
            float to[3];
            units(way[j].position, to);
            const int seen = distance(from, to) <= JOIN_REACH ? straight(g, &way[i], &way[j]) : 0;
            if (seen < 0)
                return seen;
            if (seen)
                break;
        }
        /* No merge over the clearance: a point that near may stand behind the wall. */
        const int next = j == count - 1 ? ends[1] : add_point_within(g, way[j], 0, 1.0F);
        if (next < 0 || (next != last && !add_link(g, last, next, kind)))
            return MOTECH_ERR_FORMAT;
        last = next;
    }
    return MOTECH_OK;
}

/**
 * Joins the groups of the points of a polygon pair along the polygons the spread came over.
 * @param g The graph.
 * @param reached The spread.
 * @param group The group links.
 * @param pair Two neighbour polygons of one area.
 * @param way Room for the places of the longest way.
 * @return MOTECH_OK or a negative status.
 */
static int join_pair(Graph *g, const Reached *reached, int *group, const int pair[2],
                     MoTechNavPoint *way) {
    const int ends[2] = {reached[pair[0]].point, reached[pair[1]].point};
    if (group_of(group, ends[0]) == group_of(group, ends[1]))
        return MOTECH_OK;
    way[0] = g->point[ends[0]].place;
    size_t n = 1 + way_back(g, reached, pair[0], way + 1);
    for (size_t a = 1, b = n - 1; a < b; a++, b--) {
        const MoTechNavPoint held = way[a];
        way[a] = way[b];
        way[b] = held;
    }
    way[n++] = (MoTechNavPoint){pair[0], portal(motech_nav_poly(g->nav, pair[0]), pair[1])};
    n += way_back(g, reached, pair[1], way + n);
    way[n++] = g->point[ends[1]].place;
    group[group_of(group, ends[0])] = group_of(group, ends[1]);
    return link_way(g, way, n, ends);
}

/**
 * Joins the points that stand on connected polygons of one area but have no chain of straight
 * links, as around a wall. Every point spreads over the mesh, and where two spreads of different
 * groups meet, their points are linked.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int join_splits(Graph *g) {
    const size_t polys = (size_t)g->polys;
    int *group = malloc(sizeof(*group) * POINT_MOST);
    Reached *reached = malloc(sizeof(*reached) * polys);
    int *queue = malloc(sizeof(*queue) * polys);
    /* A way holds both points, one shared edge and two walks back of at most 2 places a polygon. */
    MoTechNavPoint *way = malloc(sizeof(*way) * (4 * polys + 3));
    int status = group && reached && queue && way ? MOTECH_OK : MOTECH_ERR_NOMEM;
    const uint32_t placed = g->points;
    size_t head = 0, tail = 0;
    if (status == MOTECH_OK) {
        for (int i = 0; i < POINT_MOST; i++)
            group[i] = i;
        for (uint32_t i = 0; i < g->links; i++)
            if (g->link[i].kind == WALK || g->link[i].kind == SWIM)
                group[group_of(group, g->link[i].first)] = group_of(group, g->link[i].second);
        for (size_t p = 0; p < polys; p++)
            reached[p] = (Reached){-1, -1};
    }
    for (uint32_t i = 0; status == MOTECH_OK && i < placed; i++) {
        if (g->point[i].part < 0)
            continue;
        const int p = g->point[i].place.poly;
        const int other = reached[p].point;
        if (other < 0) {
            reached[p].point = (int)i;
            queue[tail++] = p;
        } else if (group_of(group, (int)i) != group_of(group, other)) {
            /* Two points of one convex polygon. */
            const int ends[2] = {other, (int)i};
            const MoTechNavPoint both[2] = {g->point[other].place, g->point[i].place};
            group[group_of(group, other)] = group_of(group, (int)i);
            status = link_way(g, both, 2, ends);
        }
    }
    while (status == MOTECH_OK && head < tail) {
        const int p = queue[head++];
        const MoTechNavPoly *poly = motech_nav_poly(g->nav, p);
        for (int e = 0; e < poly->vert_count; e++) {
            const int n = poly->neighbours[e];
            if (n >= 0 && reached[n].point < 0 && motech_nav_poly(g->nav, n)->area == poly->area) {
                reached[n] = (Reached){reached[p].point, p};
                queue[tail++] = n;
            }
        }
    }
    for (int p = 0; status == MOTECH_OK && p < g->polys; p++) {
        const MoTechNavPoly *poly = motech_nav_poly(g->nav, p);
        for (int e = 0; status == MOTECH_OK && e < poly->vert_count; e++) {
            const int n = poly->neighbours[e];
            if (n > p && reached[p].point >= 0 && reached[n].point >= 0 &&
                motech_nav_poly(g->nav, n)->area == poly->area)
                status = join_pair(g, reached, group, (const int[2]){p, n}, way);
        }
    }
    free(group);
    free(reached);
    free(queue);
    free(way);
    return status;
}

/**
 * Finds the nearest point that a bot steps to from a pad, or from which it steps onto it.
 * @param g The graph.
 * @param pad The point of the pad.
 * @param past Only points further than this count, game units.
 * @param plain True for points with a straight way that crosses no other pad.
 * @param out Receives the point, -1 for none.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int next_step(const Graph *g, int pad, float past, bool plain, int *out) {
    const Point *from = &g->point[pad];
    float nearest = plain ? JOIN_REACH : INFINITY;
    *out = -1;
    for (uint32_t i = 0; i < g->points; i++) {
        const Point *to = &g->point[i];
        const float away = distance(from->at, to->at);
        const bool joined = to->part == g->part[from->place.poly] && to->area == from->area;
        const bool room = g->degree[i] < NEIGHBOUR_LIMIT && !in_pad(g, to->place.position);
        const bool better = away > past && away < nearest;
        if (!joined || !room || !better)
            continue;
        int found = 1;
        if (plain)
            found = crosses_pad(g, (uint32_t)pad, i) ? 0 : straight(g, &from->place, &to->place);
        if (found < 0)
            return found;
        if (found) {
            nearest = away;
            *out = (int)i;
        }
    }
    return MOTECH_OK;
}

/**
 * Links a point of a pad to the points around it, one way.
 * @param g The graph.
 * @param pad The point.
 * @param onto True for steps onto the pad, false for steps off it.
 * @return MOTECH_OK or a negative status.
 */
static int add_steps(Graph *g, int pad, bool onto) {
    enum { STEPS = 8 };
    float past = -1.0F;
    for (int n = 0; n < STEPS; n++) {
        int near;
        int status = next_step(g, pad, past, true, &near);
        /* With no straight way at all the floor still leads there, round its corners. */
        if (status == MOTECH_OK && near < 0 && n == 0)
            status = next_step(g, pad, past, false, &near);
        if (status != MOTECH_OK || near < 0)
            return status;
        past = distance(g->point[pad].at, g->point[near].at);
        const bool linked = onto ? add_link(g, near, pad, LEVEL_LINK_STEP) : add_link(g, pad, near, LEVEL_LINK_STEP);
        if (!linked)
            return MOTECH_ERR_FORMAT;
    }
    return MOTECH_OK;
}

/**
 * Links the pads to the graph once it has all its points. No walk leads over a pad, for it would carry the bot off its way.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int add_pad_steps(Graph *g) {
    int status = MOTECH_OK;
    for (uint32_t i = 0; status == MOTECH_OK && i < g->ways_on; i++)
        status = add_steps(g, g->way_on[i], true);
    for (uint32_t i = 0; status == MOTECH_OK && i < g->ways_off; i++)
        status = add_steps(g, g->way_off[i], false);
    return status;
}

/**
 * The other end of a walk or swim link of a point.
 * @param g The graph.
 * @param link The link.
 * @param point The point.
 * @return The other end, or -1 for a link of another kind or point, or to a point off the mesh.
 */
static int walks_to(const Graph *g, const Link *link, int point) {
    if ((link->kind != WALK && link->kind != SWIM) || (link->first != point && link->second != point))
        return -1;
    const int other = link->first == point ? link->second : link->first;
    return g->point[other].part < 0 ? -1 : other;
}

/**
 * Tells whether a bot that comes from one point and turns early has a straight way to another.
 * @param g The graph.
 * @param from The point it comes from.
 * @param by The point it turns at.
 * @param to The point it turns to.
 * @return 1 for a straight way, 0 for none, MOTECH_ERR_NOMEM.
 */
static int turns_clear(const Graph *g, int from, int by, int to) {
    const Point *b = &g->point[by];
    const float length = distance(g->point[from].at, b->at);
    /* A bot takes the nearer of two points as its own, so it turns no sooner than halfway. */
    const float part = length > 2.0F * TURN_REACH ? TURN_REACH / length : 0.5F;
    const MoTechVec3 way = motech_vec3_sub(g->point[from].place.position, b->place.position);
    const MoTechVec3 at = motech_vec3_add(b->place.position, motech_vec3_scale(way, part));
    MoTechNavPoint turn;
    return snap(g, at, 1U << ((unsigned)b->area - 1U), &turn) ? straight(g, &turn, &g->point[to].place) : 0;
}

/**
 * Tells whether a point is tight: from some neighbour an early turn to another one meets a wall. Two neighbours that
 * are linked to each other need no way over the point.
 * @param g The graph.
 * @param linked A byte for each pair of points, 1 where a walk or swim links them.
 * @param by The point.
 * @return 1 for a tight point, 0 for one with room, MOTECH_ERR_NOMEM.
 */
static int is_tight(const Graph *g, const uint8_t *linked, int by) {
    int near[NEIGHBOUR_LIMIT];
    size_t count = 0;
    for (uint32_t i = 0; i < g->links && count < NEIGHBOUR_LIMIT; i++) {
        const int other = walks_to(g, &g->link[i], by);
        if (other >= 0)
            near[count++] = other;
    }
    for (size_t i = 0; i < count; i++)
        for (size_t j = 0; j < count; j++) {
            if (i == j || linked[(size_t)near[i] * g->points + (size_t)near[j]])
                continue;
            const int clear = turns_clear(g, near[i], by, near[j]);
            if (clear <= 0)
                return clear < 0 ? clear : 1;
        }
    return 0;
}

/**
 * Marks the tight points, so that a bot goes around a wall there and not against it.
 * @param g The graph.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int mark_tight(Graph *g) {
    uint8_t *linked = calloc(g->points, g->points);
    if (!linked)
        return MOTECH_ERR_NOMEM;
    for (uint32_t i = 0; i < g->links; i++) {
        const Link *link = &g->link[i];
        if (link->kind == WALK || link->kind == SWIM)
            linked[(size_t)link->first * g->points + link->second] =
                linked[(size_t)link->second * g->points + link->first] = 1;
    }
    int status = MOTECH_OK;
    for (uint32_t i = 0; status == MOTECH_OK && i < g->points; i++) {
        const int tight = g->point[i].part < 0 ? 0 : is_tight(g, linked, (int)i);
        if (tight < 0)
            status = tight;
        else if (tight)
            g->point[i].attributes |= POINT_TIGHT;
    }
    free(linked);
    return status;
}

/**
 * Puts the points of the floor on the ground. The polygons are coarse, and a bot measures its way to a point with the
 * height in it. A point with no ground in reach keeps the height of its polygon.
 * @param g The graph.
 * @return MOTECH_OK.
 */
static int put_on_ground(Graph *g) {
    const Pack_ArenaFile *file = g->source->file;
    for (uint32_t p = 0; p < g->points; p++) {
        const MoTechVec3 at = g->point[p].place.position;
        float nearest = GROUND_REACH;
        for (uint32_t i = 0; g->point[p].area == MOTECH_NAV_WALK && i < file->solid.tri_count; i++) {
            float height = 0.0F;
            if (solid_height(file, i, at, &height) && fabsf(height - at.y) < nearest) {
                nearest = fabsf(height - at.y);
                g->point[p].at[1] = height * LEVEL_UNITS_PER_METRE;
            }
        }
    }
    return MOTECH_OK;
}

/**
 * Marks every point that the first start reaches, or that reaches it.
 * @param g The graph.
 * @param back False to follow the links, true to follow them backwards.
 * @param seen All false, receives the marks.
 */
static void flood(const Graph *g, bool back, bool *seen) {
    seen[g->start[0]] = true;
    for (bool grew = true; grew;) {
        grew = false;
        for (uint32_t i = 0; i < g->links; i++) {
            const Link *link = &g->link[i];
            const bool both = link->kind == WALK || link->kind == SWIM || link->kind == CLIMB;
            const uint16_t from = back ? link->second : link->first;
            const uint16_t to = back ? link->first : link->second;
            if (seen[from] && !seen[to])
                seen[to] = grew = true;
            else if (both && seen[to] && !seen[from])
                seen[from] = grew = true;
        }
    }
}

/**
 * Leaves out every point that the starts do not reach or that has no way back to them. The game sends a bot to any point
 * of the graph, and a bot whose goal has no route stands still. Its links go with it, and the starts keep their points.
 * @param g The graph.
 * @param out The points that the first start reaches.
 * @param in The points that reach the first start.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int keep_reached(Graph *g, const bool *out, const bool *in) {
    uint32_t *moved = malloc(sizeof(*moved) * g->points);
    if (!moved)
        return MOTECH_ERR_NOMEM;
    uint32_t kept = 0;
    for (uint32_t i = 0; i < g->points; i++) {
        moved[i] = out[i] && in[i] ? kept : UINT32_MAX;
        if (moved[i] == UINT32_MAX)
            continue;
        g->point[kept] = g->point[i];
        g->degree[kept] = 0;
        kept++;
    }
    g->points = kept;
    uint32_t links = 0;
    for (uint32_t i = 0; i < g->links; i++) {
        const Link link = g->link[i];
        const uint32_t first = moved[link.first], second = moved[link.second];
        if (first == UINT32_MAX || second == UINT32_MAX)
            continue;
        g->link[links++] = (Link){(uint16_t)first, (uint16_t)second, link.kind, 0};
        g->degree[first]++;
        g->degree[second]++;
    }
    g->links = links;
    for (uint32_t i = 0; i < g->starts; i++)
        g->start[i] = moved[g->start[i]];
    free(moved);
    return MOTECH_OK;
}

/**
 * Refuses a graph where one start has no way to another, and leaves the points out that no start uses.
 * @param g The graph.
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_NOMEM.
 */
static int check_starts(Graph *g) {
    bool *out = calloc(2 * (size_t)g->points, sizeof(*out));
    if (!out)
        return MOTECH_ERR_NOMEM;
    bool *in = out + g->points;
    flood(g, false, out);
    flood(g, true, in);
    int status = MOTECH_OK;
    for (uint32_t i = 1; status == MOTECH_OK && i < g->starts; i++) {
        if (!out[g->start[i]] || !in[g->start[i]]) {
            char reason[80];
            (void)snprintf(reason, sizeof(reason),
                           "the bots find no way between start 0 and start %u", (unsigned)i);
            status = refuse(g, "navmesh.bin", reason);
        }
    }
    if (status == MOTECH_OK)
        status = keep_reached(g, out, in);
    free(out);
    return status;
}

/**
 * Writes the three sections.
 * @param g The graph.
 * @param mesh The solid ground, for the sight table.
 * @param out Receives points, links and vision.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int write_sections(const Graph *g, const LevelMesh *mesh, LevelBytes out[3]) {
    const uint32_t n = g->points;
    uint8_t *vision = malloc((size_t)n * n);
    PointRow *rows = malloc(sizeof(*rows) * n);
    if (!vision || !rows) {
        free(vision);
        free(rows);
        return MOTECH_ERR_NOMEM;
    }
    for (uint32_t a = 0; a < n; a++) {
        const Point *p = &g->point[a];
        rows[a] = (PointRow){{p->at[0], p->at[1], p->at[2]}, p->attributes};
        const float from[3] = {p->at[0], p->at[1] + EYE_HEIGHT, p->at[2]};
        vision[a * n + a] = 1;
        for (uint32_t b = a + 1; b < n; b++) {
            const float *q = g->point[b].at;
            const float to[3] = {q[0], q[1] + EYE_HEIGHT, q[2]};
            vision[a * n + b] = vision[b * n + a] = !LevelMesh_Blocked(mesh, from, to);
        }
    }
    Level_Leaf(&out[0], rows, sizeof(*rows), n, false);
    Level_Leaf(&out[1], g->link, sizeof(g->link[0]), g->links, false);
    Level_Leaf(&out[2], vision, 1, n * n, false);
    free(vision);
    free(rows);
    return MOTECH_OK;
}

/**
 * Loads navmesh.bin, which must be baked for this collision.bin.
 * @param g The graph.
 * @return MOTECH_OK or a negative status.
 */
static int load_mesh(Graph *g) {
    void *bytes = nullptr;
    size_t size = 0;
    int status = read_file(g, "navmesh.bin", &bytes, &size);
    if (status != MOTECH_OK)
        return status;
    const Pack_CollisionMesh *solid = &g->source->file->solid;
    const MoTechNavSource source = {bytes, size, solid->bytes, solid->size};
    status = motech_nav_load(&source, &g->nav);
    motech_vfs_free(bytes);
    if (status != MOTECH_OK)
        (void)refuse(g, "navmesh.bin",
                     status == MOTECH_ERR_CONTRACT ? "was baked for another collision.bin"
                                                   : "cannot be loaded");
    return status;
}

/**
 * Numbers the parts of the mesh: the polygons joined over shared edges.
 * @param g The graph.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int find_parts(Graph *g) {
    while (motech_nav_poly(g->nav, g->polys))
        g->polys++;
    g->part = malloc(sizeof(*g->part) * (size_t)g->polys);
    if (!g->part)
        return MOTECH_ERR_NOMEM;
    for (int i = 0; i < g->polys; i++)
        g->part[i] = i;
    /* The lowest number of a part spreads over its edges until nothing changes. */
    for (bool grew = true; grew;) {
        grew = false;
        for (int p = 0; p < g->polys; p++) {
            const MoTechNavPoly *poly = motech_nav_poly(g->nav, p);
            for (int e = 0; e < poly->vert_count; e++) {
                const int n = poly->neighbours[e];
                if (n >= 0 && g->part[n] < g->part[p]) {
                    g->part[p] = g->part[n];
                    grew = true;
                }
            }
        }
    }
    return MOTECH_OK;
}

/**
 * The distance of two places, seen from above.
 * @param a One place.
 * @param b The other.
 * @return The distance.
 */
static float aside(MoTechVec3 a, MoTechVec3 b) {
    return hypotf(a.x - b.x, a.z - b.z);
}

/**
 * Finds the floor a body walks on.
 * @param nav The navmesh.
 * @param at Its feet in metres.
 * @param out Receives the place on the mesh.
 * @return True when a floor no more than a step over or under it is in reach.
 */
static bool floor_of(const MoTechNavMesh *nav, MoTechVec3 at, MoTechNavPoint *out) {
    static constexpr float STEP = 0.7F;
    const MoTechNavSnap query = {at, {REACH.side, STEP, STEP}, 1U << ((unsigned)MOTECH_NAV_WALK - 1U)};
    return motech_nav_snap(nav, &query, out) == MOTECH_OK;
}

bool LevelNav_Toward(const MoTechNavMesh *nav, const float from[3], const float to[3], float out[3]) {
    enum { CORNERS = 32 };
    static constexpr float OFF = 0.25F;    /* metres beside the floor that need no way back onto it */
    static constexpr float PASSED = 0.3F;  /* a corner this near is behind the body */
    static constexpr float AHEAD = 1.5F;   /* how far on along its way a body gets back onto the floor */
    static constexpr float METRES = 1.0F / LEVEL_UNITS_PER_METRE;
    const MoTechVec3 feet = {from[0] * METRES, from[1] * METRES, from[2] * METRES};
    MoTechNavPoint start, end;
    if (!floor_of(nav, feet, &start) || !floor_of(nav, (MoTechVec3){to[0] * METRES, to[1] * METRES, to[2] * METRES}, &end))
        return false;
    MoTechNavWaypoint way[CORNERS];
    MoTechNavPath path = {way, CORNERS, 0};
    if (motech_nav_find_path(nav, &start, &end, &path) != MOTECH_OK || path.count < 2 || way[0].link != MOTECH_NAV_LINK_NONE)
        return false;
    size_t next = 1;
    while (next + 1 < path.count && way[next].link == MOTECH_NAV_LINK_NONE && aside(way[next].position, start.position) < PASSED)
        ++next;
    MoTechVec3 aim = way[next].position;
    const float left = aside(aim, start.position);
    if (aside(feet, start.position) > OFF) {
        const float part = left > AHEAD ? AHEAD / left : 1.0F;
        aim = motech_vec3_add(start.position, motech_vec3_scale(motech_vec3_sub(aim, start.position), part));
    } else if (next + 1 == path.count) {
        return false;
    }
    units(aim, out);
    return true;
}

int LevelNav_Build(const LevelSource *source, const LevelMesh *mesh, LevelBytes out[3], MoTechNavMesh **nav, char *why,
                   size_t capacity) {
    *nav = nullptr;
    Graph *g = calloc(1, sizeof(*g));
    if (!g) {
        (void)snprintf(why, capacity, "%s: out of memory", source->arena->directory);
        return MOTECH_ERR_NOMEM;
    }
    g->source = source;
    g->why = why;
    g->capacity = capacity;
    static int (*const steps[])(Graph *) = {load_mesh,    find_parts, add_links,   add_ladders,  add_pads,
                                            add_shallows, add_places, add_centres, add_straight, join_splits,
                                            add_pad_steps, check_starts, mark_tight, put_on_ground};
    int status = MOTECH_OK;
    for (size_t i = 0; status == MOTECH_OK && i < sizeof(steps) / sizeof(steps[0]); i++)
        status = steps[i](g);
    if (status == MOTECH_OK)
        status = write_sections(g, mesh, out);
    if (status == MOTECH_ERR_NOMEM)
        (void)snprintf(why, capacity, "%s: out of memory", source->arena->directory);
    if (status == MOTECH_OK)
        *nav = g->nav;
    else
        motech_nav_destroy(g->nav);
    free(g->part);
    free(g->point);
    free(g->degree);
    free(g->link);
    free(g->start);
    free(g);
    return status;
}
