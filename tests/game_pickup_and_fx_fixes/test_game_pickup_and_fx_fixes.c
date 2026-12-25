/* SPDX-License-Identifier: GPL-3.0-or-later */
/* An impact mark at a position or normal that is not finite is refused and takes nothing from the
 * frame or the pool. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern void Hud_InitializeWorldActorPools(RibbonWorld *world);
extern struct Particle *Fx_SpawnImpactMark(RibbonWorld *world, CVector3 position, CVector3 normal,
                                           s32 surface, void *owner);
extern s32 g_particleQuadDisplayListState;

enum { MARKS = 100 };

static RibbonWorld world;

static void check_refused(CVector3 position, CVector3 normal, const char *description) {
    g_particleQuadDisplayListState = 0;
    Test_Check(Fx_SpawnImpactMark(&world, position, normal, 0, 0) == 0, description);
    Test_Check(g_particleQuadDisplayListState == 0 && world.recordList.count == MARKS,
               "a refused mark uses nothing");
}

int main(void) {
    const CVector3 at = {1.0f, 2.0f, 3.0f};
    const CVector3 up = {0.0f, 1.0f, 0.0f};
    const float bad[] = {NAN, INFINITY, -INFINITY};

    memset(&world, 0, sizeof world);
    Hud_InitializeWorldActorPools(&world);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        check_refused(at, (CVector3){bad[i], 0.0f, 0.0f}, "a normal with a bad x is refused");
        check_refused(at, (CVector3){0.0f, bad[i], 0.0f}, "a normal with a bad y is refused");
        check_refused(at, (CVector3){0.0f, 0.0f, bad[i]}, "a normal with a bad z is refused");
        check_refused((CVector3){bad[i], 0.0f, 0.0f}, up, "a position with a bad x is refused");
        check_refused((CVector3){0.0f, bad[i], 0.0f}, up, "a position with a bad y is refused");
        check_refused((CVector3){0.0f, 0.0f, bad[i]}, up, "a position with a bad z is refused");
    }
    g_particleQuadDisplayListState = 0;
    Test_Check(Fx_SpawnImpactMark(&world, at, up, 0, 0) != 0, "a finite mark is still laid");
    return 0;
}
