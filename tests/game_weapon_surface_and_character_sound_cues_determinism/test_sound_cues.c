/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which cue the game starts, where and how loud, for weapons, contacts, movement, characters and
 * match events. The real game units and the real voice bookkeeping (DATA/NATIVE/audio.c) run. The
 * audio backend below records every start and stop, and the calls that only present pictures or
 * drive other actors are inert.
 *
 * The climb footstep table is indexed with the character slot and holds entries 1 to 14, so the
 * footstep cases use only those. "probe-stride <slot>" runs one footstep for any slot, to look at
 * the others under a sanitizer. */
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAMEPLAY_SOUND_TABLE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/FRAGTAG_CALL.H"
#include "PORT/GAME_AUDIO.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"
#include "audio/s_events.h"
#include "test_check.h"
#include "match_roles.h"

#include <stdint.h>
#include <string.h>

extern f32 g_frameElapsedTime;
extern s32 g_playerSpecialModelIds[3];
extern f32 g_playerClimbStridePeriod;

extern void Playerai_StartPrimaryAttachedSound(SharedPlayer *, s32);
extern void Playerai_StartSecondaryAttachedSound(SharedPlayer *, s32);
extern void Player_ReleaseObjectHandles(SharedPlayer *);
extern int Weapon_CheckSinglePlayerFirePermission(SharedPlayer *);
extern void Weaponai_TryEnterAmmoCostState(LevelActor *, struct Dest *);
extern void Weaponai_TryEnterChargedAlternateMode(LevelActor *, struct Dest *);
extern void Weaponai_UpdateHeldFire(LevelActor *, struct Dest *);
extern void Weapon_UpdateTriggerReleaseState(struct LevelActor *, struct Dest *);
extern void Particle_HandleTypedContact(Shared_Particle *);
extern void Particle_AnswerLevelHit(Shared_Particle *);
extern void Events_PlayClipEvent(void *, void *, s32, CVector3, ContactEffectStyle);
extern void Events_StopClipEvent(void *, void *, s32, CVector3, ContactEffectStyle);
extern void Events_PlayTeamClip(void *, void *, s32, CVector3, ContactEffectStyle);
extern void Events_PostGameplayMessage(void *, void *, s32, CVector3, ContactEffectStyle);
extern void Player_AbsorbImpact(struct SharedPlayer *, LevelActor *);
extern void Player_BeginJump(SharedPlayer *, struct LevelActor *);
extern void Weapon_UpdateIdleWeaponSelection(struct LevelActor *, struct Dest *);
extern u32 g_gameLoopFrameCount;
extern void Player_UpdateFloatingState(SharedPlayer *, LevelActor *, f32);
extern void Player_UpdateWadingState(SharedPlayer *, LevelActor *, f32);
extern void Player_UpdateSwimmingState(SharedPlayer *, struct LevelActor *, f32);
extern s32 Playerai_SelectCharacterSound(struct SharedPlayer *, s32);
extern void Player_ApplyPlayerDamage(void *, void *, s32, s32, s32);
extern void Scene_SetSelection(void *, int, int);
extern void Pickup_ShowFeedback(struct SharedPlayer *, const PickupHeader *);

/* ---- recording audio backend
 * ------------------------------------------------------------------------------------- */

enum { LOG_CAPACITY = 4096, VOICES = 4096, NO_CUE = 0 };

typedef struct Entry {
    uint32_t tick;
    uint32_t cue;
    uint32_t stop;
    uint32_t spatial;
    float position[3];
    float gain;
    float pitch;
} Entry;

static Entry s_log[LOG_CAPACITY];
static int s_count;
static uint32_t s_tick;
static uint32_t s_cueOfVoice[VOICES];
static bool s_playing[VOICES];
static uint32_t s_voices;

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    Test_Check(s_count < LOG_CAPACITY && s_voices + 1 < VOICES, "the recording holds the run");
    Entry *entry = &s_log[s_count++];
    *entry = (Entry){.tick = s_tick,
                     .cue = cue,
                     .spatial = source->spatial,
                     .gain = source->gain,
                     .pitch = source->pitch};
    if (source->spatial) {
        memcpy(entry->position, source->position, sizeof entry->position);
    }
    ++s_voices;
    s_cueOfVoice[s_voices] = cue;
    s_playing[s_voices] = true;
    *voice = s_voices;
    return 0;
}

int S_EventStop(uint32_t voice) {
    Test_Check(s_count < LOG_CAPACITY && voice < VOICES, "the recording holds the stop");
    s_log[s_count++] = (Entry){.tick = s_tick, .cue = s_cueOfVoice[voice], .stop = 1};
    s_playing[voice] = false;
    return 0;
}

