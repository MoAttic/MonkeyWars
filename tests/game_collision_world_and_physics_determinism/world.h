/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world of the collision determinism tests: mesh props in two sectors, a floor region grid,
 * platforms and one body. */
#ifndef TESTS_COLLISION_DETERMINISM_WORLD_H
#define TESTS_COLLISION_DETERMINISM_WORLD_H

#include "ANIM/RAY180.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"

#include <stddef.h>
#include <stdint.h>

/* One run of a scenario: the byte that fills fresh memory, the world scale and the tick rate, and
 * what came out. */
typedef struct Run {
    uint8_t poison;
    float sx;
    float sz;
    int hz;
    uint64_t digest;
} Run;

/* A platform actor and its definition as the pack lays it out: the shape starts at byte 0x14. */
typedef struct PlatformDefinition {
    uint8_t header[0x14];
    CollisionShapeDefinition shape;
} PlatformDefinition;

typedef struct Platform {
    LevelActor actor;
    PlatformDefinition definition;
} Platform;

/* The sizes of the one moving body, served to the game by the actor size stubs. */
typedef struct BodySize {
    float reach;
    float radius;
    float height;
} BodySize;

extern BodySize g_body;

void Digest_Bytes(Run *run, const void *data, size_t size);
void Digest_Int(Run *run, int32_t value);
void Digest_Float(Run *run, float value);
void Digest_Vector(Run *run, CVector3 value);

/* Fills the stack below the caller, so a read of an unset local differs between the two poisons. */
void World_ScrubStack(uint8_t poison);
/* Drops every prop, floor polygon, platform, counter and cache, and refills the collision profiles
 * over poison. */
void World_Reset(const Run *run);
/* Adds a flat quad mesh prop. The corners are in unscaled units and go around the quad. */
void World_AddQuad(const Run *run, int sector, const float corners[4][3], uint32_t flags);
/* A floor, a wall that faces -x, and a ceiling, each in unscaled units. */
void World_AddFloor(const Run *run, int sector, float minX, float maxX, float y);
void World_AddWall(const Run *run, int sector, float x, float minY, float maxY);
void World_AddCeiling(const Run *run, int sector, float minX, float maxX, float y);
/* Adds one floor region triangle in its own grid cell. Returns its polygon. */
void *World_AddRegion(const Run *run, float x, float z, float size, float floor, float ceiling,
                      int volume, uint32_t surfaceFlags);
/* Puts a platform in the world, where the movement of the body meets it. Kind 1 is a cylinder, 2 is
 * a box. */
Platform *World_AddPlatform(const Run *run, int kind, float x, float y, float z);
/* A walking body at the given unscaled point. */
void World_InitBody(const Run *run, LevelActor *actor, float x, float y, float z);

#endif
