/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_navcheck.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ANIM/RAY180.H"
#include "COMMON/COLLISION_PROFILES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PROBE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/WORLD.H"
#include "PORT/RUNNER_MATCH.H"
#include "assets/pack_additive.h"
#include "client/cl_runner_match.h"
#include "level/level_build.h"
#include "level/level_mesh.h"
#include "level/level_root.h"
#include "level/level_nav.h"
#include "qcommon/com_format.h"
#include "server/sv_nav_file.h"
#include "sys/sys_frame.h"

#define COMMAND "navcheck"

/* The game: its graph, its route search, its collision and what a jump of a bot is made of. */
extern CNavData g_navigationGraph;
extern float g_playerJumpAscentSpeedScale, g_playerBotJumpAscentLimit, g_collisionUpwardNormalThreshold;
extern void Route_SearchSingleGoalPath(void *graph, s32 start, s32 goal);
extern s32 Portal_FindNearestPointIndex(CNavData *points, void *point);
extern void *Portal_FindSearchNode(void *graph, s32 key);
extern s32 Rumble_TestActorStateBit(void *world, void *actor);
extern s32 Unicol_MoveActorWithCollision(LevelActor *actor, CVector3 to, u32 *settings, f32 step);
extern f32 InstHdr_GetActorReach(void *actor), Gobjinst_GetActorRadius(void *actor), Gobjinst_GetActorHeight(void *actor);

enum {
    TICKS_A_SECOND = 60,
    ASK_AGAIN = 5 * TICKS_A_SECOND,
    MOST_WAIT = 120 * TICKS_A_SECOND, /* an arena that does not begin until then is a fault */
    SETTLED = 10,                     /* ticks of a match after which its bots stand */
    RUN_UP = 3,                       /* steps a bot runs before it jumps */
    STILL_STEPS = 20,                 /* steps without a gain that end a try */
    MOST_STEPS = 2000,                /* steps that end any try, as of a body that sinks and rises for good */
    SETTLE_STEPS = 20,                /* steps in which a body comes to stand or swim */
    GROUNDED = 7,
    SWIMS = 0x1000,
    MEETS_PLAYERS = 0x10000,
    MEETS_PLATFORMS = 0x200000,
    LEVELS = 256
};

/** The link kinds of the game. */
enum { WALK = 1, WADE = 2, FALL = 3, CLIMB = 4, LIFT = 5, SWIM = 7, LEAP = 8, KINDS = 14 };

static const char *const KIND_NAMES[KINDS] = {
    "none", "walk", "wade", "fall", "climb", "lift", "six", "swim", "leap", "teleporter", "ten", "eleven", "spring", "step"};

static constexpr float STEP_TIME = 0.5F; /* of the time unit of the game, a fifteenth of a second */
static constexpr float PACE = 15.36F;    /* units of a running fighter in that time */
static constexpr float ARRIVED = 30.0F;  /* a bot this near is at a point */
static constexpr float ARRIVED_HIGH = 75.0F; /* and no further over or under it */
static constexpr float GAIN = 1.0F;          /* units nearer that count as a gain */
static constexpr float BODY = 40.96F;        /* the radius of a fighter */
static constexpr float RAISED = 40.0F;       /* a body starts this far over a floor, clear of a slope, and settles */
static constexpr float DIVED = 85.0F;        /* the feet of a swimmer are this far under the surface */
static constexpr float STEP_SLACK = 20.0F;    /* units past the reach in which a face still counts as before a body */
static constexpr float LOST = 4000.0F;       /* a body this far under its start fell out of the arena */

/** An end of a way, in game units. */
typedef struct Spot {
    CVector3 at;
    bool wet; /* at is on the surface of water */
} Spot;

static struct Check {
    MoTechConsole *console;
    MoTechVfs *vfs;
    bool runs, failed;
    uint32_t levels[LEVELS];
    size_t count, at;
    uint32_t settled, waited, pause;
    unsigned faults, total;
    const LevelActor *model; /* the bot whose body goes along the links */
    MoTechNavMesh *nav;
    int *part; /* for each polygon the first one of its part */
    int polys;
} check;