int S_EventSet(uint32_t voice, const S_EventSource *source) {
    (void)source;
    return S_EventState(voice) ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

int S_EventState(uint32_t voice) {
    return voice < VOICES && s_playing[voice];
}

/* ---- inert presentation and actor calls
 * -------------------------------------------------------------------------- */

static uint32_t s_weaponOwned;
static s32 s_random;
static uint32_t s_requestedState;
static struct Shared_ParticleEvents s_events;

void *GetPackSection(void *table, s32 index) {
    return &s_events;
}
void Player_SetPlayerState(void *player, void *body, s32 state) {
    s_requestedState = (uint32_t)state;
}
void Player_UpdateViewAngles(void *player, void *body, void *parameters, f32 frameStep) { (void)frameStep; }
void Player_UpdateFlyingThrustAndBoost(void *player, void *body, void *parameters, f32 frameStep) { (void)frameStep; }
void Player_UpdateGroundThrustAndBoost(void *player, void *body, void *parameters, f32 frameStep) { (void)frameStep; }
void Gsky_ResetHeadBob(void *camera) {}
void Gsky_PostTargetedScreenMessage(void) {}
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *pool,
                                      u8 *text) {
    return NULL;
}
s32 Player_HasAmmoForMode(void *player, s32 weapon) {
    return 1;
}
s32 Player_GetProfileAchievementFlag(void *profile, s32 weapon) {
    return (s32)((s_weaponOwned >> (uint32_t)weapon) & 1U);
}
s32 Player_GetPlayerIndex(void *menu, void *player) {
    return 0;
}
s32 Weaponai_TryRequestFiringState(void *actor, void *state) {
    return 0;
}
void Actor_RequestActorState(void *actor, void *state, s32 next) {
    s_requestedState = (uint32_t)next;
}
void Playerai_BeginHeldAlternateFire(void *player) {}
s32 Cinema_IsSequenceActive(void) {
    return 0;
}
s32 Playerai_IsRoundEndState(void *actor) {
    return 0;
}
int Graphu64_NextRandom(void) {
    return s_random;
}
s32 Graphu64_NextEventRandom(void) {
    return 0;
}
f32 Graphu64_RandomFloat(f32 range) {
    return 0.0f;
}
void *InstHdr_GetEnabledItemValue(void *actor) {
    return NULL;
}
s32 InstHdr_GetActorMotionState(void *actor) {
    return 0;
}
void Control_SetProfileMode(void *controller, s32 mode) {}
void Link_DispatchActorLinks(void *source, s32 kind, void *actor) {}
void Playerai_ResetDamageTimers(void *player) {}
void Particle_ReleaseOwnerListTwoEffects(void *system, void *owner) {}

/* ---- one fresh world per case
 * ------------------------------------------------------------------------------------ */

typedef struct Rig {
    SharedPlayer player;
    SharedPlayer other;
    GameplayCamera camera;
    struct Dest attack;
    union {
        max_align_t align;
        unsigned char bytes[1024];
    } definition, effect, particle;
} Rig;

static Rig s_rig;
static Shared_PlayerSettingsRecord *const s_record = g_gameSettings.playerSettings;
static int s_fill;

static const CVector3 ACTOR_AT = {128.0f, -64.0f, 32.5f};
static const CVector3 CAMERA_AT = {-16.0f, 200.0f, 7.25f};

/* Every byte of the rig holds the poison first, so a read of a field no case set shows up as a
 * changed digest. */
static SharedPlayer *fresh_player(void) {
    G_SoundStopAll();
    memset(&s_rig, s_fill, sizeof s_rig);
    memset(&g_gameSettings.counters, 0, sizeof g_gameSettings.counters);
    g_gameSettings.flags = 0;
    g_gameSettings.local = 0;
    g_gameSettings.controllerMode = 1;
    g_gameSession.simFrozen = 0;
    g_gameSession.menu[0].m_ActiveList.head = NULL;
    g_world.frozen = 0;
    g_world.selectionValues[0] = 0;
    s_weaponOwned = UINT32_MAX;
    s_random = 1;
    s_requestedState = 0;
    /* Past the gap of any frag tag call an earlier case gave. */
    g_gameLoopFrameCount += 10 * FRAGTAG_CALL_GAP_FRAMES;

    SharedPlayer *player = &s_rig.player;
    memset(&s_rig.definition, 0, sizeof s_rig.definition);
    memset(s_record, 0, sizeof *s_record);
    G_RolesEnd();
    s_rig.camera.position = CAMERA_AT;
    player->record = s_record;
    player->view = 0;
    player->actor.definition = (void *)&s_rig.definition;
    player->actor.position0 = ACTOR_AT;
    player->actor.type = 1;
    player->actor.motionState = 0;
    player->actor.flags = 0;
    player->actor.behavior.animation = (void *)player;
    player->actor.currentTrack.blending = 0;
    player->actionState = 0;
    player->animationId = 0;
    player->computerControlled = 0;
    player->playerIndex = 0;
    player->selectedWeapon = 0;
    player->jumpCooldown = 0.0f;
    player->health = 25600;
    player->inputFlags = 0;
    player->actionFlags = 0;
    player->firstHandle = 0;
    player->startupSoundNode = 0;
    player->mount = 0;
    player->shield = 0.0f;
    player->fxFlags = 0;
    player->parent = 0;
    player->roundResetWordB = 0;
    player->slot = 1;
    player->specialState = 0;
    player->crouch = 0.0f;
    return player;
}

