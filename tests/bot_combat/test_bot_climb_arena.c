/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The trace of a pack arena: an upright face of a climb surface is a wall to climb, as a climb part
 * of a cartridge level is. Its floor stays a floor, a plain surface stays a plain wall, and nobody
 * climbs in water. The solid mesh is real. */
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "TYPES.H"
#include "level/level_build.h"
#include "level/level_mesh.h"
#include "test_check.h"

#include <stdlib.h>
#include <string.h>

extern void Level_TraceMesh(ActorMotion *ray);

enum { FLOOR = 1, PLAIN_WALL = 3, CLIMB_WALL = 4, IN_WATER = 0x1000, SPHERES = 3 };

f32 g_collisionDownwardNormalThreshold = 0.7f, g_collisionUpwardNormalThreshold = 0.7f;

static LevelMesh *s_mesh;
static int s_met[8], s_count; /* the kind of each face that the sweep was tested against */

const Level *Level_InPlay(void) {
    return (const Level *)&s_mesh;
}
const LevelMesh *Level_Mesh(const Level *level) {
    (void)level;
    return s_mesh;
}
_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "bot_climb_arena: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}
static void meet(const SurfaceHit *face) {
    if (s_count < (int)(sizeof s_met / sizeof s_met[0]))
        s_met[s_count++] = face->type;
}
s32 CCollision_TestSegmentPolygon(ActorMotion *ray, SurfaceHit *polygon, s32 keep) {
    (void)ray, (void)keep;
    meet(polygon);
    return 0;
}
s32 CCollision_TestOffsetPolygon(ActorMotion *ray, CVector3 *offset, f32 radius,
                                 SurfaceHit *polygon, s32 keep) {
    (void)ray, (void)offset, (void)radius, (void)keep;
    meet(polygon);
    return 0;
}

/* Metres: an upright face in the plane z = 0 that looks along +z, and a floor before it. */
static float s_verts[][3] = {{-1, 0, 0}, {1, 0, 0}, {1, 4, 0}, {-1, 0, 2}, {1, 0, 2}};
static uint32_t s_tris[][3] = {{0, 1, 2}, {0, 3, 4}};

/** Moves a body into the arena and down, and gives the kind of face at a place of the list, or 0
 * past its end. */
static int kind(int at, bool climb, u32 motion_flags, f32 radius) {
    static CCollisionInfo2_t settings = {.WallBehavior = 1, .GroundBehavior = 1};
    uint16_t surface[2] = {0, 0};
    Pack_Surface surfaces[1] = {{.solid = true, .climb = climb}};
    const Pack_ArenaFile file = {
        .surfaces = surfaces,
        .surface_count = 1,
        .solid = {
            .verts = s_verts, .vert_count = 5, .tris = s_tris, .surface = surface, .tri_count = 2}};
    ActorMotion ray;
    Test_Check(LevelMesh_Create(&file, &s_mesh) == MOTECH_OK, "the mesh");
    memset(&ray, 0, sizeof ray);
    ray.motionSettings = &settings;
    ray.flags = motion_flags;
    ray.sweepExtentFirst = ray.radius = radius;
    ray.height = radius * (f32)(SPHERES - 1) + 1.0f; /* so many spheres stand in the body */
    ray.velocity = (CVector3){0.0f, -10.0f, -40.0f};
    ray.boundsMin = (CVector3){-10.0f, -20.0f, -20.0f};
    ray.boundsMax = (CVector3){10.0f, 100.0f, 60.0f};
    s_count = 0;
    memset(s_met, 0, sizeof s_met);
    Level_TraceMesh(&ray);
    LevelMesh_Destroy(s_mesh);
    s_mesh = nullptr;
    return at < s_count ? s_met[at] : 0;
}

int main(void) {
    Test_Check(kind(0, false, 0, 0.0f) == PLAIN_WALL, "a plain surface is a plain wall");
    Test_Check(kind(0, true, 0, 0.0f) == CLIMB_WALL, "a climb surface is a wall to climb");
    Test_Check(kind(1, true, 0, 0.0f) == FLOOR, "and its floor is a floor");
    Test_Check(kind(0, true, IN_WATER, 0.0f) == PLAIN_WALL, "a body in water does not climb");
    for (int sphere = 0; sphere < SPHERES; ++sphere)
        Test_Check(kind(sphere, true, 0, 40.0f) == CLIMB_WALL,
                   "a ladder meets every sphere of a body, as a wall does");
    puts("bot_climb_arena: ok");
    return 0;
}
