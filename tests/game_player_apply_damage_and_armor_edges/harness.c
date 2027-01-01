/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The engine calls that leave the damage units (sound, screen, particles, the state machine) are
 * recorded here. */
#include "harness.h"

#include <stdalign.h>

#include "PORT/DEPARTURE_FLASH.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/GAME_AUDIO.H"

extern void Playerai_ApplyDamagePacket(struct LevelActor *levelActor, struct Dest *behavior,
                                       struct CDamageInfo_t *damageInfo);

Log g_log;
const char *g_teleport_message;
SharedPlayer g_players[PLAYERS];

static ControllerProfile s_controllers[PLAYERS];
static AiController s_brains[PLAYERS];
static NavigationSearchNode s_node;
static alignas(16) unsigned char s_definition[1024];
static GameplayCamera s_view;
static unsigned s_random;

/* The harness registers no options, so a gibbed player always bursts as on the cartridge. */
bool Fighter_KeepsGibBurst(const struct SharedPlayer *player) {
    (void)player;
    return true;
}
s32 Cinema_IsSequenceActive(void) {
    return 0;
}
int Cinema_IsSequenceInWindow(void) {
    return 0;
}
s32 Graphu64_NextRandom(void) {
    s_random = s_random * 1103515245U + 12345U;
    return (s32)((s_random / 65536U) % 32768U);
}
s32 Graphu64_NextEventRandom(void) {
    return Graphu64_NextRandom();
}
bool G_SoundPlaying(uint32_t cue) {
    (void)cue;
    return false;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)owner;
    if (cue == 560) {
        ++g_log.departure_sounds;
        g_log.departure_sound_at = position;
        return 1;
    }
    ++g_log.hit_sounds;
    return 1;
}
uint32_t G_SoundFlat(uint32_t cue) {
    if (cue == DEATH_CUE) {
        ++g_log.deaths;
    }
    return 1;
}
s32 Player_SetPlayerState(SharedPlayer *player, void *context, s32 state) {
    (void)context;
    ++g_log.states;
    g_log.last_state = state;
    player->actionState = (s16)state;
    return 1;
}
void Player_PlacePlayerAtSpawnPoint(SharedPlayer *player, s32 model, s32 scale, s32 reset) {
    (void)scale;
    /* The respawn moves the body, so a cue that reads the position afterwards stands in the wrong place. */
    player->actor.position0 = (CVector3){9000.0f, 9000.0f, 9000.0f};
    ++g_log.places;
    g_log.last_place_model = model;
    g_log.last_place_reset = reset;
}
s32 Playerai_SelectCharacterSound(struct SharedPlayer *player, s32 base) {
    (void)player;
    return base;
}
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *view,
                                      u8 *text) {
    (void)owner;
    (void)view;
    if (g_teleport_message != NULL && strcmp((const char *)text, g_teleport_message) == 0) {
        ++g_log.teleport_messages;
    }
    ++g_log.messages;
    return NULL;
}
void Particle_SpawnDepartureFlash(CVector3 at, f32 size) {
    ++g_log.sparks;
    g_log.spark_at = at;
    g_log.spark_size = size;
}
f32 Gobjinst_GetActorHeight(void *actor) {
    (void)actor;
    return (f32)ACTOR_HEIGHT;
}
void Gsky_PostScaledScreenMessage(void *owner, void *view, char *text, f32 size) {
    (void)owner;
    (void)view;
    (void)text;
    (void)size;
}
void CScene_StartEventClips(void *scene, void *resource, s32 group, CVector3 position, f32 scale,
                            f32 strength) {
    (void)scene;
    (void)resource;
    (void)group;
    (void)position;
    (void)scale;
    ++g_log.rumbles;
    g_log.last_rumble = strength;
}
void Gsky_SetDamageEffect(void *view, signed char intensity, signed char delay) {
    (void)view;
    ++g_log.flashes;
    g_log.last_intensity = (unsigned char)intensity;
    g_log.last_delay = (unsigned char)delay;
}
void Control_SetProfileMode(void *slot, s32 mode) {
    (void)slot;
    (void)mode;
}
void Link_DispatchActorLinks(void *actor, s32 event, void *context) {
    (void)actor;
    (void)event;
    (void)context;
}
void Player_ReleaseObjectHandles(void *player) {
    (void)player;
}
void Particle_ReleaseOwnerListOneEffects(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}
void Particle_ReleaseOwnerListTwoEffects(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}
void Particle_RetireOwnedActors(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}
CQuatern Gobjinst_BuildActorAimQuaternion(void *actor) {
    (void)actor;
    CQuatern rotation;
    memset(&rotation, 0, sizeof rotation);
    return rotation;
}
s32 Gobjinst_GetModelRenderMode(void *actor) {
    (void)actor;
    return 0;
}
s32 Particle_SpawnEffectGroup(void) {
    return 0;
}
void *Portal_FindSearchNode(void *graph, s32 current) {
    (void)graph;
    (void)current;
    return &s_node;
}
s32 Player_GetPlayerIndex(void *pool, void *player) {
    (void)pool;
    return (s32)((SharedPlayer *)player - g_players);
}
void Nav_ResetPlayerState(void *brain) {
    (void)brain;
}
void *Scene_FindActorDefinition(Shared_World *world, s32 kind, s32 id) {
    (void)world;
    (void)kind;
    (void)id;
    return s_definition;
}