/* ---- digest
 * ------------------------------------------------------------------------------------------------------
 */

static uint64_t hash_bytes(uint64_t hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; i++) {
        hash = (hash ^ bytes[i]) * 1099511628211ULL;
    }
    return hash;
}

static const uint64_t DIGEST_SEED = 14695981039346656037ULL;
/* Every recording of the run, folded in as it is cleared. */
static uint64_t s_runDigest;

static uint64_t log_digest(void) {
    uint64_t hash = hash_bytes(DIGEST_SEED, &s_count, sizeof s_count);
    return hash_bytes(hash, s_log, (size_t)s_count * sizeof s_log[0]);
}

static void clear_log(void) {
    const uint64_t done = log_digest();
    s_runDigest = hash_bytes(s_runDigest, &done, sizeof done);
    s_count = 0;
    s_tick = 0;
}

/* A run starts with no voice, no recording and its own poison. */
static void fresh_run(int fill) {
    G_SoundStopAll();
    s_count = 0;
    s_tick = 0;
    s_voices = 0;
    s_runDigest = DIGEST_SEED;
    s_fill = fill;
}

/* ---- expectations
 * ------------------------------------------------------------------------------------------------
 */

static void expect_none(const char *what) {
    Test_Check(s_count == 0, what);
}

static void expect_flat(int index, uint32_t cue, const char *what) {
    Test_Check(index < s_count && s_log[index].cue == cue && !s_log[index].stop &&
                   !s_log[index].spatial && s_log[index].gain == 1.0f && s_log[index].pitch == 1.0f,
               what);
}

static void expect_at(int index, uint32_t cue, CVector3 at, float gain, const char *what) {
    Test_Check(index < s_count && s_log[index].cue == cue && !s_log[index].stop &&
                   s_log[index].spatial && s_log[index].position[0] == at.x &&
                   s_log[index].position[1] == at.y && s_log[index].position[2] == at.z &&
                   s_log[index].gain == gain && s_log[index].pitch == 1.0f,
               what);
}

static void expect_stop(int index, uint32_t cue, const char *what) {
    Test_Check(index < s_count && s_log[index].stop && s_log[index].cue == cue, what);
}

/* ---- weapons
 * -----------------------------------------------------------------------------------------------------
 */

static void dry_fire_of_every_weapon(void) {
    for (s32 weapon = 0; weapon < 22; weapon++) {
        SharedPlayer *player = fresh_player();
        player->selectedWeapon = (s16)weapon;
        clear_log();
        Test_Check(Weapon_CheckSinglePlayerFirePermission(player) == 1, "an owned weapon may fire");
        expect_none("an owned weapon makes no refusal sound");
        s_weaponOwned = ~(1U << (uint32_t)weapon);
        Test_Check(Weapon_CheckSinglePlayerFirePermission(player) == 0,
                   "a locked weapon is refused");
        Test_Check(s_count == 1, "a refusal makes one sound");
        expect_flat(0, 3405, "a locked weapon clicks");
        player->computerControlled = 1;
        Test_Check(Weapon_CheckSinglePlayerFirePermission(player) == 1 && s_count == 1,
                   "a bot never clicks");
        player->computerControlled = 0;
        player->jumpCooldown = 1.0f;
        Test_Check(Weapon_CheckSinglePlayerFirePermission(player) == 0 && s_count == 1,
                   "a cooling weapon is silent");
    }
}

static void fire_and_charge(void) {
    SharedPlayer *player = fresh_player();
    player->inputFlags = 0x4000;
    player->computerControlled = 1;
    player->ammo[0] = 25;
    clear_log();
    Weaponai_TryEnterAmmoCostState(&player->actor, &s_rig.attack);
    Test_Check(s_count == 1 && s_requestedState == 11, "a paid shot fires once");
    expect_at(0, 1070, ACTOR_AT, 1.0f, "the shot sounds at the shooter");

    player->ammo[0] = 24;
    clear_log();
    Weaponai_TryEnterAmmoCostState(&player->actor, &s_rig.attack);
    expect_none("too little ammunition without a new press is silent");
    player->actionFlags = 0x4000;
    Weaponai_TryEnterAmmoCostState(&player->actor, &s_rig.attack);
    Test_Check(s_count == 1, "one click per press");
    expect_flat(0, 3405, "too little ammunition clicks");

    for (int viewed = 0; viewed < 2; viewed++) {
        player = fresh_player();
        player->actionFlags = 0x4000;
        player->computerControlled = 1;
        player->ammo[1] = 50;
        player->view = viewed ? (void *)&s_rig.camera : NULL;
        s_rig.attack.fireMode = 1;
        clear_log();
        Weaponai_TryEnterChargedAlternateMode(&player->actor, &s_rig.attack);
        Test_Check(s_count == 1, "a charged shot starts one cue");
        expect_at(0, 2851, viewed ? CAMERA_AT : ACTOR_AT, 1.0f,
                  "the charge sounds at the view, else at the body");
    }

    player = fresh_player();
    player->selectedWeapon = 5;
    s_rig.attack.busy = 1;
    clear_log();
    Weaponai_UpdateHeldFire(&player->actor, &s_rig.attack);
    Test_Check(s_count == 1, "letting go of the held weapon makes one sound");
    expect_at(0, 1120, ACTOR_AT, 1.0f, "the wind down sounds at the shooter");

    player = fresh_player();
    player->selectedWeapon = 8;
    s_rig.attack.busy = 1;
    Playerai_StartSecondaryAttachedSound(player, 2620);
    clear_log();
    Weapon_UpdateTriggerReleaseState((struct LevelActor *)&player->actor, &s_rig.attack);
    Test_Check(s_count == 2, "a released weapon plays its tail and ends its loop");
    expect_at(0, 2622, ACTOR_AT, 1.0f, "the release tail");
    expect_stop(1, 2620, "the loop stops on release");
}

