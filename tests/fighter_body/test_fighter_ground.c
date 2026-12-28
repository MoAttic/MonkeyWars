/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ground of a ragdoll comes in the metres of a pack character: the real FIGHTER_GROUND.c over one arena triangle. */
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/WORLD.H"
#include "PORT/FIGHTER_BODY.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "RENDER/GETPACKSECTION.H"
#include "level/level_build.h"
#include "level/level_mesh.h"
#include "test_check.h"

Shared_World g_world;
static float s_low[3], s_high[3];
static bool s_walls;
static const LevelTriangle s_triangle = {.v = {{0, 0, 0}, {184.32f, 0, 0}, {0, 184.32f, 0}}};

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}
const Level *Level_InPlay(void) {
    return (const Level *)&s_triangle;
}
const LevelMesh *Level_Mesh(const Level *level) {
    return (const LevelMesh *)level;
}
size_t LevelMesh_Query(const LevelMesh *mesh, const float low[3], const float high[3], bool walls, uint32_t *out,
                       size_t capacity) {
    (void)mesh, (void)capacity;
    s_walls = walls;
    memcpy(s_low, low, sizeof s_low);
    memcpy(s_high, high, sizeof s_high);
    out[0] = 0;
    return 1;
}
const LevelTriangle *LevelMesh_Triangle(const LevelMesh *mesh, uint32_t index) {
    (void)mesh, (void)index;
    return &s_triangle;
}
/* A cartridge level is not in play, so its props are never read. */
void *GetPackSection(void *table, s32 index) {
    (void)table, (void)index;
    return NULL;
}
const void *Scene_GetModelRecordByIndexPointer(const void *world, const u16 *modelIndex) {
    (void)world, (void)modelIndex;
    return NULL;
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

int main(void) {
    const float low[3] = {-1, -2, -3}, high[3] = {1, 2, 3};
    MoTechLevelMesh ground;
    Test_Check(Fighter_Ground(low, high, &ground) && ground.triangle_count == 1, "the arena triangle lies in the box");
    Test_Check(s_walls, "the walls of the open edges hold a body as they hold a fighter");
    Test_Check(s_low[0] == -100 && s_low[2] == -300 && s_high[1] == 200, "the box is asked for in world units");
    Test_Check(fabsf(ground.vertices[1].x - 1.8432f) < 0.0001f && fabsf(ground.vertices[2].y - 1.8432f) < 0.0001f,
               "184.32 units of ground are 1.8432 metres of a pack character");
    return 0;
}
