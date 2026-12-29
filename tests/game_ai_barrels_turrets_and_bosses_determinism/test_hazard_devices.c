/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Devices that blow up. A damageable device idles, takes hits through its damage stages and blasts
 * once at zero health, and its blast links reach the next device of a row. A breakable burns a fuse
 * from the first contact to its blast. The real units, state tables and state requests run. The
 * test stands in for the level links that pass a blast on. */
#include <string.h>

#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/OBJRECAT30.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "harness.h"

extern void DamageAI_InitializeDispatch(LevelActor *source, struct Dest *dest);
extern void DamageAI_RequestCurrentActorState(LevelActor *actor, struct Dest *behavior);
extern void DamageAI_ApplyHitEuropeanExtended(LevelActor *actor, struct Dest *behavior,
                                              CDamageInfo *hit);
extern void Action_SetEnterHandler(struct LevelActor *unused, struct Dest *behavior);
extern void Action_RequestActiveState(struct LevelActor *actor, struct Dest *behavior,
                                      struct Trigger *unused);
extern void Action_UpdateBreakableHit(LevelActor *actor, struct Dest *behavior);
extern void Action_ResolveBreakableHit(LevelActor *actor, struct Dest *behavior);
extern void Action_RaiseMotionSpeed(void *unused, char *behavior, float value);

enum { ROW = 4, STATE_IDLE = 0, STATE_BLOWN = 1, STATE_BLOWN_ALTERNATE = 2 };
enum : unsigned { HIT_BLAST = 0x200, TAKES_PLAIN = 1, TAKES_BLAST = 2, BLOWS_ALTERNATE = 0x40 };
enum { LINK_BLOWN = 0x40000, WORLD_PLAYING = 4 };
enum { CUE_BLAST = 3530, CUE_ALTERNATE = 21300, NO_CUE = -1 };
/* The blown state of a breakable reads its damage factor one byte after the idle state does. */
enum { IDLE_FACTOR = 0x1C, BLOWN_FACTOR = 0x1D };

/* A damageable device reads one definition through three views: its damage, its blast and its
 * alternate blast. */
typedef union DeviceDefinition {
    struct Descriptor damageable;
    Hold5324 blast;
    Hold54E0 alternate;
    unsigned char bytes[128];
} DeviceDefinition;

typedef union BreakableRecord {
    struct {
        ActorDefinitionHeader header;
    } head;
    struct {
        unsigned char pad[0x14];
        u32 flags;
        f32 fuse;
    } rule;
    unsigned char bytes[64];
} BreakableRecord;

static DeviceDefinition g_definition;
static BreakableRecord g_breakable;
static LevelActor g_row[ROW];
static int g_pending[ROW];

static void build_definition(int flags) {
    memset(&g_definition, 0, sizeof g_definition);
    Damage *damage = &g_definition.damageable.damage;
    g_definition.blast.r.spawnEffectKind = 7;
    g_definition.blast.r.soundId = CUE_BLAST;
    g_definition.blast.r.primaryEffectMask = -1; /* every blast sound of the table */
    g_definition.alternate.r.spawnEffectKind = 7;
    g_definition.alternate.r.soundId = CUE_ALTERNATE;
    g_definition.alternate.r.primaryEffectMask = -1;
    damage->flags = flags;
    static const u8 thresholds[4] = {75, 50, 25, 0};
    for (int i = 0; i < 4; ++i) {
        damage->threshold[i] = thresholds[i];
        damage->model[i] = (u8)(10 + i);
        damage->time[i] = (u8)(20 + i);
    }
}

/* The fill covers the actor. The level loader hands the units a zeroed behavior record and these
 * header fields. */
static void spawn(LevelActor *actor, const void *definition, int fill, int place) {
    memset(actor, fill, sizeof *actor);
    memset(&actor->behavior, 0, sizeof actor->behavior);
    actor->kind = 0;
    actor->team = 0;
    actor->renderPass = 3;
    actor->flags = 0x2100;
    actor->renderFlags = 0;
    actor->resourceFlags = place;
    actor->stateE6 = 0;
    actor->type = 0;
    actor->definition = (void *)definition;
    actor->position0 = (CVector3){(f32)place * 100.0f, 0.0f, 0.0f};
    Run_Know(actor);
}