/**
 * Writes a text, cut to the room there is. One that cannot be written is empty.
 *
 * @param out Receives the text.
 * @param size The room.
 * @param format printf format.
 * @param args Its arguments.
 */
[[gnu::format(printf, 3, 0)]] static void write_text(char *out, size_t size, const char *format, va_list args) {
    if (vsnprintf(out, size, format, args) < 0)
        out[0] = 0;
}

/**
 * Prints one line on the console.
 *
 * @param format printf format.
 */
[[gnu::format(printf, 1, 2)]] static void say(const char *format, ...) {
    char line[MOTECH_CONSOLE_LINE_MAX];
    va_list args;
    va_start(args, format);
    write_text(line, sizeof line, format, args);
    va_end(args);
    motech_console_print(check.console, line);
}

/**
 * Counts a fault of the arena in play and prints it.
 *
 * @param at Where it is, in metres.
 * @param format printf format.
 */
[[gnu::format(printf, 2, 3)]] static void fault(MoTechVec3 at, const char *format, ...) {
    char text[MOTECH_CONSOLE_LINE_MAX / 2];
    va_list args;
    va_start(args, format);
    write_text(text, sizeof text, format, args);
    va_end(args);
    ++check.faults;
    say("fault: %s: %s, at %.2f %.2f %.2f, polygon %d", Pack_ArenaName((int)check.levels[check.at]),
        text, (double)at.x, (double)at.y, (double)at.z, Sv_NavPolygon(check.nav, at));
}

/**
 * Gives the place of a point of the graph.
 *
 * @param index Its index, which the graph holds.
 * @return The place in game units.
 */
static CVector3 place_of(int32_t index) {
    const NavigationPoint *point = navigationRecord(g_navigationGraph.points, index);
    return point->position;
}

/**
 * Gives a point of the graph as the end of a way. A deep point is a place in the water and not on its surface.
 *
 * @param index Its index, which the graph holds.
 * @return The end.
 */
static Spot spot_of(int32_t index) {
    static constexpr uint32_t WATER = 0x10U, DEEP = 0x20U;
    const NavigationPoint *point = navigationRecord(g_navigationGraph.points, index);
    Spot out = {.at = point->position, .wet = ((uint32_t)navigation_point_flags(point) & (WATER | DEEP)) != 0U};
    if (((uint32_t)navigation_point_flags(point) & DEEP) != 0U)
        out.at.y += DIVED;
    return out;
}

/**
 * Turns a place in metres into game units.
 *
 * @param at The place in metres.
 * @return The place in game units.
 */
static CVector3 units(MoTechVec3 at) {
    const MoTechVec3 scaled = motech_vec3_scale(at, LEVEL_UNITS_PER_METRE);
    return (CVector3){scaled.x, scaled.y, scaled.z};
}

/**
 * Tells whether a body is at the end of its way. In water it may swim or stand on the bed.
 *
 * @param body The body.
 * @param to The end.
 * @return True when a bot takes it for its next point.
 */
static bool arrived(const LevelActor *body, const Spot *to) {
    const float under = to->at.y - body->position0.y;
    return hypotf(to->at.x - body->position0.x, to->at.z - body->position0.z) < ARRIVED &&
           under > -ARRIVED_HIGH && under < ARRIVED_HIGH + (to->wet ? DIVED : 0.0F);
}

/**
 * Moves a body one step toward a place with the collision of the game. Other fighters and platforms
 * do not stand in its way.
 *
 * @param body The body.
 * @param to The place.
 * @param rises True while the rise of a jump holds.
 */
