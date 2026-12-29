/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <math.h>
#include <string.h>

#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_SOUND_TABLE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/REC.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "PORT/GAME_AUDIO.H"
#include "test_world.h"

extern void Random_BeginMatch(bool teams, bool by_frags);
extern void Playerai_UpdateRoundLimits(CPlayerPool *pool);
extern void Player_UpdateFragTagSelection(s8 *pool);
extern void Player_ReleaseWaitingPlayer(CPlayerPool *pool);
extern void Action_UpdateBreakableProximity(LevelActor *self, struct Dest *hit);
extern void Action_ActivateBreakableState(struct LevelActor *levelActor, struct Dest *state);
extern void Action_RequestStateOn(struct LevelActor *a, struct Dest *b,
                                  struct Trigger *unusedTriggerRecord);
extern void Action_RequestStateOff(struct LevelActor *a, struct Dest *b,
                                   struct Trigger *unusedTriggerRecord);
extern s32 Action_ShowTriggerMessage(LevelActor *object, struct Dest *guard, SharedPlayer *player);
extern void Playerai_HandlePlayerDeath(SharedPlayer *player, void *attacker, s32 flags, s32 state);
extern void MovingAI_SpawnConfiguredModelEffect(LevelActor *actor, struct Dest *owner,
                                                struct Params params, s32 kind);
extern LevelActor *g_fragTagObjectiveActor;
extern float g_frameElapsedTime;

enum { EVENT_CAPACITY = 8192 };

typedef struct Event {
    uint32_t kind, seat, value;
} Event;

GameplaySoundEntry g_gameplaySoundTable[GAMEPLAY_SOUND_TABLE_COUNT];
WeaponRecord *g_weaponInfoByType[32];
PickupBundleRow g_pickupAmmoDefinitions[PICKUP_BUNDLE_COUNT];
/* The display lists of the linked data point here. The sanitizer keeps them. */
unsigned char g_playerModelLighting[24];
World g_w;
int g_stick_slot;
int g_cinema_active;
int g_behaviour_filter;
float g_random_between;

static Event s_events[EVENT_CAPACITY];
static int s_event_count;
static uint32_t s_random;
static uint32_t s_music;
static union {
    ActorHealthDefinition health;
    unsigned char storage[512];
} s_body;

static void record_event(EventKind kind, int seat, uint32_t value) {
    Test_Check(s_event_count < EVENT_CAPACITY, "the record of engine calls has room");
    s_events[s_event_count++] = (Event){(uint32_t)kind, (uint32_t)seat, value};
}

static int seat_of(const void *player) {
    for (int i = 0; i < SEATS; ++i) {
        if (player == &g_w.players[i] || player == &g_w.players[i].weapon) {
            return i;
        }
    }
    return -1;
}

static int seat_of_brain(const void *brain) {
    for (int i = 0; i < SEATS; ++i) {
        if (brain == &g_w.brains[i]) {
            return i;
        }
    }
    return -1;
}

uint32_t World_TextKey(const char *text) {
    uint32_t key = 2166136261u;
    for (; text != NULL && *text != '\0'; ++text) {
        key = (key ^ (unsigned char)*text) * 16777619u;
    }
    return key;
}

uint64_t World_Hash(uint64_t hash, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i) {
        hash = (hash ^ at[i]) * 1099511628211u;
    }
    return hash;
}

int World_Events(EventKind kind) {
    int count = 0;
    for (int i = 0; i < s_event_count; ++i) {
        count += s_events[i].kind == (uint32_t)kind;
    }
    return count;
}

uint32_t World_Last(EventKind kind) {
    for (int i = s_event_count - 1; i >= 0; --i) {
        if (s_events[i].kind == (uint32_t)kind) {
            return s_events[i].value;
        }
    }
    return 0;
}

void World_ForgetEvents(void) {
    s_event_count = 0;
}

uint64_t World_EventDigest(uint64_t hash) {
    return World_Hash(hash, s_events, (size_t)s_event_count * sizeof s_events[0]);
}

CGameStatus *World_Rules(void) {
    return &g_gameSettings.counters;
}

Shared_PlayerSettingsRecord *World_Record(int seat) {
    return &g_gameSettings.playerSettings[seat];
}

CPlayerPool *World_Pool(void) {
    return &g_gameSession.menu[0];
}

