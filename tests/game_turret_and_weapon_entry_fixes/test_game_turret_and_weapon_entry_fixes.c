/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A turret fed numbers it cannot aim with, and the weapon state request. The real units run from
 * the game library. Only the track goals and the track ride are stood in for. With a case name as
 * argument only that case runs. */
#include "AI/ENEMIES/TURRETAI.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "COMMON/OBJ.H"
#include "COMMON/PROBE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "WEAPONS/BARREL_UPDATETRACKGOALS.H"
#include "WEAPONS/WEAPONAI_FORWARDACTORSTATEREQUEST.H"
#include "test_check.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

extern s32 Turret_TrackTarget(NavActor *actor, struct Dest *state);
extern void Turret_Advance(struct LevelActor *actor, struct Dest *state);
extern int Turret_Anim_ACTIVATE(LevelActor *owner, struct Dest *behavior);
extern void Turret_Code_IDLE(struct LevelActor *actor, struct Dest *state);
extern void Turret_Code_FIRE(struct LevelActor *actor, struct Dest *state);
extern void Turret_Code_ACTIVATE(struct LevelActor *actor, struct Dest *state);
extern const unsigned int k_WeaponaiData3EncodedWordsBlock4[1];
extern f32 g_frameElapsedTime;

enum { TURRET_TYPE = 1035, TIMED_TURRET_TYPE = 1036 };

static NavActor turret;
static SharedPlayer target;
/* The turret's definition is its track record, read for its height as a resource of kind 1. */
static union {
    struct NavigationTrack track;
    Resource_u1 resource;
} turret_definition;
static Resource_u1 target_definition;

static SharedPlayer *moved_at;
static f32 turned;

void Barrel_UpdateTrackGoals(LevelActor *actor, struct Dest *tracker, CTargetInfo *goals,
                             s32 tracked, s32 anchor) {
    (void)actor;
    (void)tracker;
    (void)tracked;
    (void)anchor;
    goals[0] = (CTargetInfo){.m_XZDistFrom = 10.0f};
}

void AI_DynTurretGetTargetInfo(SharedPlayer *player, struct Dest *rider, CTargetInfo *result) {
    (void)player;
    (void)rider;
    *result = (CTargetInfo){.m_XZDistFrom = 10.0f};
}

void Turret_Move(LevelActor *owner, struct Dest *rider, s32 mode, SharedPlayer *aimed) {
    (void)owner;
    (void)rider;
    (void)mode;
    moved_at = aimed;
}

/* A turret at the origin facing its target ten units ahead. */
static void arrange(void) {
    memset(&turret, 0, sizeof turret);
    memset(&target, 0, sizeof target);
    memset(&turret_definition, 0, sizeof turret_definition);
    memset(&target_definition, 0, sizeof target_definition);
    turret_definition.resource.kind = 1;
    turret_definition.resource.value30 = 2.0f;
    target_definition.kind = 1;
    target_definition.value30 = 2.0f;

    CTurretIntelligence *segment = &turret_definition.track.segment;
    segment->m_SightRadius = 100.0f;
    segment->range = 50.0f;
    segment->m_FireAngle = 1.0f;
    segment->limit = 6.5f;
    segment->rate = 0.1f;

    turret.owner.type = TURRET_TYPE;
    turret.owner.definition = &turret_definition;
    turret.owner.behavior.state = -1;
    turret.owner.behavior.tilt.y = 1.0f;
    turret.owner.behavior.anchorTarget = &target;
    target.actor.definition = &target_definition;
    target.actor.position0.z = -10.0f;
    moved_at = nullptr;
    turned = 0.0f;
    g_frameElapsedTime = 0.5f;
}

static s32 track_once(void) {
    const f32 before = turret.owner.yaw;
    const s32 fire = Turret_TrackTarget(&turret, &turret.owner.behavior);
    turned = turret.owner.yaw - before;
    return fire;
}

static void check_finite_turret(void) {
    Test_Check(isfinite(turret.owner.yaw), "the turret keeps a finite yaw");
    Test_Check(isfinite(turret.owner.behavior.pitch), "the turret keeps a finite pitch");
}

static void check_identity(CQuatern q) {
    Test_Check(q.x == 0.0f && q.y == 0.0f && q.z == 0.0f && q.w == 1.0f,
               "an aim that is no number turns nothing");
}

static void case_aim(void) {
    const f32 bad[] = {NAN, INFINITY, -INFINITY};

    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        for (int axis = 0; axis < 3; axis++) {
            f32 value[3] = {0.0f, 0.0f, 1.0f};
            value[axis] = bad[i];
            CVector3 aim = {value[0], value[1], value[2]};
            check_identity(CVector3_GetDirectionRotation2(&aim));
        }
    }
    arrange();
    turret.owner.behavior.tilt.x = NAN;
    CQuatern plane;
    Turret_BuildPlaneRot(&plane, &turret, &turret.owner.behavior);
    check_identity(plane);
}

