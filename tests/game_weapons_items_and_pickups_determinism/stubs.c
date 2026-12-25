/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The sound, drawing, animation and level services the units under test call. Each only records
 * what it was asked. The unit includes no game header: the signatures below follow the calling
 * convention of the game's own. */
#include "det.h"

#include <stdbool.h>

typedef struct StubVector {
    float x, y, z;
} StubVector;

typedef struct StubQuaternion {
    float x, y, z, w;
} StubQuaternion;

static Det s_log;
static int s_count[STUB_CALL_KINDS];
static int64_t s_last[STUB_CALL_KINDS];
static int32_t s_item;
static float s_aspect = 1.0f;
static uint32_t s_random;

static void heard(StubCall call, int64_t value) {
    s_count[call]++;
    s_last[call] = value;
    Det_Int(&s_log, (int64_t)call);
    Det_Int(&s_log, value);
}

void Stub_Reset(void) {
    s_log = Det_Begin();
    memset(s_count, 0, sizeof s_count);
    memset(s_last, 0, sizeof s_last);
    s_item = 0;
    s_aspect = 1.0f;
    s_random = 1u;
}

int Stub_Count(StubCall call) {
    return s_count[call];
}

int64_t Stub_Last(StubCall call) {
    return s_last[call];
}

uint64_t Stub_Digest(void) {
    return s_log.hash;
}

void Stub_SetItem(int32_t item) {
    s_item = item;
}

void Stub_SetAspect(float square) {
    s_aspect = square;
}

static int32_t next_random(void) {
    s_random = (s_random * 1103515245u) + 12345u;
    return (int32_t)((s_random >> 16u) & 0x7FFFu);
}

int32_t Graphu64_NextRandom(void) {
    return next_random();
}

int32_t Graphu64_NextEventRandom(void) {
    return next_random();
}

uint32_t G_SoundFlat(uint32_t cue) {
    heard(STUB_SOUND, (int64_t)cue);
    return 0;
}

uint32_t G_SoundAt(uint32_t cue, StubVector position, intptr_t owner) {
    (void)position;
    (void)owner;
    heard(STUB_SOUND, (int64_t)cue);
    return 0;
}

bool G_SoundPlaying(uint32_t cue) {
    (void)cue;
    return false;
}

void Playerai_StartSecondaryAttachedSound(void *player, int32_t sound) {
    (void)player;
    heard(STUB_SOUND, sound);
}

int32_t Playerai_SelectCharacterSound(void *player, int32_t sound) {
    (void)player;
    return sound;
}

int32_t Actor_RequestActorState(void *actor, void *controller, int32_t action) {
    (void)actor;
    (void)controller;
    heard(STUB_ACTOR_STATE, action);
    return 1;
}

void Player_SetPlayerState(void *player, void *source, int32_t state) {
    (void)player;
    (void)source;
    heard(STUB_PLAYER_STATE, state);
}

void Playerai_HandlePlayerDeath(void *player, void *attacker, int32_t damage_flags, int32_t kind) {
    (void)player;
    (void)attacker;
    (void)damage_flags;
    heard(STUB_DEATH, kind);
}

void Player_PostKillMessages(void *victim, void *killer, void *packet) {
    (void)victim;
    (void)killer;
    (void)packet;
}

void Player_PlacePlayerForRound(void *player) {
    (void)player;
    heard(STUB_PLACE_PLAYER, 0);
}

void CScene_StartEventClips(void *world, void *pool, int32_t event, StubVector position,
                            float height, float strength) {
    (void)world;
    (void)pool;
    (void)event;
    (void)position;
    (void)height;
    (void)strength;
}

int Cinema_IsSequenceActive(void) {
    return 0;
}

int Cinema_IsSequenceInWindow(void) {
    return 0;
}

int32_t Playerai_IsRoundEndState(void *player) {
    (void)player;
    return 0;
}

int IsModeThirteen(void) {
    return 0;
}

int ContPad_NativeWeaponWheelHeld(const void *player) {
    (void)player;
    return 0;
}

void Control_SetProfileMode(void *controller, int32_t mode) {
    (void)controller;
    (void)mode;
}

void Playerai_InitializeMovementAndAim(void *player) {
    (void)player;
}

void Playerai_UpdateHeldWeaponModel(void *player) {
    (void)player;
}

StubQuaternion Gobjinst_BuildActorAimQuaternion(void *actor) {
    (void)actor;
    const StubQuaternion identity = {0.0f, 0.0f, 0.0f, 1.0f};
    return identity;
}

int use_hd_actor_weapon_models(int computer, int players) {
    (void)computer;
    (void)players;
    return 1;
}

void Player_GetPlayerViewTranslation(void *player, float *origin) {
    (void)player;
    origin[0] = 0.0f;
    origin[1] = 0.0f;
    origin[2] = 0.0f;
}

int32_t Particle_SpawnEffectGroup(void *system, void *source, void *owner, int32_t *count,
                                  void *target, int32_t kind, StubVector velocity,
                                  StubQuaternion rotation, StubVector position, StubVector *aim,
                                  int32_t mode, int32_t flags) {
    (void)system;
    (void)source;
    (void)owner;
    (void)count;
    (void)target;
    (void)velocity;
    (void)rotation;
    (void)position;
    (void)aim;
    (void)mode;
    (void)flags;
    heard(STUB_PARTICLE, kind);
    return 0;
}

int32_t InstHdr_GetActorType(void *prop) {
    (void)prop;
    return s_item;
}

void Scene_SetLevelRecordStateBit(void *world, void *object, int32_t enabled) {
    (void)world;
    (void)object;
    heard(STUB_LEVEL_BIT, enabled);
}

void Link_DispatchObjectLinks(void *key, int32_t flags, void *actor) {
    (void)key;
    (void)actor;
    heard(STUB_LINKS, flags);
}

float Hud_TextAspectScale(void) {
    return s_aspect;
}

int32_t OnScreen_StartMoverScript(void *widget, int32_t *script) {
    (void)widget;
    (void)script;
    heard(STUB_DRAW, -1);
    return 0;
}

static int64_t float_bits(float value) {
    uint32_t bits = 0;
    memcpy(&bits, &value, sizeof bits);
    return (int64_t)bits;
}

int32_t OnScreen_DrawSpriteResource(int32_t resource, int32_t index, float x, float y,
                                    float scale_x, float scale_y, int32_t scaled, uint32_t rgba) {
    (void)index;
    (void)scaled;
    (void)rgba;
    heard(STUB_DRAW, resource);
    heard(STUB_DRAW, float_bits(x));
    heard(STUB_DRAW, float_bits(y));
    heard(STUB_DRAW, float_bits(scale_x));
    heard(STUB_DRAW, float_bits(scale_y));
    return 0;
}

void OnScreen_DrawSpriteNumber(int32_t value, float x, float y, float size, float scale_y, int32_t,
                               int32_t, int32_t, uint32_t) {
    heard(STUB_DRAW, value);
    heard(STUB_DRAW, float_bits(x));
    heard(STUB_DRAW, float_bits(y));
    heard(STUB_DRAW, float_bits(size));
    heard(STUB_DRAW, float_bits(scale_y));
    /* The bottom edge of the glyphs. */
    heard(STUB_DRAW, float_bits(y + size));
}