void World_Teams(u8 a, u8 b, u8 c, u8 d) {
    const u8 teams[SEATS] = {a, b, c, d};
    for (int i = 0; i < SEATS; ++i) {
        World_Record(i)->rank = teams[i];
    }
}

void World_Remove(int seat) {
    CPlayerPool *pool = World_Pool();
    SharedPlayer *previous = NULL;
    for (SharedPlayer *node = pool->m_ActiveList.head; node != NULL; node = node->next) {
        if (node == &g_w.players[seat]) {
            if (previous != NULL) {
                previous->next = node->next;
            } else {
                pool->m_ActiveList.head = node->next;
            }
            --pool->m_ActiveList.count;
            return;
        }
        previous = node;
    }
}

int World_OnlyIt(void) {
    int it = -1;
    for (int i = 0; i < SEATS; ++i) {
        if (G_IsHunted(World_Record(i))) {
            Test_Check(it == -1, "only one seat is flagged");
            it = i;
        }
    }
    return it;
}

void World_StartMatch(MatchMode mode) {
    /* The kinds of the four modes, by g_currentResultMode.kind. */
    static const int kinds[] = {0, 1, 3, 2};
    Random_BeginMatch(mode == MODE_FLAG || mode == MODE_TEAM,
                      mode == MODE_TEAM || mode == MODE_SOLO);
    G_RolesStart(kinds[mode]);
}

void World_Boot(uint8_t fill, MatchMode mode, uint32_t seed) {
    static WeaponRecord weapon;
    CGameStatus *rules = World_Rules();

    s_event_count = 0;
    s_random = seed * 2654435761u + 1u;
    s_music = 7;
    g_stick_slot = -1;
    g_cinema_active = 0;
    g_behaviour_filter = 0;
    g_random_between = 1.0f;

    memset(&g_w, 0, sizeof g_w);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    /* The match start and the team wheel write these themselves: they start out as the fill byte.
     */
    memset(rules, fill, sizeof *rules);
    memset(g_w.menus, fill, sizeof g_w.menus);
    for (int i = 0; i < SEATS; ++i) {
        memset((void *)g_w.brains[i].candidates, fill, sizeof g_w.brains[i].candidates);
        memset(g_w.brains[i].candidateAccepted, fill, sizeof g_w.brains[i].candidateAccepted);
        memset(g_w.brains[i].candidateDistances, fill, sizeof g_w.brains[i].candidateDistances);
        memset(&g_w.brains[i].candidateCount, fill, sizeof g_w.brains[i].candidateCount);
        g_w.menus[i].state = 0;
        g_w.menus[i].open = 0.0f;
        g_w.menus[i].spin = 0.0f;
        g_w.menus[i].hover = -1;
    }

    /* The words of the status block that a level load leaves at zero. */
    rules->m_GameTimeFifteenth = rules->m_GameTimeSeconds = 0.0f;
    rules->m_GameTimeMinutes = rules->m_GameTimeHours = rules->m_GameOverTimer = 0.0f;
    rules->state = 0;
    rules->m_FragTagPlayerPos = rules->m_FragTagPlayerChosen = rules->m_FragTagFlipTimer = 0;
    rules->m_nFragTagSkin = 0;
    rules->m_FragTagMode = 0;
    rules->first = rules->m_bCreditsSeenOnce = rules->m_bPhoenixRoomActive = 0;
    rules->m_EndOfGameWarp = rules->enabled = 0;
    rules->m_nTalsetLives = rules->m_nBastilleShield = rules->m_nBastilleTimer = 0;
    rules->humanWon = rules->transitionActive = 0;
    rules->m_FragTagSelectionType = 3;
    /* Ovlgame_InitializePlayerPool starts the flag round in this step. */
    rules->m_CTFMode = 3;

    g_gameSettings.local = 1;
    g_gameSettings.laps = 1;
    g_gameSettings.players = 10;
    g_gameSettings.trialScore = 10;
    g_gameSettings.trialOther = 10;
    g_gameSettings.multiplayerRuleBytes[0] = 1;

    s_body.health.health = BODY_HEALTH;
    g_weaponInfoByType[0] = &weapon;

    CPlayerPool *pool = World_Pool();
    pool->m_Players = g_w.players;
    pool->count = SEATS;
    pool->m_ActiveList.head = &g_w.players[0];
    pool->m_ActiveList.tail = &g_w.players[SEATS - 1];
    pool->m_ActiveList.count = SEATS;
    for (int i = 0; i < SEATS; ++i) {
        SharedPlayer *player = &g_w.players[i];
        player->record = World_Record(i);
        player->aiController = &g_w.brains[i];
        player->controller = &g_w.pads[i];
        player->view = &g_w.views[i];
        player->playerIndex = i;
        player->computerControlled = 1;
        player->controlKind = 1;
        player->health = FULL_HEALTH;
        player->actor.definition = &s_body.health;
        player->actor.behavior.animation = player;
        player->actor.kind = 1;
        player->actor.flags = 0x300000;
        player->actor.position0.x = 100.0f * (float)i;
        player->next = i + 1 < SEATS ? &g_w.players[i + 1] : NULL;
        g_w.brains[i].player = player;
        World_Record(i)->rank = NO_TEAM;
        World_Record(i)->enabled = 1;
    }
    g_fragTagObjectiveActor = &g_w.objective;
    World_StartMatch(mode);
}

