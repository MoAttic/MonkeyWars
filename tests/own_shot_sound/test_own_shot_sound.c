/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A player hears the own weapon in the middle and at full volume, and the weapon of any other fighter at its place. The real
 * spawn of effects, the real loops and events of particles, the real animation events of a weapon and the real event layer
 * run over a small effect pack. The mixer is a stand in that keeps the gain and the pan of each voice. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "SYSTEM/CONTACT_EFFECT.H"
#include "SYSTEM/LIST.H"
#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "motech/status.h"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "test_check.h"
#include "qcommon/com_seat.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

extern void Particle_SpawnChildEffect(Shared_Particle *shot, s32 kind, s32 space, s32 flags);
extern void Particle_PlayAttachedSound(void *particle, s32 cue);
extern void Particle_DispatchSpatialContactEvents(void *particle);
extern void Particle_DispatchParticleContactEvents(void *particle);
extern void Events_PlayClipEvent(void *source, void *target, s32 event, CVector3 place, ContactEffectStyle style);
extern void Barrel_SetLoopingSound(void *actor, void *state, s32 cue);

enum { CUE = 7, OTHER_CUE = 8, VOICES = 64, POOL = 128, OF_PLAYER = 0x300000, KIND_ACTOR = 1, KIND_PARTICLE = 2 };

/* The effects of the pack, in the order of their kinds. */
enum { LOOP = 95, BLAST = 1016, FLASH = 1067, SHOT = 1075, FLIES_ON = 1086, EFFECTS = 5 };

static const CVector3 MUZZLE = {500.0f, 0.0f, 100.0f}, FAR_AWAY = {-1500.0f, 0.0f, 900.0f};

/* ---- the mixer ---- */
static struct {
    bool live;
    float gain, pan;
} s_voices[VOICES];
static int s_last;

int S_PlayCue(const char *path, uint32_t class, float gain, float pan, bool loop, const S_VoiceStart *start) {
    (void)path, (void)class, (void)loop, (void)start;
    Test_Check(s_last + 1 < VOICES, "the test has a voice left");
    s_voices[++s_last].live = true;
    s_voices[s_last].gain = gain;
    s_voices[s_last].pan = pan;
    return s_last;
}
bool S_VoiceActive(int voice) { return s_voices[voice].live; }
int S_VoiceGain(int voice, float gain) { return s_voices[voice].gain = gain, MOTECH_OK; }
int S_VoicePan(int voice, float pan) { return s_voices[voice].pan = pan, MOTECH_OK; }
int S_VoicePitch(int voice, float pitch) { return (void)voice, (void)pitch, MOTECH_OK; }
int S_VoiceStop(int voice, uint32_t release) { return (void)release, s_voices[voice].live = false, MOTECH_OK; }

static int read_table(const MoTechHost *host, const char *path, void **data, size_t *size) {
    static char table[] = "{\"cues\":["
                          "{\"id\":7,\"path\":\"a\",\"gain\":1,\"loop\":true,\"loop_start\":0,\"loop_end\":64,\"cents\":0,"
                          "\"swing_base\":0,\"swing_reach\":0,\"falloff\":2,\"release_us\":0,\"priority\":9},"
                          "{\"id\":8,\"path\":\"b\",\"gain\":1,\"loop\":false,\"loop_start\":0,\"loop_end\":0,\"cents\":0,"
                          "\"swing_base\":0,\"swing_reach\":0,\"falloff\":2,\"release_us\":0,\"priority\":9}],\"tracks\":[]}";
    (void)host, (void)path;
    *data = table;
    *size = sizeof table - 1;
    return MOTECH_OK;
}
static void keep_table(const MoTechHost *host, void *data) { (void)host, (void)data; }
static const MoTechHost s_host = {.pack_read = read_table, .pack_free = keep_table};

/* ---- the effect pack ---- */
enum { GENERAL = 0x000, IMPACT = 0x040, ZEROES = 0x140, RECORDS = 0x200 };
static _Alignas(8) u8 s_records[RECORDS];
static struct {
    s32 header, count;
    EffectEntry entries[EFFECTS];
} s_entries = {.count = EFFECTS};
static struct {
    s32 header, count;
    u32 keys[EFFECTS];
} s_keys = {.count = EFFECTS, .keys = {LOOP, BLAST, FLASH, SHOT, FLIES_ON}};
static void *s_pack[3] = {s_records, &s_keys, &s_entries};

void *GetPackSection(void *table, s32 index) { return ((void **)table)[index]; }
void Textload_LocateTextureResource(u32 *bits, s32 texture) { (void)bits, (void)texture; }

