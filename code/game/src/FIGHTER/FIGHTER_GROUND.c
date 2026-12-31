/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ground a ragdoll falls on: the solid triangles near it. A pack arena gives them from its mesh, a cartridge
 * level from its placed props and from the tops of its deadly volumes, which stop the living over a hole in the props.
 */
#include <math.h>
#include <stdint.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJB.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GETPACKSECTION.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "assets/pack_model.h"
#include "level/level_build.h"
#include "level/level_mesh.h"

extern void Graphu64_TransformPoint(void *matrix, void *inputPoint, void *transformedPoint);

enum {
    GROUND_TRIANGLES = 16384
};
static constexpr uint32_t PROP_OPEN = 0x10u; /* a prop that nothing collides with */
static constexpr uint32_t PART_DOUBLE_SIDED = 4u;
static constexpr uint32_t REGION_VOLUME = 0x40u;   /* a floor polygon that has a ceiling over it */
static constexpr uint32_t SURFACE_DEADLY = 0x4000u; /* a surface record that kills who stands in it */

static MoTechVec3 s_vertices[GROUND_TRIANGLES * 3];
static uint32_t s_indices[GROUND_TRIANGLES * 3];
static uint16_t s_surfaces[GROUND_TRIANGLES];
static uint32_t s_triangles;

/* Takes corners in game units, counter clockwise from outside. */
static void add_triangle(const float a[3], const float b[3], const float c[3]) {
    if (s_triangles == GROUND_TRIANGLES)
        G_Fatal("Fighter_Ground: more than %d triangles meet one box", GROUND_TRIANGLES);
    const float *corners[3] = {a, b, c};
    for (uint32_t i = 0; i < 3; ++i) {
        const uint32_t v = s_triangles * 3 + i;
        s_vertices[v] = motech_vec3(corners[i][0] / (f32)FIGHTER_UNITS_PER_METRE, corners[i][1] / (f32)FIGHTER_UNITS_PER_METRE,
                                    corners[i][2] / (f32)FIGHTER_UNITS_PER_METRE);
        s_indices[v] = v;
    }
    s_surfaces[s_triangles++] = 0;
}

static bool meets(const float a[3], const float b[3], const float c[3], const float low[3], const float high[3]) {
    for (int k = 0; k < 3; ++k) {
        if (fminf(a[k], fminf(b[k], c[k])) > high[k] || fmaxf(a[k], fmaxf(b[k], c[k])) < low[k])
            return false;
    }
    return true;
}

/* A body comes with the walls on the open edges of the floors. They hold the fighter while it lives, and a blow that threw it
 * past one would let it fall for ever. */
static void arena_ground(const Level *level, const float low[3], const float high[3]) {
    static uint32_t found[GROUND_TRIANGLES];
    const LevelMesh *mesh = Level_Mesh(level);
    const size_t count = LevelMesh_Query(mesh, low, high, true, found, GROUND_TRIANGLES);
    if (count > GROUND_TRIANGLES)
        G_Fatal("Fighter_Ground: %zu triangles meet one box", count);
    for (size_t i = 0; i < count; ++i) {
        const LevelTriangle *tri = LevelMesh_Triangle(mesh, found[i]);
        add_triangle(tri->v[0], tri->v[1], tri->v[2]);
    }
}

/* The game winds its triangles the other way round, so two corners trade places. */
static void prop_ground(PlacedProp *prop, const float low[3], const float high[3]) {
    void **resource = (void **)prop->loadedResource;
    if (resource == NULL)
        return;
    const Pack_Model *model = Geometry_ModelPack(Geometry_ModelBlockKey(*resource));
    for (uint32_t p = 0; p < model->part_count; ++p) {
        const Pack_ModelPart *part = &model->parts[p];
        for (uint32_t i = 0; i + 2 < part->index_count; i += 3) {
            float corner[3][3];
            for (int c = 0; c < 3; ++c) {
                const float *from = model->vertices[model->indices[part->first_index + i + (uint32_t)c]].position;
                CVector3 point = {from[0], from[1], from[2]};
                CVector3 placed;
                Graphu64_TransformPoint(prop->matrix, &point, &placed);
                corner[c][0] = placed.x;
                corner[c][1] = placed.y;
                corner[c][2] = placed.z;
            }
            if (!meets(corner[0], corner[1], corner[2], low, high))
                continue;
            add_triangle(corner[2], corner[1], corner[0]);
            if ((uint32_t)part->flags & PART_DOUBLE_SIDED)
                add_triangle(corner[0], corner[1], corner[2]);
        }
    }
}

