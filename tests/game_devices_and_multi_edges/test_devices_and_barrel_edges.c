/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The device, barrel, turret and team wheel helpers of the game library at zero, negative and extreme angles,
 * degenerate target distances and the bounds of their teams and slots. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJ.H"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "COMMON/PLAYER_WHEELS.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "PORT/GAME_AUDIO.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <string.h>

extern void Barrel_ApplyClampedTurn(void *actor, void *state, f32 turnLimit, f32 desiredTurn);
extern f32 Barrel_GetSignedAngleToPoint(void *actor, CVector3 point);
extern s32 Barrel_GetImpactSlot(void *actor);
extern s32 Cteamselect_GetFourWayStickSlot(void *player);
extern s32 TeamSelect_GetEightWayStickSlot(SharedPlayer *player);
extern void Cteamselect_InitTeamChoices(TeamMenu *menu);
extern s32 Cteamselect_TryConfirmTeamChoice(TeamMenu *menu, SharedPlayer *player);
extern void Cteamselect_UpdateTeamWheel(TeamMenu *menu, SharedPlayer *player, void *unused);
extern void AI_DynTurretGetTargetInfo(SharedPlayer *player, Dest *rider, CTargetInfo *result);
extern void Turret_Move(LevelActor *owner, Dest *rider, s32 mode, SharedPlayer *target);
extern int Turret_Anim_ACTIVATE(LevelActor *owner, Dest *behavior);
extern void DamageAI_ApplyHitEuropeanExtended(LevelActor *actor, Dest *state, CDamageInfo *hit);
extern void DamageAI_ClearCollisionFlagsOnHit(LevelActor *actor, Dest *state);
extern int DamageAI_GetActivationSound(LevelActor *owner, Dest *behavior);
extern void Device_ClearCollisionFlagsOnHit(LevelActor *actor, Dest *state);
extern void MovingAI_ChooseTriggerDelay(LevelActor *actor, Dest *motion);
extern void MovingAI_UpdateTriggerDelay(LevelActor *actor, Dest *motion);
extern s32 MovingAI_CanSpawnActorKind(s32 actorKind);

static const f32 PI = 3.14159265f;

static f32 s_yaw_step;
static s32 s_requests;
static s32 s_requested_state;

/** Stands in for the yaw of the barrel, keeping the step it was given. */
void Barrel_AddActorYaw(void *actor, f32 step)
{
    (void)actor;
    s_yaw_step = step;
}

/** Stands in for the actor state machine, keeping the last state asked for. */
s32 Actor_RequestActorState(void *actor, void *state_controller, s32 action)
{
    (void)actor;
    (void)state_controller;
    s_requests++;
    s_requested_state = action;
    return 1;
}

/** Stands in for the line of sight: nothing blocks. */
s32 CCollision_SweepPoint(SharedPlayer *player, CVector3 from, CVector3 to, char *result)
{
    (void)player;
    (void)from;
    (void)to;
    (void)result;
    return 0;
}

f32 Gobjinst_GetActorHeight(void *actor)
{
    (void)actor;
    return 0.0f;
}

static bool near(f32 value, f32 expected)
{
    return fabsf(value - expected) < 0.01f;
}

static void check_clamped_turn(void)
{
    static const struct { f32 limit, desired, elapsed, step; } turns[] = {
        {1.0f, 0.0f, 1.0f, 0.0f},    {1.0f, 0.5f, 1.0f, 0.5f},     {1.0f, -0.5f, 1.0f, -0.5f},
        {1.0f, 3.0f, 1.0f, 1.0f},    {1.0f, -3.0f, 1.0f, -1.0f},   {1.0f, 3.0f, 10.0f, 3.0f},
        {1.0f, -3.0f, 10.0f, -3.0f}, {0.0f, 3.0f, 1.0f, 0.0f},     {1.0f, 3.0f, 0.0f, 0.0f},
        {2.0f, 1.0e30f, 1.0f, 2.0f}, {2.0f, -1.0e30f, 1.0f, -2.0f},
    };
    for (size_t i = 0; i < sizeof turns / sizeof turns[0]; i++) {
        g_frameElapsedTime = turns[i].elapsed;
        s_yaw_step = 99.0f;
        Barrel_ApplyClampedTurn(nullptr, nullptr, turns[i].limit, turns[i].desired);
        Test_Check(near(s_yaw_step, turns[i].step), "a turn is bounded by its limit and never passes its goal");
    }
}