static void case_target_position(void) {
    const f32 bad[] = {NAN, INFINITY};

    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        arrange();
        target.actor.position0.y = bad[i];
        Test_Check(track_once() == 0, "a target at no place is not fired at");
        Test_Check(moved_at == nullptr, "the turret does not ride toward a target at no place");
        check_finite_turret();

        arrange();
        turret.owner.position0.y = bad[i];
        Test_Check(track_once() == 0, "a turret at no place does not fire");
        check_finite_turret();
    }
}

static void case_target_height(void) {
    arrange();
    target_definition.value30 = NAN;
    track_once();
    check_finite_turret();
}

static void case_heading(void) {
    const f32 bad[] = {INFINITY, -INFINITY, NAN, 1.0e30f};

    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        arrange();
        turret.owner.yaw = bad[i];
        track_once();
        check_finite_turret();

        arrange();
        turret.owner.behavior.height9C = bad[i];
        track_once();
        Test_Check(isfinite(turret.owner.behavior.height9C),
                   "a rest heading that is no angle is put back");
        check_finite_turret();
    }
}

static void case_health(void) {
    static const struct {
        s32 health, hits, left;
    } rows[] = {
        {100, 30, 70},
        {100, 100, 0},
        {100, INT32_MAX, 0},
        {100, INT32_MIN, INT32_MAX},
        {INT32_MAX, -1, INT32_MAX},
        {INT32_MIN, 1, 0},
    };

    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        arrange();
        turret.owner.behavior.health = rows[i].health;
        CDamageInfo damage = {.m_Hits = rows[i].hits};
        Turret_DecreaseHealth(&turret.owner, &turret.owner.behavior, &damage);
        Test_Check(turret.owner.behavior.health == rows[i].left, "health stays within its range");
        Test_Check(turret.owner.behavior.state == (rows[i].left == 0 ? 64 : -1),
                   "only a turret without health dies");
    }
}

static void case_tracking(void) {
    arrange();
    Test_Check(track_once() == 1, "a target straight ahead is fired at");
    Test_Check(moved_at == &target, "the turret rides toward its target");
    check_finite_turret();

    arrange();
    target.actor.position0 = turret.owner.position0;
    track_once();
    check_finite_turret();

    arrange();
    Turret_Code_IDLE(&turret.owner, &turret.owner.behavior);
    Test_Check(turret.owner.behavior.state == 63, "an idle turret that sees its target fires");
    turret.owner.behavior.anchorTarget = nullptr;
    Turret_Code_FIRE(&turret.owner, &turret.owner.behavior);
    Test_Check(turret.owner.behavior.state == 62, "a firing turret without a target goes idle");
}

static void case_rates(void) {
    const f32 rates[] = {1.0f, 37.0f, 984.0f};

    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        arrange();
        turret.owner.yaw = 1.0f;
        g_frameElapsedTime = 15.0f / rates[i];
        track_once();
        Test_Check(fabsf(turned) <= 1.0f, "a turn never passes its goal");
        check_finite_turret();

        turret.owner.type = TIMED_TURRET_TYPE;
        turret.owner.behavior.actionDuration = 200;
        /* The float sum of many short frames drifts, so the end may come within a hundredth of the
         * time. */
        const int expected = (int)(675.0f / g_frameElapsedTime) + 1;
        const int slack = expected / 100 + 2;
        const int limit = expected + slack;
        int frames = 0;
        while (turret.owner.behavior.state != 64 && frames < limit) {
            Turret_Advance(&turret.owner, &turret.owner.behavior);
            frames++;
        }
        Test_Check(turret.owner.behavior.state == 64 && frames >= expected - slack,
                   "a timed turret ends after its time at any rate");
    }
}

static void case_entry(void) {
    arrange();
    Weaponai_ForwardActorStateRequest(&turret.owner, &turret.owner.behavior, 7);
    Test_Check(turret.owner.behavior.state == 7, "the state request is forwarded as given");
    Test_Check(k_WeaponaiData3EncodedWordsBlock4[0] == 8u, "the entry variant word is kept");

    arrange();
    Test_Check(Turret_Anim_ACTIVATE(&turret.owner, &turret.owner.behavior) != 0,
               "activation has an animation");
    Turret_Code_ACTIVATE(&turret.owner, &turret.owner.behavior);
    Test_Check(turret.owner.behavior.state == -1, "a turret still activating stays");
    turret.owner.behavior.busy = 1;
    Turret_Code_ACTIVATE(&turret.owner, &turret.owner.behavior);
    Test_Check(turret.owner.behavior.state == 62, "an activated turret goes idle");
}

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {
        {"aim", case_aim},
        {"target_position", case_target_position},
        {"target_height", case_target_height},
        {"heading", case_heading},
        {"health", case_health},
        {"tracking", case_tracking},
        {"rates", case_rates},
        {"entry", case_entry},
    };

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (argc < 2 || strcmp(argv[1], cases[i].name) == 0) {
            cases[i].run();
        }
    }
    puts("game_turret_and_weapon_entry_fixes: ok");
    return 0;
}