static void place_device(LevelActor *actor, int fill, int place) {
    spawn(actor, &g_definition, fill, place);
    actor->behavior.health = 100;
    actor->behavior.maxHealth = 100;
    DamageAI_InitializeDispatch(actor, &actor->behavior);
    DamageAI_RequestCurrentActorState(actor, &actor->behavior);
}

static void shoot(LevelActor *actor, int damage, int flags) {
    CDamageInfo hit = {.m_Hits = damage, .flags = flags};
    if (actor->behavior.health > 0) {
        actor->behavior.hit(actor, &actor->behavior, &hit);
    }
}

static void pass_blast_on(LevelActor *source, int mask) {
    for (int i = 0; i + 1 < ROW; ++i) {
        if (source == &g_row[i] && mask == LINK_BLOWN) {
            ++g_pending[i + 1];
        }
    }
}

static void check_thresholds(void) {
    static const struct {
        int damage, health, model, time;
    } stages[] = {
        {0, 100, 10, 20}, {25, 75, 10, 20}, /* at a threshold is not below it */
        {1, 74, 10, 20},  {25, 49, 11, 21}, {24, 25, 11, 21}, {1, 24, 12, 22},
    };
    Run_Reset();
    build_definition(TAKES_PLAIN);
    place_device(&g_row[0], FILL_FIRST, 0);
    LevelActor *device = &g_row[0];
    Test_Check(device->behavior.state == STATE_IDLE && ((u32)device->flags & 0x10000U) != 0,
               "a whole device idles and takes hits");

    for (size_t i = 0; i < sizeof stages / sizeof stages[0]; ++i) {
        shoot(device, stages[i].damage, 0);
        Test_Check(device->behavior.health == stages[i].health,
                   "a hit lowers the health by its damage");
        Test_Check(device->behavior.actionTimer == stages[i].model &&
                       device->behavior.actionDuration == stages[i].time,
                   "the stage is that of the lowest threshold the health is below");
    }
    shoot(device, 500, HIT_BLAST);
    Test_Check(device->behavior.health == 24 && device->behavior.state == STATE_IDLE,
               "a device deaf to blasts takes none");
    shoot(device, 500, 0);
    Test_Check(device->behavior.health == 0 && device->behavior.state == STATE_BLOWN,
               "overkill stops at zero and blows");
    Test_Check(((u32)device->flags & 0x12100U) == 0 && ((u32)device->flags & 0x08000000U) != 0,
               "a blown device takes no more hits");
    Test_Check(g_outside.calls[CALL_LINKS] == 1, "the blast reaches the links once");
    Actor_RequestActorState(device, &device->behavior, STATE_BLOWN);
    Test_Check(g_outside.calls[CALL_LINKS] == 1,
               "a request for the state it is in does not blow twice");

    Run_Reset();
    build_definition(TAKES_BLAST | BLOWS_ALTERNATE);
    g_world.mode = WORLD_PLAYING;
    place_device(device, FILL_SECOND, 0);
    shoot(device, 100, 0);
    Test_Check(device->behavior.health == 100,
               "a device that takes only blasts ignores a plain hit");
    shoot(device, 100, HIT_BLAST);
    Test_Check(device->behavior.state == STATE_BLOWN_ALTERNATE,
               "the definition picks the alternate blast state");
    Test_Check(g_outside.calls[CALL_SOUND] == 1 && g_outside.lastCue == CUE_ALTERNATE,
               "the alternate blast plays the sound of its own block");

    /* A playing world runs the whole blast. */
    Run_Reset();
    build_definition(TAKES_PLAIN);
    g_world.mode = WORLD_PLAYING;
    place_device(device, FILL_FIRST, 0);
    shoot(device, 100, 0);
    Test_Check(g_outside.calls[CALL_SOUND] == 1 && g_outside.calls[CALL_EFFECT] == 1 &&
                   g_outside.calls[CALL_RECYCLE] == 1,
               "a blast plays its sound and effect and drops the particles of the device");
    Test_Check(g_outside.lastCue == CUE_BLAST, "the blast plays the sound the definition names");
    Test_Check((device->behavior.flags & 4U) != 0, "the blast effects are marked as spawned");

    Run_Reset();
    build_definition(TAKES_PLAIN);
    g_definition.blast.r.soundId = NO_CUE;
    g_world.mode = WORLD_PLAYING;
    place_device(device, FILL_FIRST, 0);
    shoot(device, 100, 0);
    Test_Check(g_outside.calls[CALL_SOUND] == 0 && g_outside.calls[CALL_EFFECT] == 1,
               "a device without a blast sound blows in silence");
}