static void check_signed_angle(void)
{
    static LevelActor actor;
    memset(&actor, 0, sizeof actor);
    actor.position0 = (CVector3){5.0f, 0.0f, 5.0f};

    Test_Check(Barrel_GetSignedAngleToPoint(&actor, actor.position0) == 0.0f, "a point on the actor has no angle");
    Test_Check(Barrel_GetSignedAngleToPoint(&actor, (CVector3){5.0f, 900.0f, 5.0f}) == 0.0f,
               "height alone gives no angle");
    Test_Check(near(Barrel_GetSignedAngleToPoint(&actor, (CVector3){5.0f, 0.0f, -5.0f}), 0.0f), "ahead is zero");
    Test_Check(near(fabsf(Barrel_GetSignedAngleToPoint(&actor, (CVector3){5.0f, 0.0f, 15.0f})), PI), "behind is pi");
    Test_Check(near(Barrel_GetSignedAngleToPoint(&actor, (CVector3){-5.0f, 0.0f, 5.0f}), PI / 2.0f),
               "one side is positive");
    Test_Check(near(Barrel_GetSignedAngleToPoint(&actor, (CVector3){15.0f, 0.0f, 5.0f}), -PI / 2.0f),
               "the other side is negative");
    Test_Check(near(Barrel_GetSignedAngleToPoint(&actor, (CVector3){-1.0e15f, 0.0f, 5.0f}), PI / 2.0f),
               "a far point keeps its angle");
    actor.yaw = 2.0f * PI;
    Test_Check(near(Barrel_GetSignedAngleToPoint(&actor, (CVector3){-5.0f, 0.0f, 5.0f}), PI / 2.0f),
               "a full turn of yaw changes nothing");
}

static void check_impact_slot(void)
{
    static const struct { u16 type; s32 slot; } rows[] = {
        {0, 3},  {1, 0},  {2, 0},  {3, 1},  {4, 1},  {5, 2},  {6, 2},   {7, 3},   {8, 3},       {9, 4},
        {10, 4}, {11, 5}, {12, 5}, {13, 6}, {14, 6}, {15, 7}, {16, 7},  {17, 8},  {18, 8},      {19, 9},
        {20, 9}, {21, 3}, {99, 3}, {100, 4}, {101, 3}, {103, 9}, {1120, 4}, {1126, 4}, {1127, 3}, {UINT16_MAX, 3},
    };
    static LevelActor actor;
    memset(&actor, 0, sizeof actor);
    actor.kind = 1;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        actor.flags = 0;
        actor.type = rows[i].type;
        Test_Check(Barrel_GetImpactSlot(&actor) == rows[i].slot, "each actor type has its impact slot");
    }
}

static void check_stick_slots(void)
{
    static const struct { s8 x, y; s32 four, eight; } sticks[] = {
        {0, 0, -1, -1},        {59, 0, -1, -1},      {0, -59, -1, -1},     {60, 0, 1, 2},
        {-60, 0, 3, 6},        {0, 60, 0, 0},        {0, -60, 2, 4},       {127, 0, 1, 2},
        {-128, 0, 3, 6},       {0, 127, 0, 0},       {0, -128, 2, 4},      {127, 127, -1, 1},
        {127, -128, -1, 3},    {-128, -128, -1, 5},  {-128, 127, -1, 7},   {100, 55, -1, 1},
        {100, 54, 1, 2},       {54, 100, 0, 0},      {-100, -54, 3, 6},    {54, -100, 2, 4},
    };
    static SharedPlayer player;
    static ControllerProfile controller;
    memset(&player, 0, sizeof player);
    memset(&controller, 0, sizeof controller);
    player.controller = &controller;
    for (size_t i = 0; i < sizeof sticks / sizeof sticks[0]; i++) {
        controller.previousStickX = sticks[i].x;
        controller.previousStickY = sticks[i].y;
        Test_Check(Cteamselect_GetFourWayStickSlot(&player) == sticks[i].four, "the four way slot of the stick");
        Test_Check(TeamSelect_GetEightWayStickSlot(&player) == sticks[i].eight, "the eight way slot of the stick");
    }
}

