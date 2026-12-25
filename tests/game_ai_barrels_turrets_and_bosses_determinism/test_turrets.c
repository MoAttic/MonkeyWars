/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A turret from setup to wreck: it wakes, turns after a player within its turn rate and arc, fires
 * inside its fire cone, loses the player behind a wall, rides its track and dies of damage or of
 * old age. The real units, state table and state requests run. The test stands in for the player,
 * the wall and the animation that reports its end. */
#include <math.h>
#include <string.h>

#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/OBJ.H"
#include "COMMON/REC.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "harness.h"

extern void Turret_Construct(LevelActor *owner, struct Dest *behavior);
extern void Turret_Setup(LevelActor *actor, struct Dest *behavior);
extern void Turret_Move(LevelActor *owner, struct Dest *rider, s32 mode, SharedPlayer *target);
extern void Turret_CalcOrientMtx(LevelActor *owner, struct Dest *rider);

enum { TYPE_TRACK = 1035, TYPE_DYNAMIC = 1036 };
enum { STATE_START = 1, STATE_WATCH = 62, STATE_FIRE = 63, STATE_DEAD = 64 };
enum { MOTION_HOLD = 0, MOTION_ROCK = 1, MOTION_FOLLOW = 2 };

#define PI_F 3.14159265f

typedef union TurretDefinition {
    ActorMotionResource motion;
    struct NavigationTrack track;
} TurretDefinition;

static TurretDefinition g_definition;
static SharedPlayer g_turret, g_owner, g_player;
static Shared_PlayerSettingsRecord g_ownerRecord, g_playerRecord;

static void build_definition(f32 arc) {
    memset(&g_definition, 0, sizeof g_definition);
    CTurretIntelligence *turret = &g_definition.track.segment;
    turret->m_GunNode = 1;
    turret->m_RotNode = -1;
    turret->rate = 0.05f;
    turret->limit = arc;
    turret->m_SightRadius = 800.0f;
    turret->range = 600.0f;
    turret->m_FireAngle = 0.4f;
    turret->segmentRise = 30.0f;
    turret->segmentRadius = 40.0f;
    turret->segmentAngle = 0.5f;
    turret->segmentLength = 1.0f;
    turret->m_TargetVisibleMotionType = MOTION_FOLLOW;
    turret->m_TargetNotVisibleMotionType = MOTION_ROCK;
}

/* The fill covers each record. The level loader hands the units a zeroed behavior record and these
 * header fields. */
