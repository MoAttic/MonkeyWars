/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Playerai_HandlePlayerDeath: what a death releases, drops and revives in each mode, and the state
 * it hands the player. */
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RESULTS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "SYSTEM/LIST.H"
#include "trace.h"

#include <stddef.h>

void Playerai_HandlePlayerDeath(struct SharedPlayer *player, void *attacker, s32 damageFlags,
                                s32 state);

enum {
    CALL_PROFILE_MODE = 1,
    CALL_STATE,
    CALL_ACTOR_LINKS,
    CALL_OBJECT_LINKS,
    CALL_RELEASE_HANDLES,
    CALL_RESET_TIMERS,
    CALL_RELEASE_EFFECTS,
    CALL_RESET_FOR_ROUND,
    CALL_PLACE_AT_SPAWN,
    CALL_PLACE_FOR_ROUND,
    CALL_ACTOR_STATE,
    CALL_SOUND_AT,
    CALL_SOUND_FLAT,
    CALL_SPAWN_PICKUP,
    CALL_RECYCLE,
    CALL_LEVEL_BIT,
    CALL_MODEL_ID,
    CALL_PARTICLES,
    CALL_CAMERA_MESSAGE,
    CALL_SCALED_MESSAGE,
};
enum { SEATS = 4, VICTIM = 0, ENEMY = 1, MATE = 2, CHILD = 3, CHARACTER_TALSET = 14 };
enum { KILL_SELF, KILL_ENEMY, KILL_MATE };
enum { AMMO_ROUNDS = 40 };

GameSession g_gameSession;
struct Shared_Game g_gameSettings;
Shared_World g_world;
CNavData g_navigationGraph;
LevelActor *g_fragTagObjectiveActor;
PickupBundleRow g_pickupAmmoDefinitions[PICKUP_BUNDLE_COUNT];
s32 g_playerSpecialModelIds[3] = {1121, 1122, 1123};
const Shared_HeightBonuses g_playerDeathHeightOffsets = {10.24f, 81.92f};
const f32 g_playerDeathMotionCenter = 512.0f;
const f32 g_playerDeathMovingSpeed = 5.12f;
void *g_gameplayResetMessage;
void *g_pickupEffectClearedText;

static SharedPlayer g_players[SEATS];
static Shared_PlayerSettingsRecord g_records[SEATS];
static ControllerProfile g_profile;
static struct Shared_ModelView g_definitions[SEATS];
static struct EffectSlot g_oldPickup;
static struct EffectSlot g_newPickup;
static LevelActor g_objective;
static int g_camera;
static int g_eventRandom;
static int g_spawnFails;

static long Who(const void *pointer) {
    for (int i = 0; i < SEATS; ++i) {
        if (pointer == &g_players[i]) {
            return i + 1;
        }
    }
    return pointer == 0 ? 0 : -1;
}

