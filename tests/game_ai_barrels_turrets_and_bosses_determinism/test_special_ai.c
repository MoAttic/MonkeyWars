/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the other non bot actors decide by: a tracker that holds a locked target for a time, the
 * surface an impact hits and the flag an approaching carrier brings home. */
#include <math.h>
#include <string.h>

#include "COMMON/FIELD_VEC_B0.H"
#include "match_roles.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJ.H"
#include "harness.h"

extern void Barrel_UpdateTrackGoals(LevelActor *actor, struct Dest *tracker, CTargetInfo *goals,
                                    s32 tracked, s32 anchor);
extern void Barrel_ApplyClampedTurn(void *actor, void *state, f32 turnLimit, f32 desiredTurn);
extern s32 Barrel_GetImpactSlot(void *actor);
extern void Action_UpdateBreakableProximity(LevelActor *self, struct Dest *hit);

static LevelActor g_actor;
static SharedPlayer g_carrier;
static Shared_PlayerSettingsRecord *const g_record = g_gameSettings.playerSettings;
static int g_impactType;


s32 InstHdr_GetActorType(void *actor) {
    (void)actor;
    return g_impactType;
}

static void spawn(int fill) {
    memset(&g_actor, fill, sizeof g_actor);
    memset(&g_actor.behavior, 0, sizeof g_actor.behavior);
    g_actor.yaw = 0.0f;
    g_actor.flags = 0x2100;
    g_actor.position0 = (CVector3){0.0f, 0.0f, 0.0f};
    Run_Know(&g_actor);
}

static void digest_goal(const CTargetInfo *goal) {
    Digest_Int(goal->kind);
    Digest_Int(goal->target != nullptr);
    Digest_Float(goal->m_DeltaAngle);
    Digest_Float(goal->m_DistFrom);
    Digest_Float(goal->m_XZDistFrom);
    Digest_Bytes(&goal->m_vTargetPos, sizeof goal->m_vTargetPos);
    Digest_Bytes(&goal->m_vXZTargetPos, sizeof goal->m_vXZTargetPos);
}

/* An actor keeps its lock for a time. */
static uint64_t alert_scenario(int hz, int variant, int fill) {
    static const f32 locks[] = {20.0f, 45.0f, 75.0f};
    const f32 dt = TICK_UNITS(hz);
    CTargetInfo goals[2];

    Run_Reset();
    spawn(fill);
    g_frameElapsedTime = dt;
    struct Dest *tracker = &g_actor.behavior;
    tracker->lockedTarget = &g_carrier;
    tracker->targetTimer = locks[variant];

    f32 locked = 0.0f;
    for (int tick = 0; tick < hz * 2; ++tick) {
        Run_ScrubStack(fill);
        memset(goals, fill, sizeof goals);
        const int tracked = tick % 2;
        Barrel_UpdateTrackGoals(&g_actor, tracker, goals, tracked, 0);
        if (tracker->lockedTarget != nullptr) {
            locked += dt;
        }
        Test_Check(tracker->targetTimer >= 0.0f, "a lock timer never runs below zero");
        Test_Check((tracker->targetTimer > 0.0f) == (tracker->lockedTarget != nullptr),
                   "the lock ends with its timer");

        digest_goal(&goals[0]);
        digest_goal(&goals[1]);
        Digest_Float(tracker->targetTimer);
    }
    Test_Check(locked >= locks[variant] - dt - 0.01f && locked <= locks[variant] + dt + 0.01f,
               "the lock lasts its time to within a tick");
    return g_outside.digest;
}

static void check_turn_edges(void) {
    Run_Reset();
    spawn(FILL_FIRST);
    g_frameElapsedTime = 0.0f;
    Barrel_ApplyClampedTurn(&g_actor, &g_actor.behavior, 1.0f, 2.0f);
    Test_Check(g_actor.yaw == 0.0f, "a zero step turns nothing");

    g_frameElapsedTime = 1.0e6f;
    Barrel_ApplyClampedTurn(&g_actor, &g_actor.behavior, 1.0f, -2.0f);
    Test_Check(g_actor.yaw == -2.0f, "an extreme step ends on the wanted turn");
    Barrel_ApplyClampedTurn(&g_actor, &g_actor.behavior, 0.0f, 1.0f);
    Test_Check(g_actor.yaw == -2.0f, "a turn limit of zero holds the actor");
}

