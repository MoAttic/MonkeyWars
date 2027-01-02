/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The fixture of world.h, with the stubs the real collision units call: the pack loader, the actor
 * sizes and the lists of actors a motion meets. */
#include "world.h"

#include "COLLIDE/COLLIDE.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/COLLISION_PROFILES.H"
#include "COMMON/FLOOR_RESOURCE.H"
#include "COMMON/OBJB.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GETPACKSECTION.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "assets/pack_model.h"
#include "qcommon/com_tritree.h"
#include "test_check.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SECTORS = 2, PROPS = 8, REGIONS = 4, PLATFORMS = 2, SURFACE_DOUBLE_SIDED = 0x4 };

extern void CPlatformCollision_TraceShape(ActorMotion *actor, LevelActor *owner);
extern s32 g_screenImageResourcesEnabled;
extern struct Node75 *g_regionCachedEdgePolygon;
extern struct Node75 *g_regionCachedNormalPolygon;
extern void *g_cachedCeilingCrossProductNode;
extern int g_collisionMovementCount;
extern int g_collisionPeakMovementCount;
extern int g_collisionSweepCount;
extern int g_collisionPeakSweepCount;

typedef struct PropSection {
    int32_t size;
    int32_t count;
    PlacedProp props[PROPS];
} PropSection;

typedef struct PropMesh {
    void *resource;
    Pack_Model model;
    uint32_t key;
    Pack_ModelPart part;
    R_Vertex vertices[4];
    uint16_t indices[6];
} PropMesh;

typedef struct Sector {
    PropSection section;
    void *pack;
    float bounds[4];
} Sector;

BodySize g_body;
/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

static Sector s_sectors[SECTORS];
static WorldSector s_worldSectors[SECTORS];
static PropMesh s_meshes[SECTORS * PROPS];
static int s_meshCount;

static struct {
    int32_t stride;
    int32_t count;
    Node75 polygons[REGIONS];
} s_polygons;
static struct {
    int32_t stride;
    int32_t cellCount;
    FloorCell cells[REGIONS];
} s_grid;
static CollisionBuildVertex s_regionVertices[REGIONS][3];
static _Alignas(8) uint8_t s_surfaces[8 + REGIONS * SCENE_MODEL_RECORD_STRIDE];
static uint8_t s_modelSections;

static Platform s_platforms[PLATFORMS];
static int s_platformCount;

void Digest_Bytes(Run *run, const void *data, size_t size) {
    const uint8_t *bytes = data;

    for (size_t i = 0; i < size; ++i) {
        run->digest = (run->digest ^ bytes[i]) * UINT64_C(1099511628211);
    }
}

void Digest_Int(Run *run, int32_t value) {
    Digest_Bytes(run, &value, sizeof value);
}

void Digest_Float(Run *run, float value) {
    Digest_Bytes(run, &value, sizeof value);
}

void Digest_Vector(Run *run, CVector3 value) {
    Digest_Float(run, value.x);
    Digest_Float(run, value.y);
    Digest_Float(run, value.z);
}

__attribute__((noinline)) void World_ScrubStack(uint8_t poison) {
    /* Called through a volatile pointer, so the fill of an unread buffer stays. */
    static void *(*const volatile fill)(void *, int, size_t) = memset;
    uint8_t area[32 * 1024];

    fill(area, poison, sizeof area);
}

void World_Reset(const Run *run) {
    memset(s_sectors, 0, sizeof s_sectors);
    memset(s_meshes, 0, sizeof s_meshes);
    memset(&s_polygons, 0, sizeof s_polygons);
    memset(&s_grid, 0, sizeof s_grid);
    memset(s_surfaces, 0, sizeof s_surfaces);
    memset(s_platforms, run->poison, sizeof s_platforms);
    s_meshCount = 0;
    s_platformCount = 0;

    for (int i = 0; i < SECTORS; ++i) {
        /* Both sectors span the whole test area: the sweep has to gather from each and order the
         * hits. */
        s_sectors[i].bounds[0] = -2000.0f * run->sx;
        s_sectors[i].bounds[1] = -2000.0f * run->sz;
        s_sectors[i].bounds[2] = 2000.0f * run->sx;
        s_sectors[i].bounds[3] = 2000.0f * run->sz;
        s_sectors[i].pack = &s_sectors[i].section;
        s_worldSectors[i].resource = (void *)&s_sectors[i].pack;
        s_worldSectors[i].bounds = s_sectors[i].bounds;
    }
    g_world.sectors = s_worldSectors;
    g_world.sectorCount = SECTORS;
    g_world.modelSections = &s_modelSections;

    g_screenImageResourcesEnabled = 1;
    /* The region caches are keyed by the polygon's address, and the polygons of the next world
     * reuse it. */
    g_regionCachedEdgePolygon = NULL;
    g_regionCachedNormalPolygon = NULL;
    g_cachedCeilingCrossProductNode = NULL;
    g_collisionMovementCount = 0;
    g_collisionPeakMovementCount = 0;
    g_collisionSweepCount = 0;
    g_collisionPeakSweepCount = 0;
    g_frameElapsedTime = 60.0f / (float)run->hz;

    memset(g_collisionProfiles, run->poison, sizeof g_collisionProfiles);
    memset(&g_currentActorInstance, run->poison, sizeof g_currentActorInstance);
    CCollision_Initialize();
    g_body = (BodySize){20.0f, 25.0f, 100.0f};
    World_ScrubStack(run->poison);
}

