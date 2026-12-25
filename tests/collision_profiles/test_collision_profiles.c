/* SPDX-License-Identifier: GPL-3.0-or-later */
/* CCollision_Initialize runs the real setup table over the real collision records. Each of its 35 rows fills one whole
 * record of its own: no two rows share a byte and no row writes past the profiles. */
#include "COLLIDE/COLLIDE.H"
#include "COMMON/COLLISION_PROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "test_check.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { ROWS = 35, UNSET = 0xA5 };

extern CCollisionSetup_t g_collisionSetupTable[];

static bool holds_row(const CCollisionInfo2_t *info, const CCollisionSetup_t *row)
{
    return info->dwFlags == row->m_dwFlags && info->InstanceBehavior == row->m_InstanceBehavior &&
           info->WallBehavior == row->m_WallBehavior && info->GroundBehavior == row->m_GroundBehavior &&
           info->GravityAcceleration == row->m_GravityAcceleration &&
           info->BounceReturnEnergy == row->m_BounceReturnEnergy && info->GroundFriction == row->m_GroundFriction &&
           info->AirFriction == row->m_AirFriction && info->WaterFriction == row->m_WaterFriction;
}

int main(void)
{
    bool filled[COLLISION_PROFILE_COUNT] = {false};
    int rows = 0;

    memset(g_collisionProfiles, UNSET, sizeof g_collisionProfiles);
    CCollision_Initialize();
    Test_Check(g_collisionCurrentActor == &g_currentActorInstance && g_currentActorInstance.matrixIndex == -1,
               "the setup resets the collision result");

    for (const CCollisionSetup_t *row = g_collisionSetupTable; row->m_pCollInfo != NULL; ++row) {
        const uintptr_t start = (uintptr_t)row->m_pCollInfo;
        const uintptr_t profiles = (uintptr_t)g_collisionProfiles;

        Test_Check(holds_row(row->m_pCollInfo, row), "the record holds its own row after every row is applied");
        for (const CCollisionSetup_t *other = g_collisionSetupTable; other != row; ++other) {
            const uintptr_t before = (uintptr_t)other->m_pCollInfo;
            const uintptr_t apart = start > before ? start - before : before - start;
            Test_Check(apart >= sizeof(CCollisionInfo2_t), "no two rows share a byte");
        }
        if (start >= profiles && start < profiles + sizeof g_collisionProfiles) {
            const size_t offset = start - profiles;
            Test_Check(offset % sizeof(CCollisionInfo2_t) == 0, "the row names a whole profile");
            filled[offset / sizeof(CCollisionInfo2_t)] = true;
        }
        ++rows;
    }
    Test_Check(rows == ROWS, "the table has the 35 rows of the game");
    for (int i = 0; i < COLLISION_PROFILE_COUNT; ++i) {
        Test_Check(filled[i], "every profile has a row");
    }

    /* The last profile is the one whose last word fell past the storage. */
    const CCollisionInfo2_t *fly = &g_collisionProfiles[COLLISION_PROFILE_FLY];
    Test_Check(fly->dwFlags == 16 && fly->GroundFriction == 0.7f && fly->WaterFriction == 0.0f, "the fly profile is whole");
    Test_Check(g_collisionProfiles[COLLISION_PROFILE_GROUND].GravityAcceleration < -2303.0f, "a walking player falls");
    Test_Check(g_collisionProfiles[COLLISION_PROFILE_SWIM].GravityAcceleration == 0.0f, "a swimming player does not fall");

    /* A second setup over records left in any state gives the same profiles. */
    static CCollisionInfo2_t first[COLLISION_PROFILE_COUNT];
    memcpy(first, g_collisionProfiles, sizeof first);
    memset(g_collisionProfiles, 0xFF, sizeof g_collisionProfiles);
    CCollision_Initialize();
    for (const CCollisionSetup_t *row = g_collisionSetupTable; row->m_pCollInfo != NULL; ++row)
        Test_Check(holds_row(row->m_pCollInfo, row), "a second setup fills every row again");
    Test_Check(g_collisionProfiles[COLLISION_PROFILE_FLY].dwFlags == first[COLLISION_PROFILE_FLY].dwFlags &&
                   g_collisionCurrentActor == &g_currentActorInstance,
               "and leaves the result in place");
    return 0;
}