static void check_team_wheel(void)
{
    static SharedPlayer player;
    static ControllerProfile controller;
    static Shared_PlayerSettingsRecord record;
    TeamMenu menu;

    memset(&player, 0, sizeof player);
    memset(&controller, 0, sizeof controller);
    memset(&record, 0, sizeof record);
    memset(&menu, 0x7F, sizeof menu);
    player.controller = &controller;
    player.record = &record;

    Cteamselect_InitTeamChoices(&menu);
    Test_Check(menu.cursor == -1, "a new wheel has no cursor");
    for (s32 i = 0; i < 4; i++)
        Test_Check(menu.slots[i].team == i && menu.slots[i].enabled == 1, "each of the four slots offers its team");

    record.rank = 0xFF;
    controller.buttons = 0x8000;
    Test_Check(Cteamselect_TryConfirmTeamChoice(&menu, &player) == 0, "no team cannot be confirmed");
    record.rank = 3;
    controller.buttons = 0x7FFF;
    Test_Check(Cteamselect_TryConfirmTeamChoice(&menu, &player) == 0, "a team needs the accept button");
    controller.buttons = 0x8000;
    menu.cursor = 2;
    Test_Check(Cteamselect_TryConfirmTeamChoice(&menu, &player) == 1 && menu.cursor == -1, "the last team confirms");

    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    controller.buttons = 0;
    menu.state = 1;
    menu.open = 0.9f;
    menu.hover = -1;
    g_frameElapsedTime = 100.0f;
    Cteamselect_UpdateTeamWheel(&menu, &player, nullptr);
    Test_Check(menu.state == 2 && menu.open == 1.0f, "a long frame opens the wheel no further than one");
    Test_Check(player.locked == 1 && player.frozen == 1, "an open wheel holds its player");
    Cteamselect_UpdateTeamWheel(&menu, &player, nullptr);
    Test_Check(menu.state == 2, "the wheel stays open without a confirm");
    menu.state = 3;
    Cteamselect_UpdateTeamWheel(&menu, &player, nullptr);
    Test_Check(menu.state == 0 && menu.open == 0.0f, "a long frame closes the wheel no further than zero");
}

static void place(SharedPlayer *other, Shared_PlayerSettingsRecord *record, f32 x, u8 team)
{
    memset(other, 0, sizeof *other);
    memset(record, 0, sizeof *record);
    other->actor.position0.x = x;
    other->health = 1;
    other->record = record;
    record->rank = team;
}

static void check_turret_targets(void)
{
    static SharedPlayer turret, owner, first, second;
    static Shared_PlayerSettingsRecord owner_record, first_record, second_record;
    static struct NavigationTrack track;
    static Dest rider;
    CTargetInfo result;

    memset(&turret, 0, sizeof turret);
    memset(&track, 0, sizeof track);
    memset(&rider, 0, sizeof rider);
    memset(&result, 0, sizeof result);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    place(&owner, &owner_record, 0.0f, 1);
    turret.actor.definition = &track;
    turret.actor.behavior.animation = &owner;
    track.segment.range = 10.0f;

    g_transientPlayerList = nullptr;
    rider.anchorTarget = &owner;
    result.target = &owner;
    AI_DynTurretGetTargetInfo(&turret, &rider, &result);
    Test_Check(rider.anchorTarget == nullptr && result.target == nullptr, "no players gives no target");

    g_transientPlayerList = (void *)&owner;
    AI_DynTurretGetTargetInfo(&turret, &rider, &result);
    Test_Check(result.target == nullptr, "a turret never targets its owner");

    place(&first, &first_record, 10.0f, 2);
    g_transientPlayerList = (void *)&first;
    AI_DynTurretGetTargetInfo(&turret, &rider, &result);
    Test_Check(result.target == nullptr, "a player exactly at the range is outside it");
    first.actor.position0.x = 0.0f;
    AI_DynTurretGetTargetInfo(&turret, &rider, &result);
    Test_Check(result.target == &first && result.m_XZDistFrom == 0.0f, "a player on the turret is a target");
    first.health = 0;
    AI_DynTurretGetTargetInfo(&turret, &rider, &result);
    Test_Check(result.target == nullptr, "a dead player is no target");

    place(&first, &first_record, 4.0f, 2);
    place(&second, &second_record, -4.0f, 3);
    first.next = &second;
    AI_DynTurretGetTargetInfo(&turret, &rider, &result);
    Test_Check(result.target == &first && near(result.m_XZDistFrom, 4.0f), "the first of two equal distances wins");
    second.actor.position0.x = -3.0f;
    AI_DynTurretGetTargetInfo(&turret, &rider, &result);
    Test_Check(result.target == &second && rider.anchorTarget == &second, "the nearer player wins");

    g_gameSettings.counters.teams = 1;
    second_record.rank = 1;
    AI_DynTurretGetTargetInfo(&turret, &rider, &result);
    Test_Check(result.target == &first, "a team mate of the owner is passed over");
    track.segment.range = 0.0f;
    AI_DynTurretGetTargetInfo(&turret, &rider, &result);
    Test_Check(result.target == nullptr, "no range reaches nobody");
    g_transientPlayerList = nullptr;
}

