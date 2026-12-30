/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a crowded match tells the choice of a place: who is in play, where one can stand and who sees it. */
#include "PORT/SPAWN_CROWD.H"

#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "qcommon/com_rng.h"
#include "qcommon/com_seat.h"

extern s32 CCollision_SweepPoint(void *actor, CVector3 from, CVector3 to, void *motionSettings);
extern f32 g_difficultyAimHeightOffset;

/** More points than any graph has. */
enum { FLOOR_MOST = 512 };
/** The kinds of a link: one walks along the first, and the others carry a fighter off their ends. */
enum { LINK_WALK = 1, LINK_LIFT = 5, LINK_TELEPORTER = 9 };
/** A start place hangs this far above its floor, and a point lies right on it. A fighter set down on the floor itself
 * falls through it. */
static constexpr float START_LIFT = 51.2f;
/** The flags of a point in water. */
static constexpr u32 POINT_WET = 0x30u;

/** The fighters a returning one finds in play. */
typedef struct Crowd {
    SharedPlayer *players[COM_SEAT_MAX]; /* beside each entry of others */
    SpawnOther others[COM_SEAT_MAX];
    int count;
} Crowd;

bool G_SpawnCrowded(int startCount) {
    return g_gameSettings.local != 0 &&
           SpawnChoice_IsCrowd((int)g_gameSession.menu[0].m_ActiveList.count, startCount);
}

static bool opponents(const SharedPlayer *one, const SharedPlayer *other) {
    return g_gameSettings.counters.teams == 0 || one->record->rank != other->record->rank;
}

/**
 * Lists the places over the points of the navigation graph that one walks to on dry floor. The graph is there before
 * the first fighter is placed and for the whole arena, while the props that a fighter stands on come and go with the
 * sectors.
 *
 * @param out Room for FLOOR_MOST places.
 * @return How many.
 */
static int walk_points(CVector3 *out) {
    bool walked[FLOOR_MOST] = {false}, carried[FLOOR_MOST] = {false};
    const s32 points = g_navigationGraph.m_nNavNodes < FLOOR_MOST ? g_navigationGraph.m_nNavNodes : FLOOR_MOST;
    int count = 0;
    for (s32 i = 0; points > 0 && i < g_navigationGraph.m_nNavLinks; ++i) {
        const NavigationPortal *link = navigationRecord(g_navigationGraph.m_pusNavLinks, i);
        if (link->first >= points || link->second >= points) {
            continue;
        }
        if (link->kind == LINK_WALK) {
            walked[link->first] = walked[link->second] = true;
        }
        if (link->kind == LINK_LIFT || link->kind == LINK_TELEPORTER) {
            carried[link->first] = carried[link->second] = true;
        }
    }
    for (s32 i = 0; i < points; ++i) {
        const NavigationPoint *point = navigationRecord(g_navigationGraph.points, i);
        if (walked[i] && !carried[i] && ((u32)navigation_point_flags(point) & POINT_WET) == 0) {
            out[count] = point->position;
            out[count++].y += START_LIFT;
        }
    }
    return count;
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

static bool seen_by(void *game, int other, CVector3 at) {
    SharedPlayer *watcher = ((Crowd *)game)->players[other];
    return !blocked(watcher, watcher->actor.position0, at);
}

/** Asks for a place. The question holds everything but the places. */
static SpawnPlace draw_at(SpawnQuestion question, const Shared_Placed *starts, int startCount) {
    CVector3 places[SPAWN_STARTS_MOST], floor[FLOOR_MOST];
    for (int i = 0; i < startCount; ++i) {
        places[i] = starts[i].pos;
    }
    question.starts = places;
    question.startCount = startCount;
    question.floor = floor;
    question.floorCount = walk_points(floor);
    return SpawnChoice_Draw(&question, Com_RngSharedAuthority());
}

SpawnPlace G_SpawnReturn(const SharedPlayer *player, const Shared_Placed *starts, int startCount) {
    Crowd crowd = {.count = 0};
    for (SharedPlayer *other = g_transientPlayerList; other != 0 && crowd.count < COM_SEAT_MAX; other = other->next) {
        if (other != player && other->health > 0) {
            crowd.players[crowd.count] = other;
            crowd.others[crowd.count++] = (SpawnOther){other->actor.position0, opponents(player, other)};
        }
    }
    const SpawnQuestion question = {.others = crowd.others, .otherCount = crowd.count, .seen = seen_by, .game = &crowd};
    return draw_at(question, starts, startCount);
}

SpawnPlace G_SpawnStart(const SharedPlayer *player, const Shared_Placed *starts, int startCount, SpawnSeated *seated) {
    SpawnOther others[COM_SEAT_MAX];
    for (int i = 0; i < seated->count; ++i) {
        others[i] = (SpawnOther){seated->places[i], opponents(player, seated->players[i])};
    }
    const SpawnQuestion question = {.others = others, .otherCount = seated->count};
    const SpawnPlace place = draw_at(question, starts, startCount);
    seated->players[seated->count] = player;
    seated->places[seated->count++] = place.at;
    return place;
}