void World_AddQuad(const Run *run, int sector, const float corners[4][3], uint32_t flags) {
    Sector *home = &s_sectors[sector];
    PropMesh *mesh = &s_meshes[s_meshCount];
    PlacedProp *prop = &home->section.props[home->section.count];
    static const uint16_t order[6] = {0, 1, 2, 0, 2, 3};
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    Test_Check(home->section.count < PROPS, "the sector has room");
    for (int i = 0; i < 4; ++i) {
        float *position = mesh->vertices[i].position;
        position[0] = corners[i][0] * run->sx;
        position[1] = corners[i][1];
        position[2] = corners[i][2] * run->sz;
        const CVector3 point = {position[0], position[1], position[2]};
        if (i == 0) {
            prop->min = point;
            prop->max = point;
        }
        prop->min.x = point.x < prop->min.x ? point.x : prop->min.x;
        prop->min.y = point.y < prop->min.y ? point.y : prop->min.y;
        prop->min.z = point.z < prop->min.z ? point.z : prop->min.z;
        prop->max.x = point.x > prop->max.x ? point.x : prop->max.x;
        prop->max.y = point.y > prop->max.y ? point.y : prop->max.y;
        prop->max.z = point.z > prop->max.z ? point.z : prop->max.z;
    }
    /* A flat quad still needs a box the sweep can cross. */
    prop->min.x -= 1.0f;
    prop->min.y -= 1.0f;
    prop->min.z -= 1.0f;
    prop->max.x += 1.0f;
    prop->max.y += 1.0f;
    prop->max.z += 1.0f;

    memcpy(mesh->indices, order, sizeof order);
    mesh->part =
        (Pack_ModelPart){.index_count = 6, .flags = flags | (uint32_t)SURFACE_DOUBLE_SIDED};
    mesh->model = (Pack_Model){.vertices = mesh->vertices,
                               .vertex_count = 4,
                               .indices = mesh->indices,
                               .index_count = 6,
                               .parts = &mesh->part,
                               .part_count = 1};
    mesh->key = (uint32_t)s_meshCount;
    mesh->resource = &mesh->key;
    memcpy(prop->matrix, identity, sizeof identity);
    prop->loadedResource = (void *)&mesh->resource;
    ++home->section.count;
    ++s_meshCount;
}

void World_AddFloor(const Run *run, int sector, float minX, float maxX, float y) {
    const float corners[4][3] = {
        {minX, y, -600.0f}, {maxX, y, -600.0f}, {maxX, y, 600.0f}, {minX, y, 600.0f}};

    World_AddQuad(run, sector, corners, 0);
}

void World_AddWall(const Run *run, int sector, float x, float minY, float maxY) {
    const float corners[4][3] = {
        {x, minY, -600.0f}, {x, maxY, -600.0f}, {x, maxY, 600.0f}, {x, minY, 600.0f}};

    World_AddQuad(run, sector, corners, 0);
}

void World_AddCeiling(const Run *run, int sector, float minX, float maxX, float y) {
    const float corners[4][3] = {
        {minX, y, 600.0f}, {maxX, y, 600.0f}, {maxX, y, -600.0f}, {minX, y, -600.0f}};

    World_AddQuad(run, sector, corners, 0);
}

void *World_AddRegion(const Run *run, float x, float z, float size, float floor, float ceiling,
                      int volume, uint32_t surfaceFlags) {
    const int index = s_polygons.count;
    Test_Check(index < REGIONS, "the grid has room");
    Node75 *polygon = &s_polygons.polygons[index];
    CollisionBuildVertex *vertex = s_regionVertices[index];
    FloorCell *cell = &s_grid.cells[index];

    /* The order Region_IsPointInTriangleXZ takes as inside. */
    vertex[0] = (CollisionBuildVertex){x * run->sx, floor, z * run->sz, ceiling};
    vertex[1] = (CollisionBuildVertex){x * run->sx, floor, (z + size) * run->sz, ceiling};
    vertex[2] = (CollisionBuildVertex){(x + size) * run->sx, floor, z * run->sz, ceiling};
    polygon->reservedHalf = (u16)index;
    polygon->flags = volume ? 0x40 : 0;
    polygon->prev = &vertex[0];
    polygon->cur = &vertex[1];
    polygon->next = &vertex[2];
    cell->bounds.minX = vertex[0].x;
    cell->bounds.minZ = vertex[0].z;
    cell->bounds.maxX = vertex[2].x;
    cell->bounds.maxZ = vertex[1].z;
    cell->count = 1;
    Shared_Surface *surface =
        (Shared_Surface *)(s_surfaces + 8 + (size_t)index * SCENE_MODEL_RECORD_STRIDE);
    surface->flags = (s32)surfaceFlags;
    ((uint32_t *)(void *)s_surfaces)[1] = (uint32_t)index + 1u;
    ++s_polygons.count;
    ++s_grid.cellCount;
    return polygon;
}