static void fill_pack(void) {
    static const u8 hits[EFFECTS] = {1, 0, 0, 1, 1}; /* a shot hits actors, a blast and a flash do not */
    struct EffectParams *general = (struct EffectParams *)&s_records[GENERAL];
    *general = (struct EffectParams){.lifeBase = 100, .chance = 100, .groupMode = 3, .countBase = 1, .attachmentMode = 6};
    struct Shared_ParticleEvents *events = (struct Shared_ParticleEvents *)&s_records[IMPACT];
    memset(events, 0xFF, sizeof *events);
    events->sounds[10] = OTHER_CUE; /* where it ends */
    events->sounds[11] = OTHER_CUE; /* while it flies */
    for (int i = 0; i < EFFECTS; ++i)
        s_entries.entries[i] = (EffectEntry){
            .ribbonId = -1, .lightId = -1, .playerMask = 3, .sound = CUE, .instanceBehavior = hits[i], .impactRef = IMPACT,
            .offsetRef = ZEROES, .rotationRef = ZEROES, .scaleRef = ZEROES, .directionRef = ZEROES, .sineWaveRef = ZEROES,
            .physicsRef = ZEROES, .colorRef = ZEROES, .generalRef = GENERAL};
}

/* ---- the match: the first player is heard through a seat of this machine, the second one is a bot ---- */
static SharedPlayer s_players[2];
static float s_full; /* the gain of a cue that does not fade */

static void fill_pool(EffectSystem *pool) {
    memset(pool, 0, sizeof *pool);
    List_InitializeIntrusive(&pool->free, offsetof(Shared_Particle, last), offsetof(Shared_Particle, next));
    List_InitializeIntrusive(&pool->groups, offsetof(Shared_Particle, drawLast), offsetof(Shared_Particle, groupNext));
    for (int i = 0; i < 3; ++i)
        List_InitializeIntrusive(&pool->lists[i], offsetof(Shared_Particle, last), offsetof(Shared_Particle, next));
    for (int i = 0; i < POOL; ++i) {
        pool->effects[i].inst.kind = KIND_PARTICLE;
        List_AppendIntrusive(&pool->free, &pool->effects[i]);
    }
    pool->resource = (void *)s_pack;
}

static void fresh_match(void) {
    static const float head[3] = {0.0f, 0.0f, 0.0f}, north[3] = {0.0f, 0.0f, 1.0f};
    G_SoundStopAll();
    memset(s_voices, 0, sizeof s_voices);
    s_last = 0;
    fill_pool(&g_world.batchSlotPool);
    memset(s_players, 0, sizeof s_players);
    for (int i = 0; i < 2; ++i) {
        LevelActor *parts[2] = {&s_players[i].actor, &s_players[i].weapon};
        for (int part = 0; part < 2; ++part) {
            parts[part]->kind = KIND_ACTOR;
            parts[part]->flags = OF_PLAYER;
            parts[part]->behavior.animation = &s_players[i];
            parts[part]->position0 = MUZZLE;
        }
    }
    Test_Check(S_EventsAttach(&s_host, COM_SEAT_MAX) == MOTECH_OK, "the event layer attaches");
    S_ListenerSet(0, head, north);
    S_ListenerBody(0, (intptr_t)&s_players[0]);
    Test_Check(G_SoundFlat(CUE) != 0, "a flat cue plays");
    s_full = s_voices[s_last].gain;
}

static void expect_centered(const char *what) { Test_Check(s_voices[s_last].pan == 0.0f && s_voices[s_last].gain == s_full, what); }
static void expect_placed(const char *what) { Test_Check(fabsf(s_voices[s_last].pan) > 0.5f, what); }

/** Checks the last voice: the own one of the listener is centered and that of the bot is placed. */
static void expect_of(int player, const char *what) {
    if (player == 0)
        expect_centered(what);
    else
        expect_placed(what);
}

/** Fires an effect from a player and tells which one it is. It must be heard. */
static Shared_Particle *fire(SharedPlayer *player, s32 kind) {
    const CVector3 still = {0.0f, 0.0f, 0.0f};
    const CQuatern ahead = {0.0f, 0.0f, 0.0f, 1.0f};
    const int before = s_last;
    Test_Check(Particle_SpawnEffectGroup(&g_world.batchSlotPool, player, player, NULL, NULL, kind, still, ahead, MUZZLE, NULL, 0, 1) == 1,
               "a shot spawns its one effect");
    Test_Check(s_last == before + 1, "and is heard once");
    return g_world.batchSlotPool.last;
}