void Control_SetProfileMode(void *profile, s32 mode) {
    Trace(CALL_PROFILE_MODE, profile == &g_profile, mode, 0);
}
s32 Player_SetPlayerState(void *player, void *attacker, s32 state) {
    Trace(CALL_STATE, Who(player), Who(attacker), state);
    return 1;
}
void Link_DispatchActorLinks(struct LevelActor *actor, s32 flags, void *eventActor) {
    Trace(CALL_ACTOR_LINKS, Who(actor), flags, Who(eventActor));
}
void Link_DispatchObjectLinks(void *object, s32 flags, void *actor) {
    Trace(CALL_OBJECT_LINKS, object != 0, flags, Who(actor));
}
void Player_ReleaseObjectHandles(void *player) {
    Trace(CALL_RELEASE_HANDLES, Who(player), 0, 0);
}
void Playerai_ResetDamageTimers(void *player) {
    Trace(CALL_RESET_TIMERS, Who(player), 0, 0);
}
void Particle_ReleaseOwnerListTwoEffects(void *pool, void *player) {
    Trace(CALL_RELEASE_EFFECTS, pool == &g_world.batchSlotPool, Who(player), 0);
}
void Player_ResetPlayerForRound(void *player, s32 character) {
    Trace(CALL_RESET_FOR_ROUND, Who(player), character, 0);
}
void Player_PlacePlayerAtSpawnPoint(struct SharedPlayer *player, s32 point, s32 scale, s32 reset) {
    Trace(CALL_PLACE_AT_SPAWN, Who(player), point, scale + reset);
}
void Player_PlacePlayerForRound(SharedPlayer *player) {
    Trace(CALL_PLACE_FOR_ROUND, Who(player), 0, 0);
}
s32 Actor_RequestActorState(void *actor, void *controller, s32 action) {
    (void)controller;
    Trace(CALL_ACTOR_STATE, actor == &g_objective, action, 0);
    return 1;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    Trace(CALL_SOUND_AT, (long)cue, Float_Bits(position.x), (long)owner);
    return 0;
}
uint32_t G_SoundFlat(uint32_t cue) {
    Trace(CALL_SOUND_FLAT, (long)cue, 0, 0);
    return 0;
}
s32 Playerai_SelectCharacterSound(SharedPlayer *player, s32 cue) {
    (void)player;
    return cue + 1;
}
s32 Graphu64_NextEventRandom(void) {
    g_eventRandom = g_eventRandom * 5 + 7;
    g_eventRandom %= 100003;
    return g_eventRandom;
}
s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 id) {
    Trace(CALL_MODEL_ID, world == &g_world, id, 0);
    return 0;
}
void RecycleGlobalEffectNode(struct EffectPoolNode *node) {
    Trace(CALL_RECYCLE, (void *)node == (void *)&g_oldPickup, 0, 0);
}
void Scene_SetLevelRecordStateBit(void *world, void *record, s32 bit) {
    (void)world;
    Trace(CALL_LEVEL_BIT, record == &g_oldPickup, bit, 0);
}
s32 Portal_FindNearestPointIndex(void *graph, void *position) {
    (void)graph;
    (void)position;
    return 0;
}
void *Portal_GetGraphPoint(void *graph, s32 index) {
    (void)graph;
    (void)index;
    return 0;
}
void InstHdr_CopyActorPositionAndModel(void *actor, Triple position, void *out, void **model, s32 a,
                                       s32 b) {
    (void)actor;
    (void)a;
    (void)b;
    memcpy(out, &position, sizeof position);
    *model = 0;
}
void *SpawnModelEffect(void *system, s32 *count, s32 type, CVector3 velocity, CVector3 position,
                       s32 flags, f32 time) {
    (void)system;
    (void)count;
    (void)velocity;
    (void)flags;
    (void)time;
    Trace(CALL_SPAWN_PICKUP, type, Float_Bits(position.x), Float_Bits(position.y));
    return g_spawnFails ? 0 : &g_newPickup;
}
CQuatern Gobjinst_BuildActorAimQuaternion(char *player) {
    CQuatern result = {0};
    (void)player;
    return result;
}
s32 Gobjinst_GetModelRenderMode(void *player) {
    (void)player;
    return 0;
}
s32 Particle_SpawnEffectGroup(void *pool, void *source, void *owner, s32 *refCount, void *follow,
                              s32 kind, CVector3 velocity, CQuatern rotation, CVector3 position,
                              CVector3 *aim, s32 mode, s32 flags) {
    (void)pool;
    (void)owner;
    (void)refCount;
    (void)follow;
    (void)rotation;
    (void)aim;
    (void)mode;
    Trace(CALL_PARTICLES, kind, flags, Float_Bits(velocity.x + position.y));
    return Who(source) > 0;
}
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *view,
                                      u8 *text) {
    (void)owner;
    (void)text;
    Trace(CALL_CAMERA_MESSAGE, (void *)view == &g_camera, 0, 0);
    return 0;
}
void *Gsky_PostScaledScreenMessage(void *owner, void *view, void *text, f32 scale) {
    (void)owner;
    (void)text;
    Trace(CALL_SCALED_MESSAGE, view == &g_camera, Float_Bits(scale), 0);
    return 0;
}