void World_Release(void) {
    Player_ReleaseWaitingPlayer(World_Pool());
}

void World_Select(void) {
    Player_UpdateFragTagSelection((s8 *)World_Pool());
}

void World_Tick(float frame_time) {
    g_frameElapsedTime = frame_time;
    Playerai_UpdateRoundLimits(World_Pool());
    World_Select();
    World_Release();
}

static void apply_special(int seat, s16 id, int expected) {
    PickupSpecialRow row = {.head = {.id = id}};
    Test_Check(Pickup_ApplySpecialPickup(&g_w.players[seat], &row) == expected,
               "the special pickup answers as its rule says");
}

void World_ClaimFlag(int seat, int expected) {
    apply_special(seat, 3031, expected);
}

void World_Retaliate(int seat, int expected) {
    apply_special(seat, 3030, expected);
}

void World_TouchBase(u16 kind, int carrier, float distance) {
    static ActorDefinitionHeader definition;
    LevelActor base = {0};
    struct Dest hit = {0};
    base.definition = &definition;
    base.type = kind;
    base.position0 = g_w.players[carrier].actor.position0;
    base.position0.x += distance;
    hit.requestedState = 1;
    Action_UpdateBreakableProximity(&base, &hit);
}

uint32_t World_StartObject(u16 kind) {
    static ActorDefinitionHeader definition;
    LevelActor object = {0};
    struct Dest state = {0};
    object.definition = &definition;
    object.type = kind;
    object.flags = OBJECT_SHOWN;
    Action_ActivateBreakableState(&object, &state);
    return (uint32_t)object.flags;
}

int World_LinkObject(u16 kind) {
    LevelActor object = {.type = kind};
    struct Dest state = {0};
    const int before = World_Events(EVENT_ACTOR_STATE);
    Action_RequestStateOn(&object, &state, NULL);
    Action_RequestStateOff(&object, &state, NULL);
    return World_Events(EVENT_ACTOR_STATE) - before;
}

bool World_ObjectTakesTouch(u16 kind) {
    static ActorMotionResource definition;
    LevelActor object = {.type = kind};
    struct Dest state = {0};
    object.definition = &definition;
    return Action_ShowTriggerMessage(&object, &state, &g_w.players[0]) != 0;
}

/* Every object of this world waits to be used. */
s32 Rumble_TestActorStateBit(void *world, void *actor) {
    (void)world;
    (void)actor;
    return 0;
}

void World_Kill(int seat) {
    g_w.players[seat].health = 0;
    Playerai_HandlePlayerDeath(&g_w.players[seat], &g_w.players[(seat + 1) % SEATS], 0, -1);
}

void World_SpawnFlag(void) {
    LevelActor spawner = {0};
    struct Dest owner = {0};
    const struct Params params = {0};
    MovingAI_SpawnConfiguredModelEffect(&spawner, &owner, params, 3031);
}

/* The engine, as far as the units call it. */