static void attached_cues_and_round_reset(void) {
    SharedPlayer *player = fresh_player();
    clear_log();
    Playerai_StartPrimaryAttachedSound(player, 901);
    Playerai_StartSecondaryAttachedSound(player, 902);
    Playerai_StartPrimaryAttachedSound(player, 903);
    Test_Check(s_count == 4, "a new primary cue ends the old one");
    expect_at(0, 901, ACTOR_AT, 1.0f, "primary attached cue");
    expect_at(1, 902, ACTOR_AT, 1.0f, "secondary attached cue");
    expect_stop(2, 901, "the old primary stops");
    expect_at(3, 903, ACTOR_AT, 1.0f, "the new primary cue");
    Test_Check(!G_SoundPlaying(901) && G_SoundPlaying(902) && G_SoundPlaying(903),
               "what plays after the swap");

    g_world.frozen = 1;
    Playerai_StartPrimaryAttachedSound(player, 904);
    g_world.frozen = 0;
    g_gameSession.simFrozen = 1;
    Playerai_StartSecondaryAttachedSound(player, 905);
    g_gameSession.simFrozen = 0;
    Test_Check(s_count == 4, "a frozen world and a paused clock start nothing");

    clear_log();
    Player_ReleaseObjectHandles(player);
    Test_Check(s_count == 2 && player->firstHandle == 0 && player->startupSoundNode == 0,
               "a reset drops both voices");
    expect_stop(0, 903, "primary released");
    expect_stop(1, 902, "secondary released");
    Player_ReleaseObjectHandles(player);
    G_SoundStopAll();
    Test_Check(s_count == 2, "a second reset has nothing left to stop");
}

/* ---- contacts and explosions
 * ------------------------------------------------------------------------------------- */

typedef void (*Contact)(Shared_Particle *);

static Shared_Particle *fresh_particle(void) {
    fresh_player();
    Shared_Particle *particle = (Shared_Particle *)s_rig.particle.bytes;
    struct EffectEntry *effect = (struct EffectEntry *)s_rig.effect.bytes;
    memset(&s_rig.effect, 0, sizeof s_rig.effect);
    memset(&s_events, 0, sizeof s_events);
    for (int i = 0; i < 14; i++) {
        s_events.particles[i] = 0xFFFF;
        s_events.effects[i] = 0xFFFF;
        s_events.sounds[i] = (u16)(1000 + i);
    }
    particle->desc = effect;
    particle->flags = 0;
    particle->mode1 = 0;
    particle->mode2 = 0;
    g_world.batchSlotPool.resource = (void *)&s_events;
    g_currentActorInstance.typedHitPosition = ACTOR_AT;
    g_currentActorInstance.point = CAMERA_AT;
    g_currentActorInstance.actor = NULL;
    return particle;
}

static void surface_contacts(void) {
    static const struct {
        s32 contact;
        uint32_t cue;
    } typed[] = {{1, 1001}, {7, 1007}, {8, 1008}, {3, 1001}};
    for (size_t i = 0; i < sizeof typed / sizeof typed[0]; i++) {
        Shared_Particle *particle = fresh_particle();
        g_currentActorInstance.contactAuxValue = typed[i].contact;
        clear_log();
        Particle_HandleTypedContact(particle);
        Test_Check(s_count == 1, "a typed contact makes one sound");
        expect_at(0, typed[i].cue, ACTOR_AT, 1.0f, "typed contact cue and place");
    }
}