static void step_toward(LevelActor *body, CVector3 to, bool rises) {
    const uint32_t motion = (uint32_t)body->motionState;
    const bool swims = (motion & (uint32_t)SWIMS) != 0U;
    const float x = to.x - body->position0.x, z = to.z - body->position0.z;
    const float y = swims && !rises ? to.y - body->position0.y : 0.0F;
    const float length = hypotf(hypotf(x, y), z);
    const float part = length > PACE ? PACE / length : 1.0F;
    const CVector3 next = {body->position0.x + x * part, body->position0.y + y * part,
                           body->position0.z + z * part};
    enum CollisionProfile profile = COLLISION_PROFILE_JUMP;
    if (rises)
        body->position1.y = g_playerJumpAscentSpeedScale * ((const Resource_u1 *)body->definition)->value20;
    else if (swims)
        profile = COLLISION_PROFILE_SWIM;
    else if ((motion & (uint32_t)GROUNDED) != 0U)
        profile = COLLISION_PROFILE_GROUND;
    CCollisionInfo2_t settings = g_collisionProfiles[profile];
    settings.dwFlags &= ~((uint32_t)MEETS_PLAYERS | (uint32_t)MEETS_PLATFORMS);
    (void)Unicol_MoveActorWithCollision(body, next, &settings.dwFlags, STEP_TIME);
}

/**
 * Makes the body of a fighter and lets it settle at a place, on the ground or in water.
 *
 * @param from The place.
 * @return The body.
 */
static LevelActor body_at(const Spot *from) {
    LevelActor body = *check.model;
    body.position0 = from->at;
    body.position0.y += from->wet ? -GAIN : RAISED;
    body.position1 = (CVector3){0};
    body.attached = nullptr;
    body.model = nullptr;
    body.floorHeight = from->at.y;
    body.floorDirection = (CVector3){0.0F, 1.0F, 0.0F};
    body.motionState = 0;
    for (int i = 0; i < SETTLE_STEPS && ((uint32_t)body.motionState & ((uint32_t)GROUNDED | (uint32_t)SWIMS)) == 0U; ++i)
        step_toward(&body, body.position0, false);
    return body;
}

/**
 * Lets a swimmer on a leap jump again once the rise before is over.
 *
 * @param kind The link kind.
 * @param swims True in water.
 * @param risen The time since the last jump.
 * @return The time since the jump, 0 for a new one.
 */
static float jumped(int kind, bool swims, float risen) {
    const bool leaps = kind == LEAP && swims;
    return leaps && risen >= g_playerBotJumpAscentLimit ? 0.0F : risen;
}

/**
 * Sends a body from one place to another as a bot steers: straight at the end, on the ground, in the
 * air or in water.
 *
 * @param from Where it starts.
 * @param to Where it goes.
 * @param kind The link kind. A leap jumps after a short run, and out of water again and again.
 * @param stopped Receives the last place in metres.
 * @return True when it arrived.
 */
static bool travel(const Spot *from, const Spot *to, int kind, MoTechVec3 *stopped) {
    LevelActor body = body_at(from);
    float nearest = INFINITY;
    float risen = kind == LEAP ? -STEP_TIME * RUN_UP : INFINITY; /* time since the jump */
    for (int step = 0, still = 0; step < MOST_STEPS && still < STILL_STEPS && body.position0.y > from->at.y - LOST;
         ++step, ++still) {
        const bool swims = ((uint32_t)body.motionState & (uint32_t)SWIMS) != 0U;
        const bool stands = ((uint32_t)body.motionState & (uint32_t)GROUNDED) != 0U;
        const bool held = stands || swims;
        if (held && arrived(&body, to))
            break;
        risen = jumped(kind, swims, risen);
        const bool rises = risen >= 0.0F && risen < g_playerBotJumpAscentLimit;
        const float height = body.position0.y;
        const CVector3 aim = {to->at.x, to->at.y - (to->wet ? DIVED : 0.0F), to->at.z};
        step_toward(&body, aim, rises);
        risen += STEP_TIME;
        const float left = hypotf(to->at.x - body.position0.x, to->at.z - body.position0.z);
        const bool falls = !held && body.position0.y < height - GAIN;
        if (left < nearest - GAIN || falls)
            still = 0;
        nearest = fminf(nearest, left);
    }
    *stopped = Sv_NavMetres(body.position0);
    return arrived(&body, to);
}

/** What stands before a body. */
typedef struct Hold {
    const LevelTriangle *face; /* null for none */
    float away, low, high;     /* from the middle of the body, and over its feet */
} Hold;