/* Every input the death reads is set here. Whatever is left holds the poison. */
static void Prepare(int poison, int hz) {
    Trace_Reset();
    memset(g_players, poison, sizeof g_players);
    memset(g_records, poison, sizeof g_records);
    memset(&g_gameSettings, poison, sizeof g_gameSettings);
    memset(&g_gameSession, poison, sizeof g_gameSession);
    memset(&g_oldPickup, poison, sizeof g_oldPickup);
    memset(g_pickupAmmoDefinitions, 0, sizeof g_pickupAmmoDefinitions);
    g_fragTagObjectiveActor = 0;
    g_eventRandom = 1;
    g_spawnFails = 0;

    g_gameSettings.local = 1;
    g_gameSettings.language = 0;
    g_gameSettings.talsetSpawnPoint = 3;
    memset(&g_gameSettings.counters, 0, sizeof g_gameSettings.counters);

    IntrusiveList *active = &g_gameSession.menu[0].m_ActiveList;
    IntrusiveList *unused = &g_gameSession.menu[0].m_FreeList;
    List_InitializeIntrusive(active, offsetof(SharedPlayer, previousPlayer),
                             offsetof(SharedPlayer, next));
    List_InitializeIntrusive(unused, offsetof(SharedPlayer, previousPlayer),
                             offsetof(SharedPlayer, next));
    g_gameSession.menu[0].m_Players = g_players;
    g_gameSession.menu[0].count = SEATS;

    for (int i = SEATS - 1; i >= 0; --i) {
        SharedPlayer *player = &g_players[i];
        Shared_PlayerSettingsRecord *record = &g_records[i];
        record->controlMode = 1;
        record->character = 0;
        record->fragTagEnabled = 0;
        record->assigned = 0;
        player->record = record;
        player->controller = &g_profile;
        player->view = 0;
        player->actionState = 2;
        player->actor.type = 1120;
        player->actor.definition = &g_definitions[i];
        player->actor.position0 = (CVector3){(f32)i * 100.0f + 300.0f / (f32)hz, 20.0f, -5.0f};
        player->playerIndex = i;
        player->projectileBase = i * 2;
        player->projectileIndex = 0;
        player->projectiles[0] = 0;
        player->projectiles[1] = 0;
        memset(player->ammo, 0, sizeof player->ammo);
        player->fxFlags = 0x12345678;
        player->slot = 0;
        player->roundResetWordB = 0;
        player->crouch = 0.0f;
        player->specialState = 0;
        player->parent = 0;
        List_PrependIntrusive(active, player);
    }
    for (int i = 0; i < SEATS; ++i) {
        Shared_PlayerSettingsRecord *setting = &g_gameSettings.playerSettings[i];
        setting->active = 1;
        setting->character = (s8)i;
    }
}

static void *Attacker(int kill) {
    return &g_players[kill == KILL_SELF ? VICTIM : kill == KILL_ENEMY ? ENEMY : MATE];
}

static void Die(int kill, s32 damageFlags, s32 state) {
    Playerai_HandlePlayerDeath(&g_players[VICTIM], Attacker(kill), damageFlags, state);
}

static void Observe(void) {
    const SharedPlayer *victim = &g_players[VICTIM];
    Digest_Value(victim->impactTwistPending);
    Digest_Value(Float_Bits(victim->jumpCooldown));
    Digest_Value(Float_Bits(victim->zoom));
    Digest_Value(victim->roundResetWordB);
    Digest_Value(victim->projectileIndex);
    Digest_Value(victim->projectiles[0] == &g_newPickup);
    Digest_Value(victim->projectiles[1] == &g_newPickup);
    Digest_Value((long)victim->fxFlags);
    Digest_Value(g_gameSettings.counters.m_nTalsetLives);
    Digest_Value(g_gameSession.menu[0].m_ActiveList.count);
    for (int i = 0; i < 3; ++i) {
        Digest_Value(g_pickupAmmoDefinitions[0].ammo[i]);
    }
}

/* The state the death ends in: 22 is the plain fall. */
static long LastState(void) {
    return Trace_Last(CALL_STATE)->third;
}

static void CheckCleanup(void) {
    const SharedPlayer *victim = &g_players[VICTIM];
    Test_Check(victim->impactTwistPending == 0 && victim->jumpCooldown == 0.0f &&
                   victim->zoom == 0.0f,
               "a death clears the twist, the jump cooldown and the zoom");
    Test_Check(Trace_Count(CALL_RELEASE_HANDLES) == 1 && Trace_Count(CALL_RESET_TIMERS) == 1 &&
                   Trace_Count(CALL_RELEASE_EFFECTS) == 1,
               "a death releases handles, timers and effects once");
}

