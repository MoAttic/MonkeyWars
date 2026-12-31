/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the suites of the matches of two players share: the stand ins for the screens, the sound and the wound of a hit, the
 * pool of fighters that a stage start seats, and one lethal hit through the real damage unit. One suite includes it once.
 */
#ifndef TRIAL_STAGE_H
#define TRIAL_STAGE_H

#include <stdlib.h>
#include <string.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "RENDER/SHARED_REACTIONINTERACTION.H"
#include "TYPES.H"
#include "motech/status.h"
#include "test_check.h"

extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor, struct Dest *behavior, struct CDamageInfo_t *damageInfo);

enum { PLAYER_ACTOR = 0x300000 };
/** Where the seats stand in the pool: the two players first, then the opponents. */
enum { FIRST = 0, SECOND = 1, FOE = 2 };

static SharedPlayer s_players[COM_SEAT_MAX];
static AiController s_brains[COM_SEAT_MAX];
static NavigationSearchNode s_node;
static CPlayerPool *const s_pool = &g_gameSession.menu[0];

int UI_ScreenOpen(int owner) {
    (void)owner;
    return MOTECH_OK;
}
int UI_ScreenClose(int owner) {
    (void)owner;
    return MOTECH_OK;
}
void G_FrontendRequestClose(void) {
}
void Frontend_RequestScreenMode(s32 value) {
    (void)value;
}
int G_MusicArena(uint32_t track) {
    (void)track;
    return MOTECH_OK;
}
uint32_t G_PackArenaTrack(int32_t level, uint32_t draw) {
    (void)level;
    (void)draw;
    return 0;
}
void PackArms_Reset(void) {
}
s32 Random_GetStageTransitionResource(void) {
    return 0;
}
void Match_StartMatchTransition(GameSession *session, s32 key) {
    (void)session;
    (void)key;
}
s32 Graphu64_NextRandom(void) {
    return 5;
}
s32 Graphu64_NextEventRandom(void) {
    return 0;
}
s32 Cinema_IsSequenceActive(void) {
    return 0;
}
int Cinema_IsSequenceInWindow(void) {
    return 0;
}
void Control_SetControllerMode(s32 mode) {
    (void)mode;
}
s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state) {
    (void)player;
    (void)body;
    return state;
}
const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world, const u16 *modelIndex) {
    (void)world;
    (void)modelIndex;
    return NULL;
}
void Playerai_ApplyStun(struct SharedPlayer *player, f32 amount) {
    (void)player;
    (void)amount;
}
s32 Player_GetMaxHealth(void *player) {
    (void)player;
    return 0;
}
void Playerai_CreditDamageSource(void *player, void *packet) {
    (void)player;
    (void)packet;
}
/** Every hit of the test kills. */
void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags, s32 kind) {
    (void)attacker;
    (void)amount;
    (void)damageFlags;
    (void)kind;
    ((SharedPlayer *)player)->health = 0;
}
int Playerai_IsPlayerInactive(void *player) {
    (void)player;
    return 1;
}
void *Portal_FindSearchNode(void *graph, s32 current) {
    (void)graph;
    (void)current;
    return &s_node;
}
void Particle_RetireOwnedActors(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}
void Particle_ReleaseOwnerListOneEffects(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}

/** Puts a fighter of the match in the pool, as the start of the round does. */
static void pool_add(Shared_PlayerSettingsRecord *record) {
    const int at = s_pool->count++;
    if (at >= COM_SEAT_MAX) abort(); /* the stage has a place for every fighter */
    SharedPlayer *player = &s_players[at];
    *player = (SharedPlayer){.record = record, .playerIndex = at, .controlKind = 1, .health = 1};
    player->computerControlled = record->locked;
    player->aiController = &s_brains[at];
    player->actor.behavior.animation = player;
    player->actor.kind = 1;
    player->actor.flags = PLAYER_ACTOR;
    if (at > 0) {
        s_players[at - 1].next = player;
    }
}

/** Seats every fighter of the started match in the pool, in the order of the settings. */
static void pool_fill(void) {
    memset(s_brains, 0, sizeof s_brains);
    memset(s_pool, 0, sizeof *s_pool);
    s_pool->m_Players = s_players;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        if (g_gameSettings.playerSettings[i].enabled == 1) {
            pool_add(&g_gameSettings.playerSettings[i]);
        }
    }
    s_pool->m_ActiveList.head = &s_players[0];
    s_pool->m_ActiveList.tail = &s_players[s_pool->count - 1];
    s_pool->m_ActiveList.count = s_pool->count;
}

/** One lethal hit. A victim that is the killer hits itself. The victim is then ready to fall again. */
static void kill(int killer, int victim) {
    s_players[victim].health = 1;
    s_players[victim].record->counted = 0;
    struct Shared_ReactionInteraction packet = {.sourceObject = &s_players[killer].actor, .damage = 1};
    Playerai_ApplyDamagePacket(&s_players[victim].actor, NULL, (struct CDamageInfo_t *)&packet);
    s_players[victim].health = 1;
}

#endif