/* A hit of the level takes slot 3 at the place of the contact: a floor, a ceiling, a wall and a climbed wall. */
static void level_hits(void) {
    static const struct {
        s32 kind;
        u32 silencedBy; /* the descriptor flag that asks for no events of this kind */
    } hits[] = {{1, 0x20000000U}, {2, 0x20000000U}, {3, 0x10000000U}, {4, 0x10000000U}};
    for (size_t i = 0; i < sizeof hits / sizeof hits[0]; i++) {
        Shared_Particle *particle = fresh_particle();
        g_currentActorInstance.kind = hits[i].kind;
        clear_log();
        Particle_AnswerLevelHit(particle);
        Test_Check(s_count == 1, "a level hit makes one sound");
        expect_at(0, 1003, CAMERA_AT, 1.0f, "level hit cue and place");

        particle = fresh_particle();
        ((struct EffectEntry *)s_rig.effect.bytes)->flags = hits[i].silencedBy;
        clear_log();
        Particle_AnswerLevelHit(particle);
        expect_none("a particle without events of this kind stays silent");

        particle = fresh_particle();
        g_currentActorInstance.actor = &s_rig.other.actor;
        clear_log();
        Particle_AnswerLevelHit(particle);
        expect_none("a hit of an actor is no hit of the level");
    }
    Shared_Particle *particle = fresh_particle();
    g_currentActorInstance.kind = 5;
    clear_log();
    Particle_AnswerLevelHit(particle);
    expect_none("water is no hit of the level");
    particle = fresh_particle();
    s_events.sounds[3] = 0xFFFF;
    g_currentActorInstance.kind = 3;
    clear_log();
    Particle_AnswerLevelHit(particle);
    expect_none("a silent surface stays silent");
}

static ContactEffectStyle style(const void *data, size_t size) {
    ContactEffectStyle bits;
    memset(&bits, 0, sizeof bits);
    memcpy(&bits, data, size);
    return bits;
}

static void explosions_and_alerts(void) {
    const struct {
        s16 mode, cue;
    } clip = {0, 2100};
    const ContactEffectStyle clipBits = style(&clip, sizeof clip);
    float gains[3];

    for (int i = 0; i < 3; i++) {
        SharedPlayer *player = fresh_player();
        *(u8 *)&player->actor = 1;
        *(s32 *)s_rig.definition.bytes = 1;
        g_gameSettings.flags = i == 0 ? 0 : i == 1 ? 0x20 : 0x40;
        clear_log();
        Events_PlayClipEvent(NULL, &player->actor, 0, CAMERA_AT, clipBits);
        Test_Check(s_count == 1 && s_log[0].cue == 2100 && s_log[0].spatial,
                   "the explosion sounds once");
        Test_Check(s_log[0].position[0] == CAMERA_AT.x && s_log[0].position[2] == CAMERA_AT.z,
                   "where it happened");
        gains[i] = s_log[0].gain;
    }
    Test_Check(gains[0] != gains[1] && gains[1] != gains[2] && gains[0] != gains[2],
               "match options scale the blast");

    fresh_player();
    clear_log();
    g_gameSession.simFrozen = 1;
    Events_PlayClipEvent(NULL, NULL, 0, ACTOR_AT, clipBits);
    expect_none("a paused clock holds the explosion back");
    g_gameSession.simFrozen = 0;
    Events_PlayClipEvent(NULL, NULL, 0, ACTOR_AT, clipBits);
    Test_Check(s_count == 1, "an explosion with no actor still sounds");

    const struct {
        s32 first, second;
    } flat = {2555, 0};
    clear_log();
    Events_StopClipEvent(NULL, NULL, 0, ACTOR_AT, style(&flat, sizeof flat));
    Test_Check(s_count == 1, "one flat cue");
    expect_flat(0, 2555, "the flat clip event");

    /* The flag alert reaches the teams whose bit the watcher holds. */
    for (s32 team = 0; team < 3; team++) {
        const struct {
            s16 half, value;
            s32 team;
        } alert = {0, 720, team};
        SharedPlayer *player = fresh_player();
        *(u8 *)&player->actor = 1;
        *(s32 *)s_rig.definition.bytes = 0;
        player->actor.behavior.handle = 2; /* the bit of team 1 */
        clear_log();
        Events_PlayTeamClip(NULL, &player->actor, 0, ACTOR_AT, style(&alert, sizeof alert));
        Test_Check(s_count == (team == 1), "only the watched team is alerted");
        if (team == 1) {
            Test_Check(s_log[0].cue == 720 && s_log[0].spatial, "the alert cue");
        }
    }
}

/* ---- movement
 * ----------------------------------------------------------------------------------------------------
 */

static void landing_and_jump(void) {
    for (int water = 0; water < 2; water++) {
        SharedPlayer *player = fresh_player();
        player->actor.motionState = water ? 0x8000 : 0;
        player->actor.position1.y = -10.0f;
        clear_log();
        Player_AbsorbImpact(player, &player->actor);
        Test_Check(s_count == 1, "one landing sound");
        expect_at(0, water ? 730 : 732, ACTOR_AT, 1.0f, "landing cue by surface");
    }

    static const uint32_t shouts[] = {6305, 6505, 6405};
    for (s32 skin = 0; skin < 3; skin++) {
        SharedPlayer *player = fresh_player();
        Test_Roles(ROLES_FRAG_TAG);
        G_MonkeyMark(s_record);
        g_gameSettings.counters.m_nFragTagSkin = skin;
        clear_log();
        Player_BeginJump(player, (struct LevelActor *)&player->actor);
        Test_Check(s_count == 1, "one tagged jump shout");
        expect_at(0, shouts[skin], ACTOR_AT, 1.0f, "jump shout by tag skin");
        G_MonkeyFree(s_record);
        Player_BeginJump(player, (struct LevelActor *)&player->actor);
        Test_Check(s_count == 1, "an untagged jump is silent");
    }
}