static void check_turret_segment(void)
{
    static LevelActor owner;
    static struct NavigationTrack track;
    static Dest rider;

    memset(&owner, 0, sizeof owner);
    memset(&track, 0, sizeof track);
    memset(&rider, 0, sizeof rider);
    owner.definition = &track;

    rider.cueTimer = -5.0f;
    rider.positionA0 = (CVector3){1.0f, 2.0f, 3.0f};
    Turret_Move(&owner, &rider, 0, nullptr);
    Test_Check(rider.cueTimer == 0.0f && near(rider.previousPosition.x, 1.0f) && near(rider.previousPosition.z, 3.0f),
               "a throttle below the segment rests at its start");
    track.segment.segmentRadius = 8.0f;
    track.segment.segmentRise = 6.0f;
    track.segment.segmentLength = 5.0f;
    rider.cueTimer = 5.0f;
    Turret_Move(&owner, &rider, 0, nullptr);
    Test_Check(rider.cueTimer == 1.0f && near(rider.previousPosition.y, 8.0f) && near(rider.previousPosition.z, 11.0f),
               "a throttle past the segment rests at its end");
    rider.cueTimer = 0.25f;
    Turret_Move(&owner, &rider, 2, nullptr);
    Test_Check(rider.cueTimer == 0.25f, "no target leaves the throttle");

    bool turned_back = false;
    rider.cueTimer = 0.0f;
    for (int frame = 0; frame < 200; frame++) {
        Turret_Move(&owner, &rider, 1, nullptr);
        Test_Check(rider.cueTimer >= 0.0f && rider.cueTimer <= 1.0f, "a rocking throttle stays on the segment");
        turned_back = turned_back || rider.motionPhase == 1;
    }
    Test_Check(turned_back, "a rocking throttle turns back at the end");

    static struct MenuRules definition;
    memset(&definition, 0, sizeof definition);
    owner.definition = &definition;
    Test_Check(Turret_Anim_ACTIVATE(&owner, &rider) == 12100, "no activation animation has the default");
    definition.locked = -1;
    Test_Check(Turret_Anim_ACTIVATE(&owner, &rider) == -1, "a named animation is kept");
}

static void check_damage(void)
{
    static const struct { s32 hits, health, stage; } blows[] = {
        {0, 100, 0}, {25, 75, 0}, {1, 74, 0}, {24, 50, 0}, {1, 49, 1}, {25, 24, 2}, {24, 0, 2},
    };
    static LevelActor actor;
    static struct Descriptor definition;
    static Dest state;
    CDamageInfo hit;

    memset(&actor, 0, sizeof actor);
    memset(&definition, 0, sizeof definition);
    memset(&state, 0, sizeof state);
    memset(&hit, 0, sizeof hit);
    actor.definition = &definition;
    definition.damage.flags = 1;
    for (u8 i = 0; i < 4; i++) {
        definition.damage.model[i] = (u8)(i + 10);
        definition.damage.time[i] = (u8)(i + 20);
    }
    memcpy(definition.damage.threshold, (const u8[]){75, 50, 25, 0}, 4);
    state.health = state.maxHealth = 100;
    s_requests = 0;
    for (size_t i = 0; i < sizeof blows / sizeof blows[0]; i++) {
        hit.m_Hits = blows[i].hits;
        DamageAI_ApplyHitEuropeanExtended(&actor, &state, &hit);
        Test_Check(state.health == blows[i].health, "the damage is taken");
        Test_Check(state.actionTimer == blows[i].stage + 10 && state.actionDuration == blows[i].stage + 20,
                   "the stage is that of the lowest threshold above the health left");
    }
    Test_Check(s_requests == 1 && s_requested_state == 1, "no health left breaks the actor once");

    definition.damage.flags = 0x42;
    state.health = 100;
    hit.flags = 0;
    hit.m_Hits = INT_MAX;
    DamageAI_ApplyHitEuropeanExtended(&actor, &state, &hit);
    Test_Check(state.health == 100, "a definition that takes only marked hits passes a plain one");
    hit.flags = 0x200;
    DamageAI_ApplyHitEuropeanExtended(&actor, &state, &hit);
    Test_Check(state.health == 0 && s_requested_state == 2, "the largest hit stops at zero");
    definition.damage.flags = 0;
    state.health = 100;
    DamageAI_ApplyHitEuropeanExtended(&actor, &state, &hit);
    Test_Check(state.health == 100, "a definition that takes no hit keeps its health");

    state.health = 5;
    hit.m_Hits = 4;
    s_requests = 0;
    Turret_DecreaseHealth(&actor, &state, &hit);
    Test_Check(state.health == 1 && s_requests == 0, "a turret with health left stands");
    hit.m_Hits = INT_MAX;
    Turret_DecreaseHealth(&actor, &state, &hit);
    Test_Check(state.health == 0 && s_requests == 1 && s_requested_state == 64, "a turret dies at zero");

    Test_Check(DamageAI_GetActivationSound(&actor, &state) == 21300, "no sound has the default");
}