/* Deathmatch, team and monkey tag share the death itself: the killer only travels on to the state
 * change. */
static void RunPlainModes(int poison, int hz) {
    for (int mode = 0; mode < 3; ++mode) {
        for (int kill = KILL_SELF; kill <= KILL_MATE; ++kill) {
            Prepare(poison, hz);
            g_gameSettings.counters.teams = mode == 1;
            g_gameSettings.counters.m_bFragTagOn = mode == 2;
            Die(kill, 0, -1);
            CheckCleanup();
            Test_Check(LastState() == 22, "a standing death falls");
            Test_Check(Trace_Last(CALL_STATE)->second == Who(Attacker(kill)),
                       "the killer is handed to the state change");
            Test_Check(Trace_Last(CALL_ACTOR_LINKS)->second == 1, "the death links fire");
            Test_Check(g_players[VICTIM].fxFlags == 0x12340000, "the low effect flags clear");
            Test_Check(Trace_Count(CALL_SPAWN_PICKUP) == 0, "no ammunition drops nothing");
            Observe();
        }
    }
}

static void RunAmmoDrops(int poison, int hz) {
    int dropped = 0;
    for (int seed = 1; seed <= 12; ++seed) {
        for (int seat = 0; seat < 9; ++seat) {
            Prepare(poison, hz);
            g_eventRandom = seed;
            SharedPlayer *victim = &g_players[VICTIM];
            victim->playerIndex = seat;
            victim->projectileIndex = seed % 2;
            victim->ammo[0] = victim->ammo[1] = victim->ammo[2] = AMMO_ROUNDS;
            Die(KILL_ENEMY, 0, -1);
            const int slot = seed % 2;
            Test_Check(victim->projectileIndex == !slot, "the pickup slot alternates");
            const long model = 3033 + (seat < 8 ? seat * 2 : 0) + slot;
            Test_Check(Trace_Last(CALL_MODEL_ID)->second == model, "each seat drops its own model");
            if (Trace_Count(CALL_SPAWN_PICKUP)) {
                const s16 *ammo = g_pickupAmmoDefinitions[slot].ammo;
                const int classes = (ammo[0] != 0) + (ammo[1] != 0) + (ammo[2] != 0);
                Test_Check(classes == 1, "a drop carries one ammunition class");
                Test_Check(ammo[0] < AMMO_ROUNDS && ammo[1] < AMMO_ROUNDS && ammo[2] < AMMO_ROUNDS,
                           "a drop carries less than the player had");
                Test_Check(victim->projectiles[slot] == &g_newPickup, "the slot holds the drop");
                ++dropped;
            } else {
                Test_Check(victim->projectiles[slot] == 0, "no drop leaves the slot empty");
            }
            Observe();
        }
    }
    Test_Check(dropped > 0, "some death drops ammunition");

    for (int special = 0; special < 2; ++special) {
        Prepare(poison, hz);
        g_players[VICTIM].ammo[0] = AMMO_ROUNDS;
        g_players[VICTIM].actor.type = (u16)g_playerSpecialModelIds[special];
        Die(KILL_ENEMY, 0, -1);
        Test_Check(Trace_Count(CALL_SPAWN_PICKUP) == 0, "a special player drops no ammunition");
        Test_Check(Trace_Count(CALL_PARTICLES) == special, "only the second special model bursts");
        Observe();
    }
}

/* The pickup a slot still holds is retired before the slot is used again. */
static void RunRetiredPickup(int poison, int hz) {
    for (int recycled = 0; recycled < 2; ++recycled) {
        Prepare(poison, hz);
        g_oldPickup.flags = recycled ? 8 : 0;
        g_oldPickup.owner = &g_objective;
        g_players[VICTIM].ammo[2] = AMMO_ROUNDS;
        g_players[VICTIM].projectiles[0] = &g_oldPickup;
        Die(KILL_ENEMY, 0, -1);
        Test_Check(g_oldPickup.flags & 1U, "the old pickup is marked gone");
        Test_Check(Trace_Count(CALL_RECYCLE) == recycled, "a spawned pickup is recycled");
        Test_Check(Trace_Count(CALL_LEVEL_BIT) == !recycled &&
                       Trace_Count(CALL_OBJECT_LINKS) == !recycled,
                   "a level pickup records its state and fires its links");
        Observe();
    }
}

