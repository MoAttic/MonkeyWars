/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a crowded match tells the choice of a place: who is in play, where the floor is and what stands in the way. */
#include "PORT/SPAWN_SPACING.H"

#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "qcommon/com_seat.h"

extern s32 CCollision_SweepPoint(void *actor, CVector3 from, CVector3 to, void *motionSettings);
extern void *Scene_FindFloorPolygon(Shared_World *world, CVector3 *pos);
extern f32 Region_GetPolygonHeight(Node75 *node, f32 x, f32 z);
extern f32 g_difficultyAimHeightOffset;

typedef struct Crowd {
    SharedPlayer *player;               /* the one that comes back */
    SharedPlayer *others[COM_SEAT_MAX]; /* beside each entry of fighters */
    SpawnFighter fighters[COM_SEAT_MAX];
    int count;
} Crowd;

bool G_SpawnCrowded(void) {
    return g_gameSettings.local != 0 && g_gameSession.menu[0].count > SPAWN_CROWD_FIGHTERS;
}

static bool opponents(const SharedPlayer *one, const SharedPlayer *other) {
    return g_gameSettings.counters.teams == 0 || one->record->rank != other->record->rank;
}

static bool floor_under(void *context, const CVector3 *at, float *height) {
    CVector3 from = *at;
    void *polygon = Scene_FindFloorPolygon(&g_world, &from);
    (void)context;
    if (polygon == 0) {
        return false;
    }
    *height = Region_GetPolygonHeight(polygon, at->x, at->z);
    return true;
}

/** Whether the level itself stops the line between two places at eye height. A fighter in the way does not. */
static bool blocked(SharedPlayer *sweeper, CVector3 from, CVector3 to) {
    from.y += g_difficultyAimHeightOffset;
    to.y += g_difficultyAimHeightOffset;
    if (CCollision_SweepPoint(sweeper, from, to, &g_particleCollisionProbeResult) == 0) {
        return false;
    }
    for (const SharedPlayer *player = g_transientPlayerList; player != 0; player = player->next) {
        if (g_collisionCurrentActor->actor == (const void *)player) {
            return false;
        }
    }
    return true;
}

static bool seen_by(void *context, int fighter, const CVector3 *at) {
    Crowd *crowd = context;
    SharedPlayer *watcher = crowd->others[fighter];
    return !blocked(watcher, watcher->actor.position0, *at);
}

static bool walled_off(void *context, const CVector3 *from, const CVector3 *to) {
    Crowd *crowd = context;
    CVector3 start = *from;
    /* A sweep starts on the floor of its actor. The caller stands the player on its place afterwards. */
    crowd->player->actor.model = Scene_FindFloorPolygon(&g_world, &start);
    return blocked(crowd->player, *from, *to);
}

SpawnSpot G_SpawnRespawnSpot(SharedPlayer *player, const CVector3 *starts, int startCount) {
    Crowd crowd = {.player = player};
    for (SharedPlayer *other = g_transientPlayerList; other != 0 && crowd.count < COM_SEAT_MAX; other = other->next) {
        if (other == player || other->health <= 0) {
            continue;
        }
        crowd.others[crowd.count] = other;
        crowd.fighters[crowd.count++] = (SpawnFighter){other->actor.position0, opponents(player, other)};
    }
    const SpawnArena arena = {floor_under, seen_by, walled_off, &crowd};
    return SpawnSpacing_Choose(starts, startCount, crowd.fighters, crowd.count, &arena);
}

SpawnSpot G_SpawnStartSpot(const SharedPlayer *player, const CVector3 *starts, int startCount,
                           const SharedPlayer *const *placed, const CVector3 *places, int placedCount) {
    SpawnFighter fighters[COM_SEAT_MAX];
    int count = 0;
    for (; count < placedCount && count < COM_SEAT_MAX; ++count) {
        fighters[count] = (SpawnFighter){places[count], opponents(player, placed[count])};
    }
    const SpawnArena arena = {floor_under, 0, 0, 0};
    return SpawnSpacing_Choose(starts, startCount, fighters, count, &arena);
}