s32 Cinema_IsSequenceActive(void) {
    return g_cinema_active;
}
int Cinema_IsSequenceInWindow(void) {
    return 0;
}
uint32_t G_SoundFlat(uint32_t cue) {
    record_event(EVENT_SOUND, -1, cue);
    return 0;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)position;
    (void)owner;
    record_event(EVENT_SOUND, -1, cue);
    return 0;
}
void G_MusicPlay(uint32_t track) {
    s_music = track;
    record_event(EVENT_MUSIC, -1, track);
}
uint32_t G_MusicCurrent(void) {
    return s_music;
}
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *view,
                                      u8 *text) {
    (void)owner;
    record_event(EVENT_MESSAGE, (int)(view - g_w.views), World_TextKey((const char *)text));
    return NULL;
}
void Gsky_PostTargetedScreenMessage(void *owner, void *view, void *text, intptr_t target,
                                    f32 size) {
    (void)target;
    (void)size;
    (void)Camera_PostScreenMessage(owner, view, text);
}
void Gsky_PostScaledScreenMessage(void *owner, void *view, void *text, f32 scale) {
    (void)scale;
    (void)Camera_PostScreenMessage(owner, view, text);
}
s32 Actor_RequestActorState(void *actor, void *controller, s32 state) {
    (void)controller;
    record_event(EVENT_ACTOR_STATE, actor == &g_w.objective ? SEATS : seat_of(actor),
                 (uint32_t)state);
    return state;
}
s32 Player_SetPlayerState(void *player, void *body, s32 state) {
    (void)body;
    record_event(EVENT_PLAYER_STATE, seat_of(player), (uint32_t)state);
    return state;
}
void Scaled_SetBehaviourState(void *brain, s32 state) {
    ((AiController *)brain)->state = state;
    record_event(EVENT_BRAIN_STATE, seat_of_brain(brain), (uint32_t)state);
}
void *SpawnModelEffect(void *system, s32 *timer, s32 kind, CVector3 rotation, CVector3 position,
                       intptr_t owner, f32 lifetime) {
    (void)system;
    (void)timer;
    (void)rotation;
    (void)position;
    (void)owner;
    (void)lifetime;
    record_event(EVENT_SPAWN, -1, (uint32_t)kind);
    return NULL;
}
void Player_PlacePlayerAtSpawnPoint(void *player, s32 model, s32 scale, s32 reset) {
    (void)model;
    (void)scale;
    (void)reset;
    record_event(EVENT_PLACE, seat_of(player), 0);
}
void Playerai_InitializePlayerHealth(void *player) {
    ((SharedPlayer *)player)->health = FULL_HEALTH;
}
/* Only the sprite is read, the place and tint of the draw are not looked at. */
void OnScreen_DrawSpriteResource(s32 sprite) {
    record_event(EVENT_ICON, -1, (uint32_t)sprite);
}

s32 Graphu64_NextRandom(void) {
    s_random = s_random * 1103515245u + 12345u;
    return (s32)(s_random / 0x10000u % 0x8000u);
}
s32 Graphu64_NextEventRandom(void) {
    return Graphu64_NextRandom();
}
f32 Graphu64_RandomBetween(f32 low, f32 high) {
    return low + (high - low) * g_random_between;
}
f32 Graphu64_GetPointDistance(const f32 *a, const f32 *b) {
    const f32 x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2];
    return sqrtf(x * x + y * y + z * z);
}

f32 Scaled_GetScaledAggression(void *brain) {
    (void)brain;
    return 0.5f;
}
f32 Scaled_GetScaledAttackRange(void *brain) {
    (void)brain;
    return 1.0f;
}
s32 Scaled_IsBehaviorStateEight(void *brain) {
    (void)brain;
    return 0;
}
s32 Scaled_MatchesBehaviorStateFilter(void *brain) {
    (void)brain;
    return g_behaviour_filter;
}
CVector3 *Scaled_GetControllerPosition(void *brain) {
    return &((SharedPlayer *)((AiController *)brain)->player)->actor.position0;
}
f32 Scaled_DistanceToNode(void *brain, s32 node) {
    (void)brain;
    (void)node;
    return 1.0e9f;
}
f32 Barrel_GetSignedAngleToPoint(void *player, CVector3 point) {
    (void)player;
    (void)point;
    return 0.0f;
}
s32 Route_GetRouteRelation(void *graph, s32 from, s32 to) {
    (void)graph;
    (void)from;
    (void)to;
    return 1;
}
s32 Nav_WithinSight(const SharedPlayer *bot, const SharedPlayer *target) {
    (void)bot;
    (void)target;
    return 1;
}
/* No seat of this world is on a tag platform. */
void *Portal_FindSearchNode(void *graph, s32 key) {
    (void)graph;
    (void)key;
    return NULL;
}
void Nav_ChooseNewRoamingGoal(void *brain) {
    (void)brain;
}
void Nav_RunBehaviorHandler(void *brain) {
    (void)brain;
}
void Nav_SteerAlongRoute(void *brain) {
    record_event(EVENT_STEER, seat_of_brain(brain), 0);
}
void Nav_UpdatePlayerSteering(void *brain) {
    (void)brain;
}
void Nav_UpdateTargetSteering(void *brain) {
    (void)brain;
}
s32 Nav_GetWeaponPickupGoalClass(void *brain) {
    (void)brain;
    return 0;
}