/* A drop the world has no room for: the death still finishes and no new pickup is recorded. */
static void RunFullWorld(int poison, int hz) {
    int refused = 0;
    for (int seed = 1; seed <= 12; ++seed) {
        Prepare(poison, hz);
        g_eventRandom = seed;
        g_spawnFails = 1;
        g_players[VICTIM].ammo[0] = g_players[VICTIM].ammo[1] = g_players[VICTIM].ammo[2] =
            AMMO_ROUNDS;
        Die(KILL_ENEMY, 0, -1);
        Test_Check(g_players[VICTIM].projectiles[0] == 0 && LastState() == 22,
                   "a refused drop leaves an empty slot empty");
        refused += Trace_Count(CALL_SPAWN_PICKUP);
        Observe();
    }
    Test_Check(refused > 0, "some drop was refused");
}

static void RunFragTag(int poison, int hz) {
    Prepare(poison, hz);
    g_gameSettings.counters.m_bCTFOn = 1;
    g_gameSettings.counters.m_CTFPlayerWithFlag = 1;
    g_fragTagObjectiveActor = &g_objective;
    g_objective.behavior.cueTimer = 7;
    g_records[VICTIM].fragTagEnabled = 1;
    g_records[VICTIM].assigned = 1;
    for (int i = 0; i < SEATS; ++i) {
        g_players[i].view = i == ENEMY ? (struct GameplayCamera *)&g_camera : 0;
    }
    Die(KILL_ENEMY, 0, -1);
    Test_Check(g_records[VICTIM].fragTagEnabled == 0 && g_records[VICTIM].assigned == 0,
               "the carrier loses the tag");
    Test_Check(g_gameSettings.counters.m_CTFPlayerWithFlag == 0 &&
                   g_objective.behavior.cueTimer == 0,
               "the objective resets");
    Test_Check(Trace_Count(CALL_ACTOR_STATE) == 1 && Trace_Count(CALL_CAMERA_MESSAGE) == 1,
               "the objective restarts and each view hears of it");
    Observe();
}

static void RunChildRelease(int poison, int hz) {
    Prepare(poison, hz);
    g_players[CHILD].parent = &g_players[VICTIM];
    g_players[CHILD].pendingTime = 4.0f;
    g_players[CHILD].view = (struct GameplayCamera *)&g_camera;
    Die(KILL_ENEMY, 0, -1);
    Test_Check(g_players[CHILD].parent == 0 && g_players[CHILD].pendingTime == 0.0f,
               "a player held by the dead one is released");
    Test_Check(Trace_Count(CALL_SCALED_MESSAGE) == 1, "the released player is told");
    Observe();
}

typedef struct DeathPose {
    s32 damageFlags;
    s32 actionState;
    s32 slot;
    u8 specialState;
    f32 speed;
    s32 expected;
} DeathPose;