/**
 * Finds the face that holds a body: the nearest one before it that is too steep to stand on.
 *
 * @param at The feet of the body.
 * @param to Where it goes.
 * @return The face.
 */
static Hold hold_of(CVector3 at, CVector3 to) {
    enum { NEAR = 512 };
    const LevelMesh *mesh = Level_Mesh(Level_InPlay());
    const float reach = InstHdr_GetActorReach((void *)check.model) + STEP_SLACK;
    const float tall = Gobjinst_GetActorHeight((void *)check.model);
    const float low[3] = {at.x - reach, at.y, at.z - reach}, high[3] = {at.x + reach, at.y + tall, at.z + reach};
    uint32_t found[NEAR];
    const size_t count = LevelMesh_Query(mesh, low, high, true, found, NEAR);
    Hold out = {.away = INFINITY};
    for (size_t i = 0; i < count && i < NEAR; ++i) {
        const LevelTriangle *face = LevelMesh_Triangle(mesh, found[i]);
        const float *n = face->normal, *v = face->v[0];
        const float away = n[0] * (at.x - v[0]) + n[2] * (at.z - v[2]);
        const bool level = fabsf(n[1]) >= g_collisionUpwardNormalThreshold;
        const bool behind = n[0] * (to.x - at.x) + n[2] * (to.z - at.z) >= 0.0F;
        const bool nearer = away >= 0.0F && away < out.away;
        if (level || behind || !nearer)
            continue;
        out = (Hold){face, away, fminf(fminf(v[1], face->v[1][1]), face->v[2][1]) - at.y,
                     fmaxf(fmaxf(v[1], face->v[1][1]), face->v[2][1]) - at.y};
    }
    return out;
}

/**
 * Names what holds a body.
 *
 * @param hold What stands before it.
 * @return The words.
 */
static const char *hold_name(const Hold *hold) {
    if (!hold->face)
        return "before nothing";
    return hold->face->wall ? "at an open edge" : "at a wall";
}

/**
 * Tries one way of a link and names it when the body does not arrive.
 *
 * @param from The point it starts at.
 * @param to The point it ends at.
 * @param kind The link kind.
 */
static void try_link(int32_t from, int32_t to, int kind) {
    MoTechVec3 stopped;
    const Spot start = spot_of(from), end = spot_of(to);
    if (travel(&start, &end, kind, &stopped))
        return;
    const MoTechVec3 a = Sv_NavMetres(place_of(from)), b = Sv_NavMetres(place_of(to));
    const Hold hold = hold_of(units(stopped), end.at);
    fault(stopped, "%s from point %d (%.2f %.2f %.2f) to %d (%.2f %.2f %.2f) stops %s, %.1f units away, %.0f to %.0f over the feet",
          KIND_NAMES[kind], from, (double)a.x, (double)a.y, (double)a.z, to, (double)b.x, (double)b.y, (double)b.z,
          hold_name(&hold), (double)hold.away, (double)hold.low,
          (double)hold.high);
}

/**
 * Looks whether a lift runs and a bot that waits for it stands clear of its deck.
 *
 * @param index The point it waits at.
 */
static void try_lift_point(int32_t index) {
    const NavigationSearchNode *node = Portal_FindSearchNode(&g_navigationGraph, index);
    const CVector3 at = place_of(index);
    if (!node || !node->platform) {
        fault(Sv_NavMetres(at), "lift point %d has no lift", index);
        return;
    }
    if (Rumble_TestActorStateBit(&g_world, node->platform) == 0)
        fault(Sv_NavMetres(node->platform->position0), "the lift of point %d is switched off", index);
    const ActorDefinitionFlagsView *definition = node->platform->definition;
    const CollisionShapeDefinition *deck = (const CollisionShapeDefinition *)&definition->flags;
    const float x = fabsf(at.x - node->endpoint.x - deck->center.x);
    const float z = fabsf(at.z - node->endpoint.z - deck->center.z);
    /* CPlatformCollision_BuildWorldBounds grows the box of a deck by half the radius of a fighter. */
    if (x < (deck->halfWidth + BODY) * 0.5F && z < (deck->halfDepth + BODY) * 0.5F)
        fault(Sv_NavMetres(at), "lift point %d lies under the deck", index);
}