static void spawn(SharedPlayer *shared, int fill, CVector3 position) {
    memset(shared, fill, sizeof *shared);
    LevelActor *actor = &shared->actor;
    memset(&actor->behavior, 0, sizeof actor->behavior);
    actor->kind = 0;
    actor->flags = 0;
    actor->renderFlags = 0;
    actor->resourceFlags = 5;
    actor->yaw = 0.0f;
    actor->position0 = position;
    actor->scale = (CVector3){1.0f, 1.0f, 1.0f};
    actor->rotation = (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
    actor->definition = &g_definition;
    shared->next = nullptr;
    shared->health = 100;
}

static struct Dest *place_turret(int type, int fill) {
    spawn(&g_turret, fill, (CVector3){0.0f, 0.0f, 0.0f});
    spawn(&g_owner, fill, (CVector3){0.0f, 0.0f, 0.0f});
    spawn(&g_player, fill, (CVector3){0.0f, 0.0f, 300.0f});
    g_ownerRecord = (Shared_PlayerSettingsRecord){.rank = 1};
    g_playerRecord = (Shared_PlayerSettingsRecord){.rank = 2};
    g_owner.record = &g_ownerRecord;
    g_player.record = &g_playerRecord;
    g_owner.next = &g_player;
    g_transientPlayerList = &g_owner;
    g_outside.transientPlayer = &g_player;
    Run_Know(&g_turret);
    Run_Know(&g_player);

    LevelActor *actor = &g_turret.actor;
    actor->type = (u16)type;
    struct Dest *behavior = &actor->behavior;
    behavior->animation = &g_owner;
    behavior->tilt = (CVector3){0.0f, 1.0f, 0.0f};
    behavior->positionA0 = actor->position0;
    behavior->health = 100;
    Turret_Construct(actor, behavior);
    Turret_Setup(actor, behavior);
    return behavior;
}

/* One frame: the state update, then the animation clock that ends the waking and death animations.
 */
static void step(struct Dest *behavior, int fill) {
    Run_ScrubStack(fill);
    behavior->enter(&g_turret.actor, behavior);
    behavior->stateTimer += g_frameElapsedTime;
    if (behavior->state == STATE_START && behavior->stateTimer >= 20.0f) {
        behavior->busy = 1;
    }
}

static f32 turn_between(f32 from, f32 to) {
    f32 turn = to - from;
    while (turn > PI_F) {
        turn -= 2.0f * PI_F;
    }
    while (turn < -PI_F) {
        turn += 2.0f * PI_F;
    }
    return fabsf(turn);
}

static void digest_turret(const struct Dest *behavior) {
    Digest_Behavior(behavior);
    Digest_Float(g_turret.actor.yaw);
    Digest_Int(g_turret.actor.flags);
    Digest_Int(behavior->anchorTarget == &g_player);
}

/* A player circles the turret. A wall stands between them for a while, and at the end damage wrecks
 * the turret. */
static uint64_t circling_scenario(int hz, int variant, int fill) {
    static const struct {
        int type;
        f32 arc, swing;
    } inputs[] = {
        {TYPE_DYNAMIC, 7.0f, 1.4f},
        {TYPE_DYNAMIC, 1.0f, 2.5f},
        {TYPE_TRACK, 7.0f, 1.4f},
    };
    const f32 dt = TICK_UNITS(hz);
    const f32 arc = inputs[variant].arc;
    int watched = 0, fired = 0, lost = 0;

    Run_Reset();
    build_definition(arc);
    g_frameElapsedTime = dt;
    struct Dest *behavior = place_turret(inputs[variant].type, fill);
    Test_Check(behavior->state == STATE_START, "a new turret wakes up first");
    const f32 rate = g_definition.track.segment.rate;

    f32 now = 0.0f;
    for (int tick = 0; tick < hz * 6; ++tick, now += dt) {
        const f32 bearing = inputs[variant].swing * sinf(now * 0.02f);
        g_player.actor.position0 = (CVector3){300.0f * sinf(bearing), 0.0f, 300.0f * cosf(bearing)};
        const int walled = now >= 180.0f && now < 240.0f;
        g_outside.sightBlocked = walled;
        g_outside.sightBlocker = &g_owner.actor;
        const f32 yaw = g_turret.actor.yaw;

        step(behavior, fill);

        Test_Check(turn_between(yaw, g_turret.actor.yaw) <= rate * dt + 1.0e-5f,
                   "a frame turns no further than the rate");
        Test_Check(behavior->cueTimer >= 0.0f && behavior->cueTimer <= 1.0f,
                   "a turret stays on its track");
        if (arc < 2.0f * PI_F) {
            Test_Check(turn_between(0.0f, g_turret.actor.yaw) <= arc * 0.5f + 0.02f,
                       "a turret stays inside its arc");
        }
        watched += behavior->state == STATE_WATCH;
        fired += behavior->state == STATE_FIRE;
        /* The dynamic turret finds its own target, so the wall hides the player from it. */
        if (walled && inputs[variant].type == TYPE_DYNAMIC && now >= 180.0f + 2.0f * dt) {
            Test_Check(behavior->anchorTarget == nullptr && behavior->state == STATE_WATCH,
                       "a wall ends the fire");
            ++lost;
        }
        digest_turret(behavior);
    }
    Test_Check(watched > 0 && fired > 0, "the turret both watched and fired");
    Test_Check(inputs[variant].type == TYPE_TRACK || lost > 0, "the turret lost its target");

    CDamageInfo hit = {.m_Hits = 60};
    behavior->hit(&g_turret.actor, behavior, &hit);
    Test_Check(behavior->health == 40 && behavior->state != STATE_DEAD,
               "a hit that leaves health does not wreck");
    behavior->hit(&g_turret.actor, behavior, &hit);
    Test_Check(behavior->health == 0 && behavior->state == STATE_DEAD,
               "the last health wrecks the turret");
    Test_Check(behavior->hit == nullptr, "a wreck takes no further hits");
    const u32 wreckFlags = (u32)g_turret.actor.flags;
    Test_Check((wreckFlags & 0x08000000U) != 0 && (wreckFlags & 0x10000U) == 0,
               "a wreck is solid no more");
    Test_Check(g_outside.calls[CALL_LINKS] == 1, "the death reaches the links once");

    const f32 rested = g_turret.actor.yaw;
    g_turret.actor.flags = (s32)(wreckFlags | 0x80000U);
    behavior->busy = 1;
    for (int tick = 0; tick < hz / 4; ++tick) {
        step(behavior, fill);
        digest_turret(behavior);
    }
    Test_Check(behavior->state == STATE_DEAD && g_turret.actor.yaw == rested,
               "a wreck neither wakes nor turns");
    Test_Check(g_outside.calls[CALL_LINKS] == 1 && g_outside.calls[CALL_RELEASE] > 0,
               "the wreck releases its effect");

    memset(g_turret.actor.transform, fill, sizeof g_turret.actor.transform);
    Run_ScrubStack(fill);
    Turret_CalcOrientMtx(&g_turret.actor, behavior);
    Digest_Bytes(g_turret.actor.transform, sizeof g_turret.actor.transform);
    return g_outside.digest;
}

static void check_target_choice(void) {
    Run_Reset();
    build_definition(7.0f);
    struct Dest *behavior = place_turret(TYPE_DYNAMIC, FILL_FIRST);
    behavior->busy = 1;
    step(behavior, FILL_FIRST);
    step(behavior, FILL_FIRST);
    Test_Check(behavior->anchorTarget == &g_player,
               "a turret takes the other player, never its owner");

    g_gameSettings.counters.teams = 1;
    g_playerRecord.rank = g_ownerRecord.rank;
    step(behavior, FILL_FIRST);
    Test_Check(behavior->anchorTarget == nullptr, "a team mate is no target");
    g_gameSettings.counters.teams = 0;

    g_player.health = 0;
    step(behavior, FILL_FIRST);
    Test_Check(behavior->anchorTarget == nullptr, "a dead player is no target");
    g_player.health = 100;

    g_player.actor.position0.z = 600.0f;
    step(behavior, FILL_FIRST);
    Test_Check(behavior->anchorTarget == nullptr, "the range itself is out of range");

    g_player.actor.position0.z = 599.0f;
    g_outside.sightBlocked = 1;
    g_outside.sightBlocker = &g_player.actor;
    step(behavior, FILL_FIRST);
    Test_Check(behavior->anchorTarget == &g_player,
               "the player itself does not block the sight line");
}

static void check_old_age(void) {
    Run_Reset();
    build_definition(7.0f);
    struct Dest *behavior = place_turret(TYPE_DYNAMIC, FILL_SECOND);
    g_frameElapsedTime = 0.0f;
    const f32 yaw = g_turret.actor.yaw;
    for (int i = 0; i < 100; ++i) {
        step(behavior, FILL_SECOND);
    }
    Test_Check(behavior->restPitch == 0.0f && behavior->state == STATE_START &&
                   g_turret.actor.yaw == yaw,
               "a zero step ages and turns nothing");
    g_frameElapsedTime = 675.0f;
    step(behavior, FILL_SECOND);
    Test_Check(behavior->state != STATE_DEAD, "a turret lasts its whole lifetime");
    g_frameElapsedTime = 0.5f;
    step(behavior, FILL_SECOND);
    Test_Check(behavior->state == STATE_DEAD, "a dynamic turret dies past its lifetime");

    Run_Reset();
    behavior = place_turret(TYPE_TRACK, FILL_SECOND);
    g_frameElapsedTime = 1.0e6f;
    step(behavior, FILL_SECOND);
    step(behavior, FILL_SECOND);
    Test_Check(behavior->state != STATE_DEAD, "a placed turret has no lifetime");
}

static void check_track_ends(void) {
    Run_Reset();
    build_definition(7.0f);
    struct Dest *behavior = place_turret(TYPE_TRACK, FILL_FIRST);
    CTurretIntelligence *turret = &g_definition.track.segment;

    int turns = 0;
    for (int i = 0; i < 400; ++i) {
        const s8 before = behavior->motionPhase;
        Turret_Move(&g_turret.actor, behavior, MOTION_ROCK, nullptr);
        turns += before != behavior->motionPhase;
        Test_Check(behavior->cueTimer >= 0.0f && behavior->cueTimer <= 1.0f,
                   "rocking stays between the track ends");
    }
    Test_Check(turns >= 4, "a rocking turret turns around at both ends");

    behavior->cueTimer = 0.5f;
    turret->segmentLength = 1.0e30f;
    g_player.actor.position0 = (CVector3){1.0e6f, 0.0f, 1.0e6f};
    g_frameElapsedTime = 1.0e6f;
    Turret_Move(&g_turret.actor, behavior, MOTION_FOLLOW, &g_player);
    Test_Check(behavior->cueTimer == 0.0f || behavior->cueTimer == 1.0f,
               "an extreme step ends on a track end");

    turret->segmentRadius = 0.0f;
    turret->segmentRise = 0.0f;
    turret->segmentAngle = 0.0f;
    behavior->charge = 0.0f;
    behavior->cueTimer = 0.0f;
    Turret_Move(&g_turret.actor, behavior, MOTION_FOLLOW, &g_player);
    Test_Check(behavior->cueTimer == 0.0f, "a track of no size holds the turret in place");
}

int main(void) {
    check_target_choice();
    check_old_age();
    check_track_ends();
    Matrix_Check("circling", circling_scenario, 3);
    puts("ai_determinism_turrets: ok");
    return 0;
}