/* Moving, airborne and special states pick their own fall. */
static void RunPoses(int poison, int hz) {
    static const DeathPose poses[] = {
        {0x4000, 10, 0, 0, 0.0f, 42}, {0x4000, 2, 0, 0, 0.0f, 41}, {0x4000, 2, 17, 0, 0.0f, 22},
        {0, 2, 0, 0, 40.0f, 28},      {0, 15, 0, 0, 0.0f, 33},     {0, 9, 0, 0, 0.0f, 31},
        {0, 10, 0, 0, 0.0f, 31},      {0, 11, 0, 0, 0.0f, 31},     {0, 12, 0, 0, 0.0f, 31},
        {0x1000, 2, 0, 0, 0.0f, 31},  {0x200, 2, 0, 0, 0.0f, 25},  {0, 2, 0, 1, 0.0f, 30},
        {0, 2, 17, 1, 0.0f, 22},      {0, 2, 0, 2, 0.0f, 29},      {0, 2, 0, 0, 5.0f, 22},
    };
    for (size_t i = 0; i < sizeof poses / sizeof poses[0]; ++i) {
        Prepare(poison, hz);
        SharedPlayer *victim = &g_players[VICTIM];
        victim->actionState = (s16)poses[i].actionState;
        victim->slot = poses[i].slot;
        victim->specialState = poses[i].specialState;
        victim->crouch = poses[i].speed;
        Die(KILL_ENEMY, poses[i].damageFlags, -1);
        Test_Check(LastState() == poses[i].expected, "the pose picks the fall");
        Observe();
    }

    Prepare(poison, hz);
    g_players[VICTIM].actionState = 39;
    Die(KILL_ENEMY, 0, 31);
    Test_Check(Trace_Count(CALL_STATE) == 2 && LastState() == 31,
               "a held player is let go and the asked state wins");
    Test_Check(Trace_Count(CALL_SOUND_AT) == 1 && Trace_Last(CALL_SOUND_AT)->first == 700,
               "state 31 keeps the plain death cry");
    Observe();

    Prepare(poison, hz);
    g_players[VICTIM].slot = 18;
    Die(KILL_SELF, 0x4000, -1);
    Test_Check(g_players[VICTIM].roundResetWordB == 1 && Trace_Last(CALL_SOUND_AT)->first == 2555 &&
                   Trace_Count(CALL_PARTICLES) == 1,
               "a gib death bursts with its own sound");
    Observe();
}

/* The trial and campaign paths do not drop ammunition. */
static void RunTrial(int poison, int hz) {
    Prepare(poison, hz);
    g_gameSettings.local = 0;
    g_players[VICTIM].ammo[0] = AMMO_ROUNDS;
    Die(KILL_ENEMY, 0, -1);
    Test_Check(Trace_Count(CALL_MODEL_ID) == 0 && LastState() == 22, "a trial death only falls");
    Observe();
}

/* Tal Set lives: the first death revives the posse, the second places it again, the third is final.
 */
static void RunLives(int poison, int hz) {
    for (int spent = 0; spent < 3; ++spent) {
        Prepare(poison, hz);
        g_gameSettings.local = 0;
        g_gameSettings.counters.enabled = 1;
        g_gameSettings.counters.m_nTalsetLives = spent;
        g_records[VICTIM].character = CHARACTER_TALSET;
        /* The posse are the seats marked active: they wait in the free list until a death calls
         * them. */
        g_gameSettings.playerSettings[VICTIM].active = 0;
        g_gameSettings.playerSettings[CHILD].active = 0;
        IntrusiveList *active = &g_gameSession.menu[0].m_ActiveList;
        IntrusiveList *unused = &g_gameSession.menu[0].m_FreeList;
        for (int i = ENEMY; i < CHILD; ++i) {
            List_RemoveIntrusive(active, &g_players[i]);
            List_PrependIntrusive(unused, &g_players[i]);
        }
        Die(KILL_ENEMY, 0, -1);
        Test_Check(g_gameSettings.counters.m_nTalsetLives == spent + 1, "a life is spent");
        if (spent == 0) {
            Test_Check(Trace_Count(CALL_RESET_FOR_ROUND) == 2 &&
                           Trace_Count(CALL_PLACE_AT_SPAWN) == 2 && active->count == SEATS &&
                           unused->count == 0,
                       "the first death revives the posse");
            Test_Check(LastState() == 46, "the dead player waits");
        } else if (spent == 1) {
            Test_Check(Trace_Count(CALL_PLACE_FOR_ROUND) == 2 && LastState() == 46,
                       "the second death places the posse again");
        } else {
            Test_Check(Trace_Count(CALL_PLACE_FOR_ROUND) == 0 && LastState() == 22,
                       "the last life ends in a fall");
        }
        Observe();
    }
}

static void Suite(int poison, int hz) {
    RunPlainModes(poison, hz);
    RunAmmoDrops(poison, hz);
    RunRetiredPickup(poison, hz);
    RunFullWorld(poison, hz);
    RunFragTag(poison, hz);
    RunChildRelease(poison, hz);
    RunPoses(poison, hz);
    RunTrial(poison, hz);
    RunLives(poison, hz);
}

int main(void) {
    Trace_CheckDeterminism(Suite);
    puts("game_player_death: ok");
    return 0;
}