/* A row of devices, the first one shot until it blows. Each blast hits the next one a fixed time
 * later. */
static uint64_t chain_scenario(int hz, int variant, int fill) {
    static const int damages[] = {100, 60, 34};
    const f32 dt = TICK_UNITS(hz);
    f32 fuse[ROW] = {0};
    int blownAt[ROW] = {-1, -1, -1, -1};

    Run_Reset();
    memset(g_pending, 0, sizeof g_pending);
    build_definition(TAKES_PLAIN | TAKES_BLAST);
    g_world.mode = WORLD_PLAYING;
    g_frameElapsedTime = dt;
    for (int i = 0; i < ROW; ++i) {
        place_device(&g_row[i], fill, i);
    }
    g_outside.onLinks = pass_blast_on;

    f32 next_shot = 0.0f;
    f32 now = 0.0f;
    for (int tick = 0; tick < hz * 4; ++tick) {
        Run_ScrubStack(fill);
        if (now >= next_shot && g_row[0].behavior.health > 0) {
            shoot(&g_row[0], damages[variant], 0);
            next_shot += 20.0f;
        }
        for (int i = 1; i < ROW; ++i) {
            if (g_pending[i] > 0) {
                fuse[i] += dt;
                if (fuse[i] >= 12.0f) {
                    shoot(&g_row[i], damages[variant], HIT_BLAST);
                    fuse[i] = 0.0f;
                    /* A partly damaged device is hit again by the same blast until it goes. */
                    if (g_row[i].behavior.health == 0) {
                        g_pending[i] = 0;
                    }
                }
            }
        }
        for (int i = 0; i < ROW; ++i) {
            g_row[i].behavior.enter(&g_row[i], &g_row[i].behavior);
            g_row[i].behavior.stateTimer += dt;
            if (blownAt[i] < 0 && g_row[i].behavior.state == STATE_BLOWN) {
                blownAt[i] = tick;
            }
            Digest_Behavior(&g_row[i].behavior);
            Digest_Int(g_row[i].flags);
            Digest_Int(g_row[i].team);
        }
        now += dt;
    }
    for (int i = 0; i < ROW; ++i) {
        Test_Check(blownAt[i] >= 0, "the blast runs down the whole row");
        Test_Check(i == 0 || blownAt[i] > blownAt[i - 1],
                   "each device blows after the one before it");
    }
    Test_Check(g_outside.calls[CALL_LINKS] == ROW && g_outside.calls[CALL_EFFECT] == ROW,
               "each device blows once");
    return g_outside.digest;
}

static void light_breakable(LevelActor *actor, f32 fuse, int fill) {
    memset(&g_breakable, 0, sizeof g_breakable);
    g_breakable.rule.flags = 1;
    g_breakable.rule.fuse = fuse;
    g_breakable.bytes[IDLE_FACTOR] = 0xFF;
    g_breakable.bytes[BLOWN_FACTOR] = 0xFF;
    spawn(actor, &g_breakable, fill, 0);
    Action_SetEnterHandler(actor, &actor->behavior);
    Actor_RequestActorState(actor, &actor->behavior, STATE_IDLE);
}

/* A breakable touched once burns its fuse and blows, is switched on again and stays whole until the
 * next touch. */