/* True when the box of a prop meets the box of the two corners. */
static bool prop_overlaps(const PlacedProp *prop, const float low[3], const float high[3]) {
    const float least[3] = {prop->min.x, prop->min.y, prop->min.z};
    const float most[3] = {prop->max.x, prop->max.y, prop->max.z};
    for (int axis = 0; axis < 3; ++axis) {
        if (!(least[axis] <= high[axis]) || !(most[axis] >= low[axis]))
            return false;
    }
    return true;
}

/* Walks the sectors and their props as the collision trace of the game does. */
static void level_ground(const float low[3], const float high[3]) {
    typedef struct PropSet {
        s32 size;
        s32 count;
    } PropSet;
    for (s32 i = 0; i < g_world.sectorCount; ++i) {
        const WorldSector *sector = &g_world.sectors[i];
        const CQuatern *rect = (const CQuatern *)sector->bounds; /* min x, min z, max x, max z */
        const bool beyondX = rect->x > high[0] || rect->z < low[0];
        const bool beyondZ = rect->y > high[2] || rect->w < low[2];
        if (beyondX || beyondZ)
            continue;
        PropSet *set = GetPackSection(*(void **)sector->resource, 0);
        PlacedProp *prop = (PlacedProp *)(void *)(set + 1);
        for (s32 n = 0; n < set->count; ++n, ++prop) {
            if (!((uint32_t)prop->flags & PROP_OPEN) && prop_overlaps(prop, low, high))
                prop_ground(prop, low, high);
        }
    }
}

/* The top of a deadly volume, where a living fighter dies and stays. Its floor lies far below. */
static void deadly_top(const Node75 *polygon, const float low[3], const float high[3]) {
    const Shared_Surface *surface = Scene_GetModelRecordByIndexPointer(&g_world, &polygon->reservedHalf);
    if (surface == NULL || !((uint32_t)surface->flags & SURFACE_DEADLY))
        return;
    const CollisionBuildVertex *vertex[3] = {polygon->prev, polygon->cur, polygon->next};
    float corner[3][3];
    for (int c = 0; c < 3; ++c) {
        corner[c][0] = vertex[c]->x;
        corner[c][1] = vertex[c]->ceiling;
        corner[c][2] = vertex[c]->z;
    }
    if (!meets(corner[0], corner[1], corner[2], low, high))
        return;
    /* The walk mesh winds either way, and a body lands on it from above. */
    const float up = (corner[1][2] - corner[0][2]) * (corner[2][0] - corner[0][0]) -
                     (corner[1][0] - corner[0][0]) * (corner[2][2] - corner[0][2]);
    const int second = up > 0.0f ? 1 : 2;
    add_triangle(corner[0], corner[second], corner[3 - second]);
}

/* The floor polygons of the level are one table for all of it, loaded or not loaded sectors alike. */
static void volume_ground(const float low[3], const float high[3]) {
    if (g_world.modelSections == 0)
        return;
    const FloorPolygonTable *table = GetPackSection((void *)g_world.modelSections, 2);
    for (s32 i = 0; i < table->count; ++i) {
        const Node75 *polygon = table->polygons + i;
        if ((uint32_t)polygon->flags & REGION_VOLUME)
            deadly_top(polygon, low, high);
    }
}

bool Fighter_Ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    float low_units[3], high_units[3];
    for (int k = 0; k < 3; ++k) {
        low_units[k] = low[k] * (f32)FIGHTER_UNITS_PER_METRE;
        high_units[k] = high[k] * (f32)FIGHTER_UNITS_PER_METRE;
    }
    s_triangles = 0;
    const Level *level = Level_InPlay();
    if (level != NULL) {
        arena_ground(level, low_units, high_units);
    } else {
        level_ground(low_units, high_units);
        volume_ground(low_units, high_units);
    }
    *out = (MoTechLevelMesh){s_vertices, s_indices, s_surfaces, s_triangles * 3, s_triangles};
    return s_triangles != 0;
}
