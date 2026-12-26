/* SPDX-License-Identifier: GPL-3.0-or-later */
/* An impact mark at a position or normal that is not finite is refused and takes nothing from the
 * frame or the pool. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "test_check.h"

#include <math.h>
#include <string.h>
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"

extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern s32 g_particleQuadDisplayListState;

enum { MARKS = 100 };

static RibbonWorld world;

/* A floor through the middle of the box asked for, that looks up. */
static bool floor_ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 corners[4];
    static uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    static uint16_t surfaces[2];
    const float y = 0.5f * (low[1] + high[1]);
    corners[0] = motech_vec3(low[0], y, low[2]);
    corners[1] = motech_vec3(low[0], y, high[2]);
    corners[2] = motech_vec3(high[0], y, high[2]);
    corners[3] = motech_vec3(high[0], y, low[2]);
    *out = (MoTechLevelMesh){corners, indices, surfaces, 4, 2};
    return true;
}

static const float ink[4] = {0.0f, 0.0f, 0.0f, 0.8f};

static void check_refused(CVector3 position, CVector3 normal, const char *description) {
    g_particleQuadDisplayListState = 0;
    Test_Check(!Fx_SpawnImpactMark(&world, position, normal, R_DECAL_BULLET, ink), description);
    Test_Check(g_particleQuadDisplayListState == 0 && world.recordList.count == MARKS,
               "a refused mark uses nothing");
}

int main(void) {
    const CVector3 at = {1.0f, 2.0f, 3.0f};
    const CVector3 up = {0.0f, 1.0f, 0.0f};
    const float bad[] = {NAN, INFINITY, -INFINITY};

    memset(&world, 0, sizeof world);
    Hud_InitializeWorldActorPools(&world);
    R_Decals_Reset(floor_ground);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        check_refused(at, (CVector3){bad[i], 0.0f, 0.0f}, "a normal with a bad x is refused");
        check_refused(at, (CVector3){0.0f, bad[i], 0.0f}, "a normal with a bad y is refused");
        check_refused(at, (CVector3){0.0f, 0.0f, bad[i]}, "a normal with a bad z is refused");
        check_refused((CVector3){bad[i], 0.0f, 0.0f}, up, "a position with a bad x is refused");
        check_refused((CVector3){0.0f, bad[i], 0.0f}, up, "a position with a bad y is refused");
        check_refused((CVector3){0.0f, 0.0f, bad[i]}, up, "a position with a bad z is refused");
    }
    g_particleQuadDisplayListState = 0;
    Test_Check(Fx_SpawnImpactMark(&world, at, up, R_DECAL_BULLET, ink), "a finite mark is still laid");
    return 0;
}