static uint64_t fuse_scenario(int hz, int variant, int fill) {
    static const f32 fuses[] = {15.0f, 45.0f, 90.0f};
    const f32 dt = TICK_UNITS(hz);
    const f32 fuse = fuses[variant];
    LevelActor *actor = &g_row[0];
    int blasts = 0;

    Run_Reset();
    g_frameElapsedTime = dt;
    light_breakable(actor, fuse, fill);
    for (int round = 0; round < 2; ++round) {
        Test_Check(actor->behavior.state == STATE_IDLE && actor->behavior.cueTimer == 0.0f,
                   "a fresh breakable has no fuse lit");
        for (int tick = 0; tick < hz / 2; ++tick) {
            Run_ScrubStack(fill);
            actor->behavior.enter(actor, &actor->behavior);
            actor->behavior.stateTimer += dt;
        }
        Test_Check(actor->behavior.state == STATE_IDLE, "an untouched breakable never blows");

        actor->behavior.busy = 1;
        f32 burnt = 0.0f;
        for (int tick = 0; tick < hz * 3 && actor->behavior.state == STATE_IDLE; ++tick) {
            Run_ScrubStack(fill);
            actor->behavior.enter(actor, &actor->behavior);
            actor->behavior.busy = 0;
            if (actor->behavior.state == STATE_IDLE) {
                actor->behavior.stateTimer += dt;
                burnt += dt;
            }
            Digest_Behavior(&actor->behavior);
        }
        Test_Check(actor->behavior.state == STATE_BLOWN, "a lit fuse ends in the blast");
        Test_Check(burnt >= fuse - 0.01f && burnt <= fuse + dt + 0.01f,
                   "the blast comes within a tick of the fuse");
        Test_Check(g_outside.calls[CALL_EVENT] == 2 * (round + 1), "a blast raises its event once");
        ++blasts;

        Action_RequestActiveState(actor, &actor->behavior, nullptr);
        Test_Check(actor->behavior.state == STATE_BLOWN,
                   "switching on asks for the state a blown breakable is in");
        Actor_RequestActorState(actor, &actor->behavior, STATE_IDLE);
    }
    Digest_Int(blasts);
    Digest_Int(actor->flags);
    return g_outside.digest;
}

static void check_fuse_edges(void) {
    LevelActor *actor = &g_row[0];
    Run_Reset();
    light_breakable(actor, 30.0f, FILL_FIRST);
    struct Dest *behavior = &actor->behavior;

    behavior->busy = 1;
    Action_UpdateBreakableHit(actor, behavior);
    behavior->stateTimer = 29.999f;
    Action_UpdateBreakableHit(actor, behavior);
    Test_Check(behavior->state == STATE_IDLE && behavior->stateTimer == 29.999f,
               "a second touch does not restart a fuse");
    behavior->stateTimer = 30.0f;
    Action_UpdateBreakableHit(actor, behavior);
    Test_Check(behavior->state == STATE_BLOWN, "a fuse ends exactly at its length");

    light_breakable(actor, 30.0f, FILL_SECOND);
    behavior->stateTimer = 12.0f;
    Action_RaiseMotionSpeed(nullptr, (char *)behavior, 8.0f);
    Test_Check(behavior->cueTimer == 8.0f && behavior->stateTimer == 0.0f,
               "a first fuse starts the timer over");
    Action_RaiseMotionSpeed(nullptr, (char *)behavior, 6.0f);
    Test_Check(behavior->cueTimer == 8.0f, "a shorter fuse does not cut a longer one");
    Action_RaiseMotionSpeed(nullptr, (char *)behavior, 0.0f);
    Test_Check(behavior->cueTimer == 0.0f, "a zero fuse puts the fuse out");
    behavior->stateTimer = 1.0e30f;
    Action_UpdateBreakableHit(actor, behavior);
    Test_Check(behavior->state == STATE_IDLE, "no fuse means no blast after any time");

    /* A hit count breaks a breakable of another kind at its share of the count. */
    for (int hits = 49; hits <= 51; ++hits) {
        Run_Reset();
        light_breakable(actor, 0.0f, FILL_FIRST);
        g_breakable.rule.flags = 0;
        g_breakable.bytes[BLOWN_FACTOR] = 127;
        behavior->state_result = 2;
        actor->currentTrack.current = 2;
        actor->currentTrack.next = 2;
        actor->currentTrack.frames = 50;
        actor->currentTrack.time = (f32)hits + 0.5f;
        behavior->busy = 0;
        const int before = g_outside.calls[CALL_EVENT];
        Action_ResolveBreakableHit(actor, behavior);
        Test_Check((g_outside.calls[CALL_EVENT] > before) == (hits >= 50),
                   "the breakable goes at its count of hits");
    }
}

int main(void) {
    check_thresholds();
    check_fuse_edges();
    Matrix_Check("chain", chain_scenario, 3);
    Matrix_Check("fuse", fuse_scenario, 3);
    puts("ai_determinism_hazard_devices: ok");
    return 0;
}