/* A monkey that jumps or presses the weapon button over and over calls once in two seconds. */
static void frag_tag_call_gap(void) {
    static const uint32_t calls[] = {6305, 6505, 6405};
    for (s32 skin = 0; skin < 3; skin++) {
        SharedPlayer *player = fresh_player();
        Test_Roles(ROLES_FRAG_TAG);
        G_MonkeyMark(s_record);
        g_gameSettings.counters.m_nFragTagSkin = skin;
        player->controller = 0;
        memset(&s_rig.attack, 0, sizeof s_rig.attack);
        clear_log();
        /* Four seconds of a jump and a press in every authored frame. */
        for (int frame = 0; frame < 2 * FRAGTAG_CALL_GAP_FRAMES; frame++, g_gameLoopFrameCount++) {
            Player_BeginJump(player, (struct LevelActor *)&player->actor);
            player->actionFlags = 0x2000;
            Weapon_UpdateIdleWeaponSelection((struct LevelActor *)&player->actor, &s_rig.attack);
        }
        Test_Check(s_count == 2 && s_log[0].cue == calls[skin] && s_log[1].cue == calls[skin],
                   "four seconds of jumps and presses give two calls");

        clear_log();
        Weapon_UpdateIdleWeaponSelection((struct LevelActor *)&player->actor, &s_rig.attack);
        Test_Check(s_count == 1, "the weapon button calls once the gap is over");
        g_gameLoopFrameCount += FRAGTAG_CALL_GAP_FRAMES - 1;
        Player_BeginJump(player, (struct LevelActor *)&player->actor);
        Test_Check(s_count == 1, "a jump within the gap of a press is silent");
        player->playerIndex = 1;
        Player_BeginJump(player, (struct LevelActor *)&player->actor);
        Test_Check(s_count == 2, "each player has a gap of its own");

        /* A round start sets the count back, and the first call of the round comes a moment after the last one's frame. */
        g_gameLoopFrameCount += 1;
        Player_BeginJump(player, (struct LevelActor *)&player->actor);
        Test_Check(s_count == 2, "the gap still holds");
        FragTag_CallsReset();
        Player_BeginJump(player, (struct LevelActor *)&player->actor);
        Test_Check(s_count == 3, "a new round holds no call of the round before");
    }
}

static void water_exit(void) {
    for (int shallow = 0; shallow < 2; shallow++) {
        SharedPlayer *player = fresh_player();
        player->actor.motionState = shallow ? 1 : 0;
        player->stateTime = 3.0f;
        player->verticalSpeed = 0.0f;
        player->movementSpeed = 0.0f;
        player->soundTime = 0.0f;
        g_frameElapsedTime = 1.0f;
        clear_log();
        Player_UpdateFloatingState(player, &player->actor, g_frameElapsedTime);
        Test_Check(s_count == 1 && s_requestedState == (shallow ? 2U : 10U),
                   "leaving the water sounds once");
        expect_at(0, 734, ACTOR_AT, 1.0f, "the splash of leaving the water");
    }
}

static SharedPlayer *footstep_player(s32 slot, u32 surface) {
    SharedPlayer *player = fresh_player();
    g_gameSettings.local = 1;
    player->slot = slot;
    player->actor.motionState = (s32)(0x100U | surface);
    player->stick = 0.0f;
    player->turnAccumulator = 0.0f;
    player->pitchInput = 0.0f;
    player->pitch = 0.0f;
    player->kickPitch = 0.0f;
    player->zoomed = 1;
    player->jumpDelay = 0.0f;
    player->strideSign = 1.0f;
    player->strideRoll = 0.0f;
    player->liftInput = 1.0f;
    player->strafe = 0.0f;
    player->movementSpeed = 4.0f;
    player->sideSpeed = 0.0f;
    player->stateTime = g_playerClimbStridePeriod + 1.0f;
    return player;
}

static uint32_t footstep(s32 slot, u32 surface) {
    SharedPlayer *player = footstep_player(slot, surface);
    clear_log();
    Player_UpdateSwimmingState(player, (struct LevelActor *)&player->actor, g_frameElapsedTime);
    Test_Check(s_count == 1, "one footstep per stride");
    expect_at(0, s_log[0].cue, ACTOR_AT, 1.0f, "a footstep sounds at the climber");
    return s_log[0].cue;
}

