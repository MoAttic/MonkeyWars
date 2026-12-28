/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The timers of a device: a door that takes no time to move, a trigger delay with more players than it was authored for,
 * a turret on a track that only rises, the door flags read from the definition, and the damage stage of an actor whose
 * definition has no health. The real units run. */
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJ.H"
#include "COMMON/REC.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <math.h>

void PlayerMatrix_AdvanceOpening(struct LevelActor *object, struct Dest *state);
void PlayerMatrix_AdvanceClosing(struct LevelActor *object, struct Dest *state);
void PlayerMatrix_ClearUnsupportedOpenFlag(struct LevelActor *actor, struct Dest *behavior);
void PlayerMatrix_ClearUnsupportedCloseFlag(struct LevelActor *actor, struct Dest *behavior);
void MovingAI_ChooseTriggerDelay(struct LevelActor *actor, struct Dest *motion);
void DamageAI_ApplyHitEuropeanExtended(LevelActor *obj, struct Dest *health, CDamageInfo *hit);
void Turret_Move(LevelActor *owner, struct Dest *rider, s32 mode, SharedPlayer *target);

Shared_Game g_gameSettings;
GameSession g_gameSession;
Shared_World g_world;
float g_frameElapsedTime = 0.5f;
float k_motionOpenCompletionSpeed = 1.0f;
float k_triggerDelayPercentScale = 0.01f;

static s32 requested;

s32 Actor_RequestActorState(void *subject, void *behavior, s32 state)
{
    (void)subject;
    (void)behavior;
    requested = state;
    return 1;
}

f32 Graphu64_RandomBetween(f32 low, f32 high)
{
    (void)high;
    return low;
}

/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the fake takes the game's own signature. */
f32 Graphu64_ApproachValue(f32 value, f32 target, f32 rate, f32 frameStep)
{
    (void)frameStep;
    (void)value;
    (void)rate;
    return target;
}

void Graphu64_InterpolateVector(CVector3 *out, f32 weight, CVector3 *from, CVector3 *to)
{
    (void)weight;
    (void)to;
    *out = *from;
}

void Graphu64_SubtractVectors(CVector3 *out, CVector3 *left, CVector3 *right)
{
    *out = (CVector3){left->x - right->x, left->y - right->y, left->z - right->z};
}

void BuildYawMatrix(void *matrix, f32 angle)
{
    (void)matrix;
    (void)angle;
}

void Graphu64_TransformPoint(void *matrix, void *point, void *out)
{
    (void)matrix;
    *(CVector3 *)out = *(const CVector3 *)point;
}

static void check_instant_door(void)
{
    static ActorMotionResource resource;
    static LevelActor actor;

    resource.motion.transitionTime = 0.0f;
    g_frameElapsedTime = 0.0f;
    actor = (LevelActor){.definition = &resource};

    requested = -1;
    PlayerMatrix_AdvanceOpening(&actor, &actor.behavior);
    Test_Check(actor.behavior.cueTimer == 1.0f && requested == 2, "a door that takes no time is open at once");
    requested = -1;
    PlayerMatrix_AdvanceClosing(&actor, &actor.behavior);
    Test_Check(actor.behavior.cueTimer == 0.0f && requested == 0, "and shut at once");
    PlayerMatrix_AdvanceOpening(&actor, &actor.behavior);
    Test_Check(actor.behavior.cueTimer == 1.0f, "and opens again");

    g_frameElapsedTime = 0.5f;
    resource.motion.transitionTime = 2.0f;
    actor.behavior.cueTimer = 0.0f;
    PlayerMatrix_AdvanceOpening(&actor, &actor.behavior);
    Test_Check(actor.behavior.cueTimer == 0.25f, "a timed door advances by the frame's share of its time");
}