static void reset_player(int index, uint8_t fill) {
    SharedPlayer *player = &g_players[index];

    memset(player, fill, sizeof *player);
    memset(&s_controllers[index], 0, sizeof s_controllers[index]);
    memset(&s_brains[index], 0, sizeof s_brains[index]);

    memset(&player->actor, 0, sizeof player->actor);
    player->actor.kind = 1;
    player->actor.type = 1;
    player->actor.flags = PLAYER_ACTOR;
    player->actor.behavior.animation = player;
    player->actor.behavior.health = FULL_HEALTH;
    player->actor.definition = (void *)s_definition;

    player->record = &g_gameSettings.playerSettings[index];
    player->controller = (void *)&s_controllers[index];
    player->aiController = &s_brains[index];
    player->view = (void *)&s_view;
    player->mount = 0;
    player->held = 0;
    player->parent = 0;
    player->attachedEffect = 0;
    player->lastKiller = 0;
    player->lastCountRuleVictim = 0;
    player->lastSquadVictim = 0;
    memset((void *)player->killHistory, 0, sizeof player->killHistory);
    memset(player->killHistoryTimers, 0, sizeof player->killHistoryTimers);
    player->killHistoryIndex = 0;
    player->killHistoryTail = 0;
    memset(player->damageTimers, 0, sizeof player->damageTimers);
    memset(player->slots, 0, sizeof player->slots);

    player->playerIndex = index;
    player->computerControlled = 0;
    player->slot = 0;
    player->health = FULL_HEALTH;
    player->actionState = STANDING;
    player->shield = 0.0f;
    player->reserve = 1.0f;
    player->fxFlags = 0;
    player->score = 0;
    player->currentItem = 7;
    player->roundResetWordB = 0;
    player->specialState = 0;
    player->crouch = 0.0f;
    player->surfaced = 0;
    player->pendingTime = 0.0f;
    player->periodicSeconds = 0.0f;
    player->forceMarkerCounter = 0;
    player->collisionState = 0;
    player->timeScale = 1.0f;
    for (int i = 0; i < 3; ++i) {
        player->ammo[i] = 20;
    }
}

void Harness_Reset(uint8_t fill) {
    const s32 points = FULL_POINTS;

    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_log, 0, sizeof g_log);
    memset(s_definition, 0, sizeof s_definition);
    memset(&s_view, 0, sizeof s_view);
    memset(&s_node, 0, sizeof s_node);
    /* The health of an actor definition is its word at 0x18, in points. */
    memcpy(s_definition + 0x18, &points, sizeof points);
    g_world.frozen = 0;
    g_frameElapsedTime = 1.0f;
    s_random = 1U;
    for (int i = 0; i < PLAYERS; ++i) {
        reset_player(i, fill);
    }
}

void Harness_Hit(int player, s32 amount, s32 flags, s32 kind) {
    Player_ApplyPlayerDamage(&g_players[player], &g_players[player], amount, flags, kind);
}

void Harness_Packet(int victim, void *source, s32 amount, s32 flags) {
    CDamageInfo packet;

    memset(&packet, 0, sizeof packet);
    Barrel_FillDamagePacket(&packet, source, amount, 25.6f, flags, 0);
    Playerai_ApplyDamagePacket(&g_players[victim].actor,
                               (struct Dest *)&g_players[victim].actor.behavior,
                               (struct CDamageInfo_t *)&packet);
}
