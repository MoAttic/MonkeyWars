/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The move of an actor against the solid mesh of the pack arena in play, triangle by triangle, as the default case of
 * PolyCol_TraceMeshTriangle sorts and sweeps a prop triangle. A hit names no element. */
#include <stdlib.h>

#include "TYPES.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/TRIPLE.H"
#include "ANIM/CCOLLISION_TESTOFFSETPOLYGON.H"
#include "PORT/GAME_FAIL.H"

#include "level/level_build.h"
#include "level/level_mesh.h"

enum {
    TRACE_FLOOR = 1,
    TRACE_CEILING = 2,
    TRACE_WALL = 3,
    TRACE_CLIMB = 4,
    TRACE_SWIMS = 0x1000, /* the flag of a move in water, where nobody climbs */
    TRACE_NEAR_TRIANGLES = 256,
    FIGHTER_FLAGS = 0x300000
};

extern s32 CCollision_TestSegmentPolygon(ActorMotion *ray, SurfaceHit *polygon, s32 keep);
extern void Level_TraceMesh(ActorMotion *ray);

static void trace_triangle(ActorMotion *ray, const LevelTriangle *tri, s32 segments, f32 step) {
    /* A triangle stops a move from its front only. */
    const CVector3 way = ray->velocity;
    if (tri->normal[0] * way.x + tri->normal[1] * way.y + tri->normal[2] * way.z >= 0.0f) {
        return;
    }
    const CCollisionInfo2_t *surface = ray->motionSettings;
    SurfaceHit polygon;
    __builtin_memset(&polygon, 0, sizeof(polygon));
    polygon.vertexCount = 3;
    /* The game winds a face the other way round than the mesh file does. */
    static const int order[3] = {0, 2, 1};
    for (int i = 0; i < 3; i++) {
        polygon.vertices[i].x = tri->v[order[i]][0];
        polygon.vertices[i].y = tri->v[order[i]][1];
        polygon.vertices[i].z = tri->v[order[i]][2];
    }
    polygon.normal.x = tri->normal[0];
    polygon.normal.y = tri->normal[1];
    polygon.normal.z = tri->normal[2];
    polygon.index = -1;
    const int flat = polygon.normal.y < 0.0f ? -polygon.normal.y < g_collisionDownwardNormalThreshold
                                             : polygon.normal.y < g_collisionUpwardNormalThreshold;
    if (flat) {
        polygon.type = tri->climb && ((uint32_t)ray->flags & (uint32_t)TRACE_SWIMS) == 0 ? TRACE_CLIMB : TRACE_WALL;
        polygon.kind = (int32_t)surface->WallBehavior;
    } else {
        polygon.type = polygon.normal.y < 0.0f ? TRACE_CEILING : TRACE_FLOOR;
        /* A walk has paid the friction of the ground before its sweep. Paid again at every facet it meets, the rest of the
         * step is cut and the walk hitches. A fall pays it where it lands. */
        polygon.response = ray->grounded != 0 ? 0.0f : surface->GroundFriction;
        polygon.kind = (int32_t)surface->GroundBehavior;
    }
    if (ray->sweepExtentFirst == 0.0f && ray->radius == 0.0f) {
        CCollision_TestSegmentPolygon(ray, &polygon, 1);
        return;
    }
    CVector3 offset = {0.0f, ray->sweepExtentFirst, 0.0f};
    for (s32 i = segments - 1; i >= 0; i--) {
        int skip;
        if (i == segments - 1) {
            skip = polygon.type == TRACE_CEILING;
        } else if (i == 0) {
            skip = polygon.type == TRACE_FLOOR;
        } else {
            skip = !flat;
        }
        if (!skip) {
            CCollision_TestOffsetPolygon(ray, &offset, ray->sweepExtentFirst, &polygon, 1);
        }
        offset.y += step;
    }
}

void Level_TraceMesh(ActorMotion *ray) {
    const Level *level = Level_InPlay();
    if (level == NULL) {
        return;
    }
    const LevelMesh *mesh = Level_Mesh(level);
    s32 segments = 1;
    f32 step = 1.0f;
    if (ray->sweepExtentFirst != 0.0f) {
        segments = (s32)(ray->height / ray->sweepExtentFirst) + 1;
        if (segments < 2) {
            segments = 2;
        }
        step = (ray->height - 2.0f * ray->sweepExtentFirst) / (f32)(segments - 1);
    }
    const int fighter = ray->actor != NULL && ray->actor->kind == 1 && ((uint32_t)ray->actor->flags & (uint32_t)FIGHTER_FLAGS) != 0;
    const f32 reach = ray->sweepExtentLast;
    const float low[3] = {ray->boundsMin.x - reach, ray->boundsMin.y - reach, ray->boundsMin.z - reach};
    const float high[3] = {ray->boundsMax.x + reach, ray->boundsMax.y + reach, ray->boundsMax.z + reach};
    uint32_t nearby[TRACE_NEAR_TRIANGLES];
    uint32_t *found = nearby;
    size_t count = LevelMesh_Query(mesh, low, high, fighter, nearby, TRACE_NEAR_TRIANGLES);
    if (count > TRACE_NEAR_TRIANGLES) {
        found = malloc(count * sizeof(*found));
        if (found == NULL) {
            G_Fatal("no memory to trace %u arena triangles", (unsigned)count);
        }
        count = LevelMesh_Query(mesh, low, high, fighter, found, count);
    }
    for (size_t i = 0; i < count; i++) {
        trace_triangle(ray, LevelMesh_Triangle(mesh, found[i]), segments, step);
    }
    if (found != nearby) {
        free(found);
    }
}