Platform *World_AddPlatform(const Run *run, int kind, float x, float y, float z) {
    Test_Check(s_platformCount < PLATFORMS, "there is room for a platform");
    Platform *platform = &s_platforms[s_platformCount++];
    LevelActor *actor = &platform->actor;

    memset(&platform->definition, 0, sizeof platform->definition);
    platform->definition.shape.kind = (u16)kind;
    platform->definition.shape.radius = 60.0f * run->sx;
    platform->definition.shape.halfWidth = 120.0f * run->sx;
    platform->definition.shape.halfDepth = 120.0f * run->sz;
    platform->definition.shape.height = 20.0f;
    actor->kind = 3;
    actor->definition = &platform->definition;
    actor->model = NULL;
    actor->position0 = (CVector3){x * run->sx, y, z * run->sz};
    actor->rotation = (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
    actor->yaw = 0.0f;
    actor->motionState = 0;
    actor->behavior.restPitch = 0.0f;
    return platform;
}

void World_InitBody(const Run *run, LevelActor *actor, float x, float y, float z) {
    static ActorDefinitionHeader definition;

    memset(actor, run->poison, sizeof *actor);
    actor->kind = 1;
    actor->definition = &definition;
    actor->model = NULL;
    actor->position0 = (CVector3){x * run->sx, y, z * run->sz};
    actor->position1 = (CVector3){0.0f, 0.0f, 0.0f};
    actor->attached = NULL;
    actor->motionState = 0;
    actor->floorHeight = y;
    actor->floorDirection = (CVector3){0.0f, 1.0f, 0.0f};
    actor->yaw = 0.0f;
    actor->flags = 0;
    actor->behavior.health = 100;
}

/* The surfaces of the test are as long as their count says. */
s32 GetPackSectionSize(s32 *table, s32 index);
s32 GetPackSectionSize(s32 *table, s32 index) {
    (void)table;
    (void)index;
    return INT32_MAX;
}

/* The pack loader. */
void *GetPackSection(void *table, s32 index) {
    if (table == &s_modelSections) {
        if (index == 0) {
            return s_surfaces;
        }
        return index == 2 ? (void *)&s_polygons : (void *)&s_grid;
    }
    return table;
}

uint32_t Geometry_ModelBlockKey(const void *pack) {
    return *(const uint32_t *)pack;
}

/* The registry makes the trees when it loads a model. A mesh here is one part of two triangles, which is one box. */
const Geometry_Solid *Geometry_ModelSolid(uint32_t key) {
    static Com_TriTree tree;
    static Geometry_Solid solid;
    const Pack_Model *model = &s_meshes[key].model;
    Com_TriTreeFree(&tree);
    const Com_TriMesh mesh = {.positions = model->vertices->position, .stride = sizeof *model->vertices,
                              .indices = model->indices, .triangles = model->index_count / 3};
    Test_Check(Com_TriTreeBuild(&tree, &mesh), "memory for the tree of a mesh");
    solid = (Geometry_Solid){.model = model, .trees = &tree};
    Com_TriTreeReach(solid.reach, &tree);
    return &solid;
}

s32 Barrel_GetImpactSlot(void *element) {
    (void)element;
    return 0;
}

/* The actor sizes. */
f32 InstHdr_GetActorReach(void *actor) {
    (void)actor;
    return g_body.reach;
}

f32 Gobjinst_GetActorRadius(LevelActor *actor) {
    (void)actor;
    return g_body.radius;
}

f32 Gobjinst_GetActorHeight(void *actor) {
    (void)actor;
    return g_body.height;
}

f32 InstHdr_GetActorBaseOffset(void *actor) {
    /* A player keeps its position at its feet: the pose gives it no base offset. */
    (void)actor;
    return 0.0f;
}

/* The actors a motion meets: the platforms of the test, as the instance collision hands them over.
 */
void CInstanceCollision_TraceInteractiveActors(ActorMotion *motion) {
    for (int i = 0; i < s_platformCount; ++i) {
        CPlatformCollision_TraceShape(motion, &s_platforms[i].actor);
    }
}

void InstCol_ProcessEntityContacts(ActorMotion *motion) {
    (void)motion;
}

/* The world of the test is no pack arena, so it has no mesh. */
void Level_TraceMesh(ActorMotion *ray) {
    (void)ray;
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list arguments;

    va_start(arguments, format);
    (void)vfprintf(stderr, format, arguments);
    va_end(arguments);
    (void)fputc('\n', stderr);
    exit(1);
}
