/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One sweep meets every prop and every actor on its way, however many stand there. The nearest stands last in the list, so a sweep
 * that stopped to gather after some number of them would pass it. */
#include <stdio.h>
#include <string.h>

#include "ANIM/CPLANE_RESETCONTACT.H"
#include "ANIM/RAY180.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "assets/pack_model.h"
#include "RENDER/GEOMETRY_MODEL.H"
#include "game/g_world.h"
#include "test_check.h"

#define WRAPS(symbol) __asm__("__wrap_" #symbol)

extern Shared_World g_world;
extern void CPolyCollision_TraceWorldElements(ActorMotion *ray);
extern void InstCol_ProcessEntityContacts(ActorMotion *self);
extern void CPlane_ResetContact(ActorMotion *motion);

enum { PROPS = 1500, ACTORS = 1500, FAR = 100000 };

static struct {
    s32 size, count;
    PlacedProp props[PROPS];
} s_section;
static void *s_pack = &s_section;
static float s_bounds[4] = {-FAR, -FAR, FAR, FAR};
static uint32_t s_key;
static void *s_block = &s_key;
static LevelActor s_actors[ACTORS];

/* A wall across the way, in the plane x = 0. */
static R_Vertex s_vertices[3] = {{.position = {0.0f, -500.0f, -500.0f}}, {.position = {0.0f, 500.0f, -500.0f}}, {.position = {0.0f, 0.0f, 500.0f}}};
static uint16_t s_indices[3] = {0, 1, 2};
static Pack_ModelPart s_part = {.index_count = 3, .flags = 4};
static const Pack_Model s_model = {.vertices = s_vertices, .vertex_count = 3, .indices = s_indices, .index_count = 3, .parts = &s_part,
                                   .part_count = 1};

uint32_t block_key(const void *pack) WRAPS(Geometry_ModelBlockKey);
uint32_t block_key(const void *pack) {
    return (void)pack, 0;
}
const Geometry_Solid *model_solid(uint32_t key) WRAPS(Geometry_ModelSolid);
const Geometry_Solid *model_solid(uint32_t key) {
    static Geometry_Solid solid;
    if (solid.trees == nullptr) {
        solid = Geometry_SolidMake(&s_model);
    }
    return (void)key, &solid;
}
void *pack_section(void *table, s32 index) WRAPS(GetPackSection);
void *pack_section(void *table, s32 index) {
    return (void)index, table;
}
s32 impact_slot(void *element) WRAPS(Barrel_GetImpactSlot);
s32 impact_slot(void *element) {
    return (void)element, 0;
}
void *no_shape(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *spare, u32 direct)
    WRAPS(Cache_RequestResource);
void *no_shape(s32 unused, u32 key, u32 source, u32 size, u32 mode, uintptr_t owner, void *tag, const char *spare, u32 direct) {
    (void)unused, (void)key, (void)source, (void)size, (void)mode, (void)owner, (void)tag, (void)spare, (void)direct;
    return nullptr; /* the actor then takes its own box */
}
int plain_actor(LevelActor *source) WRAPS(InstHdr_UsesDefaultDefinitionHandling);
int plain_actor(LevelActor *source) {
    return (void)source, 1;
}

static ActorMotion start_sweep(LevelActor *owner) {
    static CCollisionInfo2_t settings = {.InstanceBehavior = 1, .WallBehavior = 1, .GroundBehavior = 1, .dwFlags = 0x10000};
    ActorMotion motion;
    memset(&motion, 0, sizeof motion);
    CPlane_ResetContact(&motion);
    motion.actor = owner;
    motion.motionSettings = &settings;
    motion.end.x = motion.velocity.x = motion.distance = 50000.0f;
    motion.boundsMax.x = motion.horizontalBounds[2] = motion.end.x;
    /* A box without a depth meets no sweep, so the way has a little. */
    motion.boundsMin.y = motion.boundsMin.z = motion.horizontalBounds[1] = -1.0f;
    motion.boundsMax.y = motion.boundsMax.z = motion.horizontalBounds[3] = 1.0f;
    return motion;
}

/* Where thing number i of a crowd stands: the last one nearest. */
static float place_of(int i, int count) {
    return (float)(count - i) * 20.0f + 100.0f;
}

static void check_props(void) {
    static WorldSector sector = {.resource = (void *)&s_pack, .bounds = s_bounds};
    for (int i = 0; i < PROPS; ++i) {
        PlacedProp *const prop = &s_section.props[i];
        const float x = place_of(i, PROPS);
        const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, 0, 0, 1};
        memcpy(prop->matrix, matrix, sizeof matrix);
        prop->loadedResource = (void *)&s_block;
        prop->min = (CVector3){x - 1.0f, -500.0f, -500.0f};
        prop->max = (CVector3){x + 1.0f, 500.0f, 500.0f};
    }
    s_section.count = PROPS;
    g_world.sectors = &sector;
    g_world.sectorCount = 1;
    ActorMotion motion = start_sweep(nullptr);
    CPolyCollision_TraceWorldElements(&motion);
    Test_Check(motion.collisionState != 0, "the sweep meets a wall of the crowd");
    Test_Check(motion.hitActor == (const void *)&s_section.props[PROPS - 1], "the sweep stops at the nearest wall, the last of the list");
}

static void check_actors(void) {
    static s32 definition[8] = {1};
    static LevelActor owner;
    for (int i = 0; i < ACTORS; ++i) {
        const float x = place_of(i, ACTORS);
        s_actors[i].definition = (void *)definition;
        s_actors[i].bounds = (Box){.min = {x - 5.0f, -50.0f, -50.0f}, .max = {x + 5.0f, 50.0f, 50.0f}};
        G_WorldAddMover(&g_world, &s_actors[i]);
    }
    g_gameSettings.local = 1;
    ActorMotion motion = start_sweep(&owner);
    InstCol_ProcessEntityContacts(&motion);
    Test_Check(motion.collisionState != 0, "the sweep meets an actor of the crowd");
    Test_Check(motion.hitActor == &s_actors[ACTORS - 1], "the sweep stops at the nearest actor, the last of the list");
}

int main(void) {
    check_props();
    check_actors();
    puts("collision_crowd: ok");
    return 0;
}
