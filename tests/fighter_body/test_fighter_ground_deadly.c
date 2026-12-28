/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A cartridge level has holes in its props that a deadly volume covers: the real FIGHTER_GROUND.c over the floor polygons
 * of level 3, and a body that falls into such a hole over the real ragdoll world. */
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJB.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "PORT/FIGHTER_BODY.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GETPACKSECTION.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "fighter/fighter_doll.h"
#include "level/level_build.h"
#include "level/level_mesh.h"
#include "motech/status.h"
#include "motech_jolt.h"
#include "test_check.h"

enum { POLYGONS = 4, STEPS = 180 };
static constexpr float TOP = -301.8f / 100.0f; /* metres */

Shared_World g_world;
/* The two triangles of level 3, and after them a volume that does not kill and a deadly floor that is no volume. */
static CollisionBuildVertex s_corners[] = {
    {-593.5f, -2232.3f, 580.6f, -301.8f},  {515.6f, -2232.3f, 592.1f, -301.8f},  {-607.1f, -2232.3f, -251.7f, -301.8f},
    {505.6f, -2232.3f, -251.7f, -301.8f},  {2000.0f, -500.0f, 0.0f, -300.0f},    {2500.0f, -500.0f, 0.0f, -300.0f},
    {2000.0f, -500.0f, 500.0f, -300.0f},
};
static const unsigned s_of[POLYGONS][3] = {{0, 1, 2}, {1, 3, 2}, {4, 5, 6}, {4, 5, 6}};
static const u16 s_surface[POLYGONS] = {0, 0, 1, 0};
static const u16 s_flags[POLYGONS] = {0x4040, 0x4040, 0x4040, 0x4000};
static Shared_Surface s_surfaces[2] = {{.flags = 0x40184040}, {.flags = 0x40180040}};
static _Alignas(FloorPolygonTable) unsigned char s_table[sizeof(FloorPolygonTable) + (POLYGONS - 1) * sizeof(Node75)];

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}
const Level *Level_InPlay(void) {
    return NULL;
}
const LevelMesh *Level_Mesh(const Level *level) {
    return (const LevelMesh *)level;
}
size_t LevelMesh_Query(const LevelMesh *mesh, const float low[3], const float high[3], bool walls, uint32_t *out,
                       size_t capacity) {
    (void)mesh, (void)low, (void)high, (void)walls, (void)out, (void)capacity;
    return 0;
}
const LevelTriangle *LevelMesh_Triangle(const LevelMesh *mesh, uint32_t index) {
    (void)mesh, (void)index;
    return NULL;
}
/* The floor polygons are section 2 of the model pack. No sector is loaded, so no prop is read. */
void *GetPackSection(void *table, s32 index) {
    (void)table;
    Test_Check(index == 2, "the floor polygons are asked for");
    return s_table;
}
const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world, const u16 *modelIndex) {
    (void)world;
    return &s_surfaces[*modelIndex];
}
const struct Pack_Model *Geometry_ModelPack(uint32_t key) {
    (void)key;
    return NULL;
}
uint32_t Geometry_ModelBlockKey(const void *pack) {
    (void)pack;
    return 0;
}
void Graphu64_TransformPoint(void *matrix, void *inputPoint, void *transformedPoint) {
    (void)matrix, (void)inputPoint, (void)transformedPoint;
}

static void lay_level(void) {
    static int pack;
    g_world.modelSections = (void *)&pack;
    FloorPolygonTable *table = (FloorPolygonTable *)s_table;
    table->count = POLYGONS;
    Node75 *polygon = table->polygons;
    for (int i = 0; i < POLYGONS; ++i) {
        polygon[i] = (Node75){.reservedHalf = s_surface[i],
                              .flags = s_flags[i],
                              .prev = &s_corners[s_of[i][0]],
                              .cur = &s_corners[s_of[i][1]],
                              .next = &s_corners[s_of[i][2]]};
    }
}

static void check_ground(void) {
    const float low[3] = {-100, -100, -100}, high[3] = {100, 100, 100};
    MoTechLevelMesh ground;
    Test_Check(Fighter_Ground(low, high, &ground) && ground.triangle_count == 2,
               "the two deadly volumes, and neither the harmless one nor the deadly flat floor");
    for (uint32_t t = 0; t < ground.triangle_count; ++t) {
        const uint32_t *corner = &ground.indices[(size_t)t * 3];
        const MoTechVec3 a = ground.vertices[corner[0]];
        const MoTechVec3 ab = motech_vec3_sub(ground.vertices[corner[1]], a);
        const MoTechVec3 ac = motech_vec3_sub(ground.vertices[corner[2]], a);
        Test_Check(motech_vec3_cross(ab, ac).y > 0.0f, "it faces up");
        Test_Check(fabsf(a.y - TOP) < 0.001f && ab.y == 0.0f && ac.y == 0.0f, "it lies at the top of the volume");
    }
}

/* A part dropped where a corpse of level 3 fell out, x 1.62 z 3.00, comes to rest on the volume. */
static void check_body_stays(void) {
    MoTechJolt *jolt = nullptr;
    Test_Check(motech_jolt_create(&jolt) == MOTECH_OK, "the physics plugin");
    const MoTechPhysicsApi *api = motech_jolt_api(jolt);
    FighterDolls *dolls = nullptr;
    Test_Check(FighterDolls_Create(api, Fighter_Ground, &dolls) == MOTECH_OK, "a world");
    const MoTechCharacterWorld world = FighterDolls_World(dolls);
    MoTechBodyDesc desc = FighterDolls_PartBody();
    desc.position = motech_vec3(1.62f, 1.0f, 3.0f);
    Test_Check(FighterDolls_Near(dolls, desc.position, 1.0f) == MOTECH_OK, "the ground under it");
    MoTechBodyId body = 0;
    Test_Check(api->body_create(world.world, &desc, &body) == MOTECH_OK, "a body");
    for (int s = 0; s < STEPS; ++s) {
        Test_Check(FighterDolls_Step(dolls, 1.0f / 60.0f) == MOTECH_OK, "a step");
    }
    MoTechBodyState state;
    Test_Check(api->body_state(world.world, body, &state) == MOTECH_OK, "its place");
    Test_Check(state.position.y > TOP && state.position.y < TOP + 0.1f, "it lies on the volume and did not fall out");
    Test_Check(api->body_destroy(world.world, body) == MOTECH_OK, "the body goes");
    FighterDolls_Destroy(dolls);
    motech_jolt_destroy(jolt);
}

int main(void) {
    lay_level();
    check_ground();
    check_body_stays();
    return 0;
}