static void footsteps(void) {
    static const u32 surfaces[] = {0x200, 0x400, 0x800};
    static const s32 entries[] = {11, 12, 13};
    for (int i = 0; i < 3; i++) {
        const uint32_t marked = footstep(entries[i], 0);
        for (s32 slot = 1; slot <= 14; slot++) {
            Test_Check(footstep(slot, surfaces[i]) == marked,
                       "a marked surface sounds the same for every character");
        }
    }
    SharedPlayer *player = footstep_player(3, 0);
    Test_Roles(ROLES_FRAG_TAG);
    G_MonkeyMark(s_record);
    clear_log();
    Player_UpdateSwimmingState(player, (struct LevelActor *)&player->actor, g_frameElapsedTime);
    expect_none("the tagged player takes silent steps");
    player = footstep_player(3, 0);
    g_gameSettings.local = 0;
    clear_log();
    Player_UpdateSwimmingState(player, (struct LevelActor *)&player->actor, g_frameElapsedTime);
    expect_none("single player takes silent steps");
}

/* ---- characters and match events
 * --------------------------------------------------------------------------------- */

static void character_voices(void) {
    static const s32 offsets[] = {0,   1100, 200,  300,  1200, 100,  600, 900, 800,
                                  700, 500,  1600, 1700, 1800, 1900, 700, 1800};
    for (s32 character = 0; character < 17; character++) {
        SharedPlayer *player = fresh_player();
        s_record->character = (s8)character;
        player->actionState = 2;
        clear_log();
        Player_ApplyPlayerDamage(player, NULL, 200, 0, 0);
        Test_Check(s_count == 1, "a hit makes one pain cry");
        expect_at(0, (uint32_t)(5005 + offsets[character]), ACTOR_AT, 1.0f,
                  "pain cry by character");
        Player_ApplyPlayerDamage(player, NULL, 200, 0, 0);
        Test_Check(s_count == 1, "a cry already playing is not restarted");
        s_random = 0;
        G_SoundStopAll();
        clear_log();
        Player_ApplyPlayerDamage(player, NULL, 200, 0, 0);
        expect_none("some hits are silent");

        player->health = 100;
        clear_log();
        Player_ApplyPlayerDamage(player, NULL, 200, 0, 0);
        Test_Check(s_count == 2, "a death plays the cry and the sting");
        expect_at(0, (uint32_t)(5015 + offsets[character]), ACTOR_AT, 1.0f,
                  "death cry by character");
        expect_flat(1, 530, "the death sting");
        Player_ApplyPlayerDamage(player, NULL, 200, 0, 0);
        Test_Check(s_count == 2, "the dead die once");
    }
    for (int which = 0; which < 3; which++) {
        for (s32 skin = 0; skin < 3; skin++) {
            static const s32 tagged[] = {1300, 1500, 1400};
            SharedPlayer *player = fresh_player();
            player->actor.type = (u16)g_playerSpecialModelIds[which];
            g_gameSettings.counters.m_nFragTagSkin = skin;
            const s32 offset = which == 0 ? 400 : which == 1 ? 1000 : tagged[skin];
            Test_Check(Playerai_SelectCharacterSound(player, 5005) == 5005 + offset,
                       "special model voice");
        }
    }
}

static void match_events(void) {
    /* The flag carrier dies: the flag alert, the cry and the sting. */
    SharedPlayer *player = fresh_player();
    player->actionState = 2;
    player->health = 100;
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    Test_Check(G_FlagClaim(s_record), "the player takes the flag");
    g_gameSettings.local = 1;
    memset(player->ammo, 0, sizeof player->ammo);
    memset(&s_rig.other, 0, sizeof s_rig.other);
    g_fragTagObjectiveActor = (void *)&s_rig.other;
    clear_log();
    Player_ApplyPlayerDamage(player, NULL, 200, 0, 0);
    Test_Check(s_count == 3 && !G_FlagIsCarried(),
               "the carrier's death returns the flag");
    expect_flat(0, 720, "flag returned alert");
    expect_at(1, 5015, ACTOR_AT, 1.0f, "carrier death cry");
    expect_flat(2, 530, "death sting");
    g_fragTagObjectiveActor = NULL;

    for (int mode = 0; mode < 3; mode++) {
        for (int selection = 998; selection < 1000; selection++) {
            fresh_player();
            clear_log();
            Scene_SetSelection(&g_world, selection, mode);
            Test_Check(s_count == (mode == 2 && selection != 999), "only a real transition sounds");
            if (s_count != 0) {
                expect_flat(0, 540, "transition cue");
            }
        }
    }
    g_world.frozen = 0;

    static const struct {
        s16 id;
        uint32_t sound, announce;
    } pickups[] = {{5001, 0, 0}, {3014, 3500, 0}, {1722, 3560, 0}, {1704, 1, 299}};
    for (size_t i = 0; i < sizeof pickups / sizeof pickups[0]; i++) {
        player = fresh_player();
        PickupHeader head = {0};
        head.id = pickups[i].id;
        clear_log();
        Pickup_ShowFeedback(player, &head);
        Test_Check(s_count == (pickups[i].sound != 0) + (pickups[i].announce != 0),
                   "a pickup plays the cues of its look");
        if (pickups[i].sound != 0) {
            expect_at(0, pickups[i].sound, ACTOR_AT, 1.0f, "pickup cue at the player");
        }
        if (pickups[i].announce != 0) {
            expect_flat(s_count - 1, pickups[i].announce, "pickup announcement");
        }
    }

    const s32 hook = g_gameplaySoundTable[0].hook;
    for (s32 cue = 0; cue < 2; cue++) {
        player = fresh_player();
        g_gameplaySoundTable[0].hook = cue * 740;
        clear_log();
        Events_PostGameplayMessage(NULL, &player->actor, 0, ACTOR_AT,
                                   style(&(s32){0}, sizeof(s32)));
        Test_Check(s_count == cue, "a message plays its hook cue when it has one");
        if (cue != 0) {
            expect_flat(0, 740, "message cue");
        }
    }
    g_gameplaySoundTable[0].hook = hook;
}