s32 Cteamselect_GetFourWayStickSlot(void *player) {
    (void)player;
    return g_stick_slot;
}
void TeamSelect_CloseTeamWheel(void *menu) {
    ((TeamMenu *)menu)->state = 3;
}
float Hud_TextAspectScale(void) {
    return 1.0f;
}

/* No screen is up. */
int UI_ScreenTop(int layer) {
    (void)layer;
    return -1;
}

/* Every option reads off. */
void *Sys_Engine(void) {
    return NULL;
}
void *motech_engine_cvars(void *engine) {
    return engine;
}
int Sys_CvarInt(const void *registry, const char *name, int *value) {
    (void)registry;
    (void)name;
    *value = 0;
    return 0;
}
_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "FAIL: the units stopped the game: %s\n", format);
    exit(EXIT_FAILURE);
}

/* No mode runs here, so the limits of the cartridge count. */
bool G_GameModeFrame(CPlayerPool *world);
bool G_GameModeFrame(CPlayerPool *world) {
    (void)world;
    return false;
}
int Runner_TakeRoundEnd(int kind) {
    (void)kind;
    return 0;
}
s32 Menu_CountLiveNodes(void *head) {
    (void)head;
    return 0;
}
void Match_StartMatchTransition(GameSession *session, s32 resource) {
    (void)session;
    (void)resource;
}
s32 Random_GetStageTransitionResource(void) {
    return 0;
}
void Control_SetControllerMode(s32 mode) {
    (void)mode;
}
void Control_SetProfileMode(void *pad, s32 mode) {
    (void)pad;
    (void)mode;
}
void Pickup_ShowFeedback(struct SharedPlayer *player, const PickupHeader *head) {
    (void)player;
    (void)head;
}
void Player_IncrementLevelProgress(void *profile, int level) {
    (void)profile;
    (void)level;
}
s32 Track_RequestTrackByKey(s32 key) {
    return key;
}
void Barrel_SpawnActorEffect(void *effect, s32 cue, CVector3 position, s32 flags) {
    (void)effect;
    (void)cue;
    (void)position;
    (void)flags;
}

/* What the death of a player reaches outside the objective rules. */
void Link_DispatchActorLinks(void *actor, s32 event, void *source) {
    (void)actor;
    (void)event;
    (void)source;
}
void Link_DispatchObjectLinks(void *object, s32 event, void *source) {
    (void)object;
    (void)event;
    (void)source;
}
void Player_ReleaseObjectHandles(void *player) {
    (void)player;
}
void Playerai_ResetDamageTimers(void *player) {
    (void)player;
}
void Particle_ReleaseOwnerListTwoEffects(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}
s32 Particle_SpawnEffectGroup(void) {
    return 0;
}
void Player_ResetPlayerForRound(void *player, int character) {
    (void)player;
    (void)character;
}
void Player_PlacePlayerForRound(void *player) {
    (void)player;
}
void List_RemoveIntrusive(void *list, void *node) {
    (void)list;
    (void)node;
}
void List_PrependIntrusive(void *list, void *node) {
    (void)list;
    (void)node;
}
void *Portal_GetGraphPoint(void *graph, s32 point) {
    (void)graph;
    (void)point;
    return NULL;
}
s32 Portal_FindNearestPointIndex(void *graph, void *position) {
    (void)graph;
    (void)position;
    return 0;
}
void InstHdr_CopyActorPositionAndModel(void) {}
void RecycleGlobalEffectNode(void *node) {
    (void)node;
}
s32 Scene_FindModelIdIndex(void *world, s32 id) {
    (void)world;
    (void)id;
    return -1;
}
void Scene_SetLevelRecordStateBit(void *world, void *record, s32 bit) {
    (void)world;
    (void)record;
    (void)bit;
}
void Gobjinst_BuildActorAimQuaternion(void) {}
s32 Gobjinst_GetModelRenderMode(void *actor) {
    (void)actor;
    return 0;
}