static void check_collision_flags(void)
{
    static LevelActor actor;
    static BreakableDefinition breakable;
    static struct Descriptor damageable;
    static Dest state;

    memset(&actor, 0, sizeof actor);
    memset(&breakable, 0, sizeof breakable);
    memset(&damageable, 0, sizeof damageable);
    memset(&state, 0, sizeof state);

    actor.definition = &breakable;
    breakable.flags = 0x20;
    actor.flags = -1;
    Device_ClearCollisionFlagsOnHit(&actor, &state);
    Test_Check(actor.flags == -1, "an idle device keeps its flags");
    state.busy = 1;
    Device_ClearCollisionFlagsOnHit(&actor, &state);
    Test_Check((u32)actor.flags == 0xFFFFDEFFU, "a busy device clears its two collision flags");

    actor.definition = &damageable;
    damageable.damage.flags = -5; /* every bit but 0x4 */
    actor.flags = -1;
    DamageAI_ClearCollisionFlagsOnHit(&actor, &state);
    Test_Check(actor.flags == -1, "a definition without the flag keeps collision");
    damageable.damage.flags = 0x4;
    DamageAI_ClearCollisionFlagsOnHit(&actor, &state);
    Test_Check((u32)actor.flags == 0xFFFFDEFFU, "a definition with the flag clears collision");
}

static void check_trigger_delay(void)
{
    static const struct { s32 local, count; f32 delay; } crowds[] = {
        {0, 4, 8.0f}, {1, 0, 8.0f}, {1, 2, 8.0f}, {1, 3, 6.0f}, {1, 4, 4.0f}, {1, 5, 2.0f}, {1, 6, 0.0f},
    };
    static LevelActor actor;
    static AnimationTriggerResource resource;
    static Dest motion;

    memset(&actor, 0, sizeof actor);
    memset(&resource, 0, sizeof resource);
    memset(&motion, 0, sizeof motion);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Com_RngReseed(1);
    actor.definition = &resource;
    resource.trigger.delayMinimum = resource.trigger.delayMaximum = 8.0f;
    for (size_t i = 0; i < sizeof crowds / sizeof crowds[0]; i++) {
        g_gameSettings.local = crowds[i].local;
        g_gameSession.menu[0].m_ActiveList.count = crowds[i].count;
        MovingAI_ChooseTriggerDelay(&actor, &motion);
        Test_Check(near(motion.cueTimer, crowds[i].delay), "each player past two shortens the delay by a quarter");
    }
    g_gameSession.menu[0].m_ActiveList.count = 0;

    resource.trigger.enabled = 0;
    resource.trigger.firstAnimation = -1;
    motion.stateTimer = 9.0f;
    s_requests = 0;
    MovingAI_UpdateTriggerDelay(&actor, &motion);
    Test_Check(motion.stateTimer == 0.0f && s_requests == 0, "a disabled trigger with no animation resets");
    resource.trigger.enabled = 1;
    resource.trigger.animation = 7;
    motion.actionTimer = 0;
    motion.actionDuration = 0;
    motion.cueTimer = motion.stateTimer = 8.0f;
    MovingAI_UpdateTriggerDelay(&actor, &motion);
    Test_Check(s_requests == 0, "a spent trigger waits");
    motion.actionDuration = 1;
    MovingAI_UpdateTriggerDelay(&actor, &motion);
    Test_Check(s_requests == 1 && s_requested_state == 1, "a trigger fires exactly at its delay");
    resource.trigger.flags = 2;
    actor.flags = 0x200;
    MovingAI_UpdateTriggerDelay(&actor, &motion);
    Test_Check(s_requests == 1 && motion.stateTimer == 0.0f, "a guarded trigger restarts its wait");

    Test_Check(MovingAI_CanSpawnActorKind(INT_MIN) == 1 && MovingAI_CanSpawnActorKind(0) == 1 &&
                   MovingAI_CanSpawnActorKind(2126) == 1 && MovingAI_CanSpawnActorKind(INT_MAX) == 1,
               "only one actor kind is limited");
}

/**
 * Runs the device, barrel, turret and team wheel checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    check_clamped_turn();
    check_signed_angle();
    check_impact_slot();
    check_stick_slots();
    check_team_wheel();
    check_turret_targets();
    check_turret_segment();
    check_damage();
    check_collision_flags();
    check_trigger_delay();
    puts("devices and barrel edges: ok");
    return 0;
}