static void check_door_flags(void)
{
    static ActorMotionResource resource;
    static LevelActor actor;

    actor = (LevelActor){.definition = &resource};
    resource.motion.transitionFlags = 0xC0;
    actor.behavior.flags = 0x30000;
    PlayerMatrix_ClearUnsupportedOpenFlag(&actor, &actor.behavior);
    PlayerMatrix_ClearUnsupportedCloseFlag(&actor, &actor.behavior);
    Test_Check(actor.behavior.flags == 0x30000, "a definition that keeps its requests keeps both");

    resource.motion.transitionFlags = 0;
    PlayerMatrix_ClearUnsupportedOpenFlag(&actor, &actor.behavior);
    Test_Check(actor.behavior.flags == 0x20000, "the open request drops without its definition flag");
    PlayerMatrix_ClearUnsupportedCloseFlag(&actor, &actor.behavior);
    Test_Check(actor.behavior.flags == 0, "and so does the close request");
}

static f32 delay_for(s32 players)
{
    static AnimationTriggerResource resource;
    static LevelActor actor;

    resource.trigger.delayMinimum = 8.0f;
    resource.trigger.delayMaximum = 8.0f;
    actor = (LevelActor){.definition = &resource};
    g_gameSettings.local = 1;
    g_gameSession.menu[0].m_ActiveList.count = players;
    MovingAI_ChooseTriggerDelay(&actor, &actor.behavior);
    return actor.behavior.cueTimer;
}

static void check_trigger_delay(void)
{
    Test_Check(delay_for(2) == 8.0f, "two players wait the authored delay");
    Test_Check(fabsf(delay_for(4) - 4.0f) < 0.001f, "four players wait half of it");
    Test_Check(fabsf(delay_for(6) - 2.0f) < 0.001f, "six players wait the five player delay");
    Test_Check(fabsf(delay_for(7) - 2.0f) < 0.001f && fabsf(delay_for(8) - 2.0f) < 0.001f, "and so do seven or eight");
}

static void check_damage_without_health(void)
{
    static struct Descriptor descriptor;
    static LevelActor actor;
    CDamageInfo hit = {0};

    descriptor.damage.flags = 1;
    for (int i = 0; i < 4; ++i) {
        descriptor.damage.threshold[i] = (u8)(20 * (i + 1));
        descriptor.damage.model[i] = (u8)(i + 1);
    }
    actor = (LevelActor){.definition = &descriptor};
    hit.m_Hits = 10;
    requested = -1;
    DamageAI_ApplyHitEuropeanExtended(&actor, &actor.behavior, &hit);
    Test_Check(actor.team == 1 && requested == 1, "an actor without health breaks into its lowest stage");

    /* A hit that heals past the maximum stays the undamaged stage. */
    actor.behavior.health = 100;
    actor.behavior.maxHealth = 100;
    hit.m_Hits = -10000;
    DamageAI_ApplyHitEuropeanExtended(&actor, &actor.behavior, &hit);
    Test_Check(actor.team == 1 && actor.behavior.health == 10100, "the stage is that of a whole actor");
}

static void check_rising_track(void)
{
    static struct NavigationTrack track;
    static LevelActor owner;
    static SharedPlayer target;

    track.segment.segmentRadius = 0.0f;
    track.segment.segmentRise = 10.0f;
    track.segment.segmentLength = 1.0f;
    track.segment.segmentAngle = 1.0f;
    owner = (LevelActor){.definition = &track};
    owner.behavior.cueTimer = 0.5f;
    Turret_Move(&owner, &owner.behavior, 2, &target);
    Test_Check(isfinite(owner.behavior.cueTimer) && owner.behavior.cueTimer >= 0.0f && owner.behavior.cueTimer <= 1.0f,
               "a track with no length to project onto keeps a throttle that is a number");
}

int main(void)
{
    check_instant_door();
    check_door_flags();
    check_trigger_delay();
    check_damage_without_health();
    check_rising_track();
    puts("behavior_devices: ok");
    return 0;
}