/**
 * Takes the body along every link of the graph, both ways where a bot goes both ways. A climb and a
 * pad are counted and not tried.
 *
 * @param tried Receives the number of each kind.
 */
static void try_links(unsigned tried[KINDS]) {
    for (int32_t i = 0; i < g_navigationGraph.m_nNavLinks; ++i) {
        const NavigationPortal *link = navigationRecord(g_navigationGraph.m_pusNavLinks, i);
        const int kind = link->kind % KINDS;
        ++tried[kind];
        if (kind == LIFT) {
            try_lift_point(link->first);
        } else if (kind != CLIMB && kind != LEVEL_LINK_TELEPORTER && kind != LEVEL_LINK_SPRING) {
            try_link(link->first, link->second, kind == LEVEL_LINK_STEP ? WALK : kind);
            if (kind == WALK || kind == SWIM)
                try_link(link->second, link->first, kind);
        }
    }
}

/**
 * The middle of a polygon.
 *
 * @param poly The polygon.
 * @return The mean of its corners.
 */
static MoTechVec3 middle_of(const MoTechNavPoly *poly) {
    MoTechVec3 sum = {0};
    for (int i = 0; i < poly->vert_count; ++i)
        sum = motech_vec3_add(sum, poly->verts[i]);
    return motech_vec3_scale(sum, 1.0F / (float)poly->vert_count);
}

/**
 * The area of a polygon seen from above.
 *
 * @param poly The polygon.
 * @return Square metres.
 */
static float area_of(const MoTechNavPoly *poly) {
    float twice = 0.0F;
    for (int i = 0; i < poly->vert_count; ++i) {
        const MoTechVec3 a = poly->verts[i], b = poly->verts[(i + 1) % poly->vert_count];
        twice += a.x * b.z - b.x * a.z;
    }
    return fabsf(twice) / 2.0F;
}

/**
 * Gives a polygon the number of a neighbour that has a lower one.
 *
 * @param p The polygon.
 * @return True when its number changed.
 */
static bool lower_part(int p) {
    const MoTechNavPoly *poly = motech_nav_poly(check.nav, p);
    const int before = check.part[p];
    for (int e = 0; e < poly->vert_count; ++e) {
        const int next = poly->neighbours[e];
        if (next >= 0 && check.part[next] < check.part[p])
            check.part[p] = check.part[next];
    }
    return check.part[p] != before;
}

/**
 * Numbers the parts of the mesh: the polygons joined over shared edges.
 *
 * @return False without memory.
 */
static bool find_parts(void) {
    check.polys = 0;
    while (motech_nav_poly(check.nav, check.polys))
        ++check.polys;
    check.part = malloc(sizeof *check.part * ((size_t)check.polys + 1));
    if (!check.part)
        return false;
    for (int i = 0; i < check.polys; ++i)
        check.part[i] = i;
    for (bool grew = true; grew;) {
        grew = false;
        for (int p = 0; p < check.polys; ++p)
            grew = lower_part(p) || grew;
    }
    return true;
}

/**
 * Takes the body through the shared edge of two polygons, from the middle of one to that of the
 * other. The polygon with the lower number tries it, and a shore has links of its own.
 *
 * @param p One polygon.
 * @param edge The number of the edge.
 * @return 1 when the edge was tried.
 */
static unsigned try_edge(int p, int edge) {
    const MoTechNavPoly *poly = motech_nav_poly(check.nav, p);
    const int n = poly->neighbours[edge];
    const MoTechNavPoly *next = motech_nav_poly(check.nav, n);
    if (n < p || next->area != poly->area)
        return 0;
    const bool wet = poly->area == MOTECH_NAV_SWIM;
    const int kind = wet ? SWIM : WALK;
    const MoTechVec3 sum =
        motech_vec3_add(poly->verts[edge], poly->verts[(edge + 1) % poly->vert_count]);
    const Spot first = {units(middle_of(poly)), wet}, gate = {units(motech_vec3_scale(sum, 0.5F)), wet};
    const Spot last = {units(middle_of(next)), wet};
    MoTechVec3 stopped;
    if (!travel(&first, &gate, kind, &stopped) || !travel(&gate, &last, kind, &stopped))
        fault(stopped, "the edge from polygon %d to %d stops the body", p, n);
    return 1;
}