/* ---- determinism matrix
 * ------------------------------------------------------------------------------------------ */

enum { RATES = 4, KINDS = 3, SECONDS = 4 };
/* The stride table holds -1, no sound, at this entry. */
enum { SILENT_STEP_SLOT = 10 };

static const int TICK_RATES[RATES] = {37, 60, 144, 984};

/* One climber, one wader and one swimmer, each for four seconds of thirty units. */
static uint64_t movement_run(int kind, int rate, s32 slot) {
    SharedPlayer *player = footstep_player(slot, 0);
    g_gameSettings.local = 1;
    player->soundTime = 0.0f;
    player->verticalSpeed = 6.0f;
    g_frameElapsedTime = 30.0f / (float)rate;
    if (kind == 0) {
        player->stateTime = 0.0f;
    } else {
        player->stateTime = 0.0f;
        player->movementSpeed = 2.0f;
        player->liftInput = 0.0f;
        player->actor.motionState = kind == 1 ? 0x2000 : 0x1000;
    }
    clear_log();
    for (int tick = 0; tick < rate * SECONDS; tick++) {
        s_tick = (uint32_t)tick;
        player->actor.position0.x = ACTOR_AT.x + (float)tick / (float)rate;
        if (kind == 0) {
            player->actor.motionState = 0x100;
            player->movementSpeed = 4.0f;
            player->stateTime += g_frameElapsedTime;
            Player_UpdateSwimmingState(player, (struct LevelActor *)&player->actor, g_frameElapsedTime);
        } else if (kind == 1) {
            Player_UpdateWadingState(player, &player->actor, g_frameElapsedTime);
        } else {
            Player_UpdateFloatingState(player, &player->actor, g_frameElapsedTime);
        }
    }
    Test_Check((s_count > 0) == (slot != SILENT_STEP_SLOT) && s_count < rate * SECONDS / 4,
               "a movement sounds now and then, unless the character has no step sound");
    return log_digest();
}

static void cue_tour(void) {
    dry_fire_of_every_weapon();
    fire_and_charge();
    attached_cues_and_round_reset();
    surface_contacts();
    level_hits();
    explosions_and_alerts();
    landing_and_jump();
    frag_tag_call_gap();
    water_exit();
    footsteps();
    character_voices();
    match_events();
}

static void determinism_matrix(void) {
    static const int fills[] = {0xA5, 0x5A};
    uint64_t digest[2][KINDS][RATES];
    uint64_t other[2];
    for (int run = 0; run < 2; run++) {
        fresh_run(fills[run]);
        for (int kind = 0; kind < KINDS; kind++) {
            int cues = 0;
            for (int rate = 0; rate < RATES; rate++) {
                digest[run][kind][rate] = movement_run(kind, TICK_RATES[rate], 3);
                if (rate == 0) {
                    cues = s_count;
                }
                Test_Check(s_count == cues, "movement cues keep their own cadence, not the tick rate");
            }
        }
        other[run] = movement_run(0, TICK_RATES[1], SILENT_STEP_SLOT);
    }
    Test_Check(memcmp(digest[0], digest[1], sizeof digest[0]) == 0 && other[0] == other[1],
               "poisoned fresh runs emit identical cues");
    for (int a = 0; a < KINDS * RATES; a++) {
        for (int b = a + 1; b < KINDS * RATES; b++) {
            Test_Check((&digest[0][0][0])[a] != (&digest[0][0][0])[b],
                       "another movement or rate emits other cues");
        }
    }
    Test_Check(other[0] != digest[0][0][1],
               "the character with no step sound climbs in silence");
}

int main(int argc, char **argv) {
    fresh_run(0xA5);
    if (argc == 3 && strcmp(argv[1], "probe-stride") == 0) {
        printf("slot %s cue %u\n", argv[2], footstep((s32)strtol(argv[2], NULL, 10), 0));
        return 0;
    }
    cue_tour();
    clear_log();
    const uint64_t first = s_runDigest;
    fresh_run(0x5A);
    cue_tour();
    clear_log();
    Test_Check(s_runDigest == first, "every cue of the tour is the same in either poison");
    determinism_matrix();
    puts("game_sound_cues_determinism: ok");
    return 0;
}