/** Spawns a child of a shot, as its hits and its flight do. It must be heard. */
static Shared_Particle *spawn_child(Shared_Particle *shot, s32 kind) {
    const int before = s_last;
    Particle_SpawnChildEffect(shot, kind, 0, 1);
    Test_Check(s_last == before + 1, "a child is heard once");
    Shared_Particle *child = g_world.batchSlotPool.last;
    Test_Check(child->source == shot && child->owner == shot->owner, "and comes from the shot of its fighter");
    return child;
}

/* ---- the cases ---- */
static void shots_and_flashes(void) {
    for (int player = 0; player < 2; ++player) {
        fresh_match();
        fire(&s_players[player], SHOT);
        expect_of(player, "a shot is centered for its shooter alone");
        fire(&s_players[player], FLASH);
        expect_of(player, "and so is the flash of a muzzle, which hits nobody");
    }
}

static void children(void) {
    for (int player = 0; player < 2; ++player) {
        fresh_match();
        Shared_Particle *shot = fire(&s_players[player], SHOT);
        spawn_child(shot, FLIES_ON);
        expect_of(player, "a child that flies on is still the shot");
        spawn_child(shot, BLAST);
        expect_placed("a blast is heard where the shot landed, also by its shooter");
    }
}

/* The loop of a projectile follows it with G_SoundMove, and the next placing of the voices reads it back. */
static void loops_in_flight(void) {
    for (int player = 0; player < 2; ++player) {
        fresh_match();
        Shared_Particle *loops[2] = {fire(&s_players[player], LOOP), NULL};
        expect_of(player, "a loop that starts with its projectile");
        loops[1] = spawn_child(fire(&s_players[player], SHOT), LOOP);
        expect_of(player, "a loop of a child");
        for (int i = 0; i < 2; ++i) {
            const uint32_t voice = loops[i]->sound;
            Test_Check(voice != 0, "the projectile keeps its loop");
            G_SoundMove(voice, FAR_AWAY);
            S_EventsUpdate();
            const float pan = s_voices[voice].pan, gain = s_voices[voice].gain;
            if (player == 0)
                Test_Check(pan == 0.0f && gain == s_full, "it stays centered however far it flies");
            else
                Test_Check(fabsf(pan) > 0.5f && gain < s_full, "it moves with the shot of the bot");
        }
        Shared_Particle *steered = fire(&s_players[player], SHOT);
        Particle_PlayAttachedSound(steered, OTHER_CUE);
        expect_of(player, "a loop its steering starts later");
    }
}

static void flight_and_end(void) {
    for (int player = 0; player < 2; ++player) {
        fresh_match();
        Shared_Particle *shot = fire(&s_players[player], SHOT);
        Particle_DispatchSpatialContactEvents(shot);
        expect_of(player, "the cue of the flight belongs to the shot");
        Particle_DispatchParticleContactEvents(shot);
        expect_placed("the cue of its end belongs to the place");
        Particle_DispatchSpatialContactEvents(spawn_child(shot, BLAST));
        expect_placed("a fire where it landed burns at its place");
    }
}

static void world_effects(void) {
    static LevelActor turret;
    fresh_match();
    turret.kind = KIND_ACTOR;
    fire((SharedPlayer *)&turret, SHOT);
    expect_placed("the shot of a turret is placed");
}

/* The reload and pump clips of the weapon before the eye come from its animation. */
static void weapon_animation(void) {
    const struct {
        s16 mode, cue;
    } clip = {0, OTHER_CUE};
    ContactEffectStyle style;
    memset(&style, 0, sizeof style);
    memcpy(&style, &clip, sizeof clip);
    for (int player = 0; player < 2; ++player) {
        fresh_match();
        LevelActor *weapon = &s_players[player].weapon, *body = &s_players[player].actor;
        Events_PlayClipEvent(weapon, weapon, 0, MUZZLE, style);
        expect_of(player, "a clip of the weapon in the hands");
        Barrel_SetLoopingSound(weapon, &weapon->behavior, CUE);
        expect_of(player, "a loop of the weapon in the hands");
        Events_PlayClipEvent(body, body, 0, MUZZLE, style);
        expect_placed("a clip of the body stays at its place");
    }
}

int main(void) {
    fill_pack();
    shots_and_flashes();
    children();
    loops_in_flight();
    flight_and_end();
    world_effects();
    weapon_animation();
    puts("own_shot_sound: ok");
    return 0;
}