/**
 * Takes the body from the middle of a floor polygon to one of its corners and back. A polygon is convex, so a bot pushed off
 * its way may stand anywhere in it and walk straight on.
 *
 * @param p The polygon.
 * @param corner The number of the corner.
 * @return 1 when the corner was tried.
 */
static unsigned try_corner(int p, int corner) {
    static constexpr float INSIDE = 0.95F; /* of the way to the corner */
    const MoTechNavPoly *poly = motech_nav_poly(check.nav, p);
    if (poly->area != MOTECH_NAV_WALK)
        return 0;
    const MoTechVec3 middle = middle_of(poly);
    const MoTechVec3 out = motech_vec3_sub(poly->verts[corner], middle);
    const Spot from = {.at = units(middle)}, to = {.at = units(motech_vec3_add(middle, motech_vec3_scale(out, INSIDE)))};
    MoTechVec3 stopped;
    if (!travel(&from, &to, WALK, &stopped))
        fault(stopped, "a corner of polygon %d is out of reach from its middle", p);
    else if (!travel(&to, &from, WALK, &stopped))
        fault(stopped, "the middle of polygon %d is out of reach from a corner", p);
    return 1;
}

/**
 * Marks the parts of the mesh that hold a point of the graph.
 *
 * @param used All false, receives the marks.
 */
static void mark_used(bool *used) {
    for (int32_t i = 0; i < g_navigationGraph.m_nNavNodes; ++i) {
        const int poly = Sv_NavPolygon(check.nav, Sv_NavMetres(place_of(i)));
        if (poly >= 0)
            used[check.part[poly]] = true;
    }
}

/**
 * Tries every shared edge and every corner that bots use, and names the parts of the mesh no bot gets to.
 *
 * @param lost Receives the square metres that no bot gets to.
 * @return The number of edges and corners.
 */
static unsigned try_mesh(float *lost) {
    unsigned tried = 0;
    bool *used = calloc((size_t)check.polys + 1, sizeof *used);
    float *size = calloc((size_t)check.polys + 1, sizeof *size);
    if (used && size) {
        mark_used(used);
        for (int p = 0; p < check.polys; ++p) {
            const MoTechNavPoly *poly = motech_nav_poly(check.nav, p);
            size[check.part[p]] += area_of(poly);
            for (int e = 0; used[check.part[p]] && e < poly->vert_count; ++e)
                tried += (poly->neighbours[e] >= 0 ? try_edge(p, e) : 0) + try_corner(p, e);
        }
        for (int p = 0; p < check.polys; ++p) {
            if (check.part[p] != p || used[p])
                continue;
            const MoTechVec3 at = middle_of(motech_nav_poly(check.nav, p));
            *lost += size[p];
            say("island: %s: %.1f m2 around %.2f %.2f %.2f, polygon %d",
                Pack_ArenaName((int)check.levels[check.at]), (double)size[p], (double)at.x,
                (double)at.y, (double)at.z, p);
        }
    } else {
        fault((MoTechVec3){0}, "there is no memory for the mesh");
    }
    free(used);
    free(size);
    return tried;
}

/**
 * Searches the route between a point and a place both ways.
 *
 * @param hub The point.
 * @param place The place in metres.
 * @param name What stands there.
 * @param number Its number.
 */
static void try_route(int32_t hub, MoTechVec3 place, const char *name, unsigned number) {
    CVector3 at = units(place);
    const int32_t point = Portal_FindNearestPointIndex(&g_navigationGraph, &at);
    const CVector3 near = place_of(point);
    if (hypotf(hypotf(near.x - at.x, near.y - at.y), near.z - at.z) > 2.0F * ARRIVED_HIGH) {
        fault(place, "%s %u has no point of the graph", name, number);
        return;
    }
    Route_SearchSingleGoalPath(&g_navigationGraph, hub, point);
    if (g_navigationGraph.result < 0)
        fault(place, "no route leads to %s %u", name, number);
    Route_SearchSingleGoalPath(&g_navigationGraph, point, hub);
    if (g_navigationGraph.result < 0)
        fault(place, "no route leads from %s %u", name, number);
}