static void check_impact_slots(void) {
    static const struct {
        int type, slot;
    } slots[] = {{1, 0},  {4, 1},  {6, 2},  {8, 3},  {9, 4}, {12, 5},
                 {14, 6}, {16, 7}, {18, 8}, {20, 9}, {0, 3}, {99999, 3}};
    Run_Reset();
    memset(&g_carrier, 0, sizeof g_carrier);
    g_carrier.record = g_record;
    for (size_t i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        g_impactType = slots[i].type;
        Test_Check(Barrel_GetImpactSlot(&g_carrier) == slots[i].slot,
                   "each actor type has its impact slot");
    }
    g_impactType = 100;
    g_carrier.actor.kind = 1;
    g_carrier.actor.flags = 0x100000;
    Test_Check(Barrel_GetImpactSlot(&g_carrier) == 4, "a player takes the body slot");
    g_carrier.fxFlags = 0x400;
    Test_Check(Barrel_GetImpactSlot(&g_carrier) == 9, "a shielded player takes the shield slot");
}

/* A carrier walks up to its flag stand. The stand scores once, inside its radius. */
static uint64_t homecoming_scenario(int hz, int variant, int fill) {
    static const struct {
        f32 speed, side;
    } inputs[] = {{2.0f, 0.0f}, {5.0f, 0.0f}, {2.0f, 50.0f}};
    static ActorDefinitionHeader stand;
    const f32 dt = TICK_UNITS(hz);

    Run_Reset();
    spawn(fill);
    g_frameElapsedTime = dt;
    stand = (ActorDefinitionHeader){0};
    g_actor.definition = &stand;
    g_actor.type = 1619;
    g_actor.behavior.state = 1;

    memset(&g_carrier, fill, sizeof g_carrier);
    *g_record = (Shared_PlayerSettingsRecord){0};
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    Test_Check(G_FlagClaim(g_record), "the carrier has the flag");
    g_record->rank = (u8)variant;
    g_carrier.record = g_record;
    g_carrier.view = nullptr;
    g_carrier.next = nullptr;
    g_transientPlayerList = &g_carrier;
    g_outside.transientPlayer = &g_carrier;
    Run_Know(&g_carrier);

    f32 along = 400.0f;
    f32 scoredAt = -1.0f;
    for (int tick = 0; tick < hz * 5; ++tick) {
        Run_ScrubStack(fill);
        along = fmaxf(0.0f, along - inputs[variant].speed * dt);
        g_carrier.actor.position0 = (CVector3){inputs[variant].side, 0.0f, along};
        Action_UpdateBreakableProximity(&g_actor, &g_actor.behavior);
        const f32 distance = hypotf(inputs[variant].side, along);
        if (scoredAt < 0.0f && g_outside.calls[CALL_SCORE] > 0) {
            scoredAt = distance;
        }
        Test_Check(g_outside.calls[CALL_SCORE] <= 1, "a flag scores once");
        Digest_Float(distance);
        Digest_Int(G_HasFlag(g_record));
    }
    Test_Check(scoredAt >= 0.0f && scoredAt < 123.0f &&
                   scoredAt >= 123.0f - inputs[variant].speed * dt - 0.01f,
               "the flag scores on the first tick inside the radius of the stand");
    Digest_Float(scoredAt);
    return g_outside.digest;
}

int main(void) {
    check_turn_edges();
    check_impact_slots();
    Matrix_Check("alert", alert_scenario, 3);
    Matrix_Check("homecoming", homecoming_scenario, 3);
    puts("ai_determinism_special_ai: ok");
    return 0;
}