/**
 * Searches the routes between the first start and the flag and the bases.
 *
 * @param hub The point of the first start.
 * @param spawns The places of the arena.
 * @return The number of places, 0 for an arena without a flag.
 */
static unsigned try_capture_routes(int32_t hub, const LevelSpawns *spawns) {
    if (spawns->base_count == 0)
        return 0;
    try_route(hub, motech_vec3(spawns->flag[0], spawns->flag[1], spawns->flag[2]), "flag", 0);
    for (uint32_t i = 0; i < spawns->base_count; ++i) {
        const float *p = spawns->bases[i];
        try_route(hub, motech_vec3(p[0], p[1], p[2]), "base", i);
    }
    return spawns->base_count + 1;
}

/**
 * Searches the routes from the first start to every start, pickup, flag and base and back. Any two of them are
 * joined when none is missing.
 *
 * @param arena The arena.
 * @return The number of places.
 */
static unsigned try_routes(const Pack_Arena *arena) {
    static LevelSpawns spawns;
    char why[256];
    if (LevelRoot_Spawns(check.vfs, arena->directory, &spawns, why, sizeof why) != MOTECH_OK) {
        fault((MoTechVec3){0}, "%s", why);
        return 0;
    }
    const float *first = spawns.starts[0].position;
    CVector3 at = units(motech_vec3(first[0], first[1], first[2]));
    const int32_t hub = Portal_FindNearestPointIndex(&g_navigationGraph, &at);
    for (uint32_t i = 0; i < spawns.start_count; ++i) {
        const float *p = spawns.starts[i].position;
        try_route(hub, motech_vec3(p[0], p[1], p[2]), "start", i);
    }
    for (uint32_t i = 0; i < spawns.item_count; ++i) {
        const float *p = spawns.items[i].position;
        try_route(hub, motech_vec3(p[0], p[1], p[2]), "pickup", i);
    }
    return spawns.start_count + spawns.item_count + try_capture_routes(hub, &spawns);
}

/**
 * Checks the arena in play and prints its sum.
 */
static void check_arena(void) {
    const Pack_Arena *arena = Pack_ArenaByLevel(check.levels[check.at]);
    unsigned tried[KINDS] = {0}, edges = 0;
    float lost = 0.0F;
    check.faults = 0;
    check.nav = Sv_NavFileLoad(check.vfs);
    if (check.nav && find_parts()) {
        try_links(tried);
        edges = try_mesh(&lost);
    } else {
        fault((MoTechVec3){0}, "the navmesh does not load");
    }
    const unsigned places = try_routes(arena);
    say("navcheck: %s: %u faults, %d points, walk %u wade %u fall %u climb %u lift %u swim %u leap %u teleporter %u spring %u, "
        "%u edges and corners, %u places, %.1f m2 in islands",
        arena->name, check.faults, g_navigationGraph.m_nNavNodes, tried[WALK], tried[WADE], tried[FALL],
        tried[CLIMB], tried[LIFT], tried[SWIM], tried[LEAP], tried[LEVEL_LINK_TELEPORTER], tried[LEVEL_LINK_SPRING], edges, places, (double)lost);
    check.total += check.faults;
    motech_nav_destroy(check.nav);
    free(check.part);
    check.nav = nullptr;
    check.part = nullptr;
}

/**
 * Goes on to the next arena, or ends the check after the last.
 */
static void next_arena(void) {
    check.settled = check.waited = check.pause = 0;
    if (++check.at < check.count)
        return;
    say("navcheck: %zu arenas, %u faults", check.count, check.total);
    check.failed = check.total > 0;
    check.runs = false;
    Sys_FrameRequestQuit();
}

/**
 * Finds a bot whose body can go along the links.
 *
 * @return The bot, or null.
 */
static const LevelActor *living_bot(void) {
    for (const SharedPlayer *player = g_transientPlayerList; player; player = player->next)
        if (player->computerControlled && player->health > 0)
            return &player->actor;
    return nullptr;
}

/**
 * Counts an arena that no match can play as a fault and goes on to the next one.
 *
 * @param why What is wrong with it.
 */
static void skip_arena(const char *why) {
    fault((MoTechVec3){0}, "%s", why);
    ++check.total;
    next_arena();
}

/**
 * Asks for the match on the arena, and again while none begins.
 */
static void ask_for_match(void) {
    if (++check.waited > MOST_WAIT) {
        skip_arena("the arena does not begin");
        return;
    }
    if (check.pause == 0) {
        char demo[PACK_NAME_BYTES + 32];
        Com_Text(demo, sizeof demo, "demo 2 1 \"%s\" bloodlust", Pack_ArenaName((int)check.levels[check.at]));
        (void)motech_console_exec(check.console, demo);
        check.pause = ASK_AGAIN;
    }
    --check.pause;
}

bool Sv_NavCheckRuns(void) {
    return check.runs;
}

bool Sv_NavCheckFailed(void) {
    return check.failed;
}

void Sv_NavCheckTick(void) {
    if (!check.runs)
        return;
    if (Pack_ArenaByLevel(check.levels[check.at])->hidden) {
        skip_arena("the arena is hidden, the line that hides it says why");
        return;
    }
    if (!Runner_MatchInPlay()) {
        ask_for_match();
        return;
    }
    if (Runner_LevelInPlay() != (int)check.levels[check.at])
        return; /* the match before still ends */
    check.model = living_bot();
    if (!check.model || ++check.settled < SETTLED)
        return;
    for (const SharedPlayer *player = g_transientPlayerList; player; player = player->next)
        say("navcheck: %s: a body has the radius %.2f, the reach %.2f and the height %.2f%s", Pack_ArenaName((int)check.levels[check.at]),
            (double)Gobjinst_GetActorRadius((void *)&player->actor), (double)InstHdr_GetActorReach((void *)&player->actor),
            (double)Gobjinst_GetActorHeight((void *)&player->actor), &player->actor == check.model ? ", and goes along the links" : "");
    check_arena();
    char why[256];
    if (!Runner_RequestRoundEnd(true, why, sizeof why))
        say("navcheck: %s", why);
    next_arena();
}

/**
 * Adds the arenas that a word names: one arena, all of a pack or all there are.
 *
 * @param word The word.
 * @return True when it names any.
 */
static bool add_arenas(const char *word) {
    const size_t before = check.count;
    for (size_t p = 0; p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        const bool whole = strcmp(word, "all") == 0 || strcmp(word, pack->id) == 0;
        for (size_t i = 0; i < pack->arena_count && check.count < LEVELS; ++i)
            if (whole || strcmp(word, pack->arenas[i].name) == 0)
                check.levels[check.count++] = pack->arenas[i].level;
    }
    return check.count > before;
}

/**
 * The navcheck command.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv The arenas.
 */
static void navcheck_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    check = (struct Check){.console = console, .vfs = check.vfs, .failed = true};
    bool named = argc > 1;
    for (int i = 1; i < argc; ++i)
        named = add_arenas(argv[i]) && named;
    check.runs = named;
    if (!named) {
        motech_console_print(console, "usage: navcheck all|PACK|ARENA...");
        Sys_FrameRequestQuit();
    }
}

int Sv_NavCheckOpen(MoTechConsole *console, MoTechVfs *vfs) {
    check = (struct Check){.console = console, .vfs = vfs};
    return motech_console_register(console, COMMAND, navcheck_command, nullptr,
                                   "navcheck all|PACK|ARENA... : test the navmesh of arenas with the "
                                   "collision of the game, then end the server");
}

void Sv_NavCheckClose(void) {
    if (check.console && motech_console_has_command(check.console, COMMAND))
        (void)motech_console_unregister(check.console, COMMAND);
    check.console = nullptr;
}
