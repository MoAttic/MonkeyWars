/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The turret's target search, turn limit, rail travel, health and lifetime, and the clamped turn of
 * an aiming actor, at the edges: no players, ties, teams, range boundaries, hostile coordinates and
 * odd tick rates. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJ.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TYPES.H"
#include "test_check.h"

extern void AI_DynTurretGetTargetInfo(SharedPlayer *player, struct Dest *rider,
                                      CTargetInfo *result);
extern s32 Turret_TrackTarget(NavActor *actor, struct Dest *rider);
extern void Turret_Move(LevelActor *owner, struct Dest *rider, s32 mode, SharedPlayer *target);
extern void Turret_DecreaseHealth(struct LevelActor *actor, struct Dest *state,
                                  CDamageInfo *damage);
extern void Turret_Advance(struct LevelActor *actor, struct Dest *state);
extern void Barrel_ApplyClampedTurn(void *actor, void *state, f32 limit, f32 desired);
extern f32 Barrel_GetSignedAngleToPoint(void *actor, CVector3 point);

enum { SEATS = 8, UNITS_PER_SECOND = 30, TURRET_ACTOR = 1036, DESTROYED = 64 };
#define PI 3.14159265f

GameSession g_gameSession;
struct Shared_Game g_gameSettings;
struct CCollisionInfo2_t g_particleCollisionProbeResult;
CollisionResult *g_collisionCurrentActor;
float g_frameElapsedTime;
float k_turretAimHeightScale = 0.5f;
float k_turretTurnLimitThreshold = 6.28318596f;
float k_turretMaximumTurnScale = 0.5f;
float k_turretNegativeAimTolerance = 0.01f;
float k_turretPositiveAimTolerance = 0.01f;
float k_turretStateTimeout = 675.0f;

static SharedPlayer s_players[SEATS];
static SharedPlayer s_self;
static NavActor s_turret;
static struct NavigationTrack s_track;
static struct Dest s_rider;
static CollisionResult s_blocker;
static int s_walled;
static f32 s_turned;
static int s_destroyed;
static f32 s_rail_z;

f32 Graphu64_GetSquaredDistance(CVector3 *a, CVector3 *b) {
    return (a->x - b->x) * (a->x - b->x) + (a->y - b->y) * (a->y - b->y) +
           (a->z - b->z) * (a->z - b->z);
}
f32 Gobjinst_GetActorHeight(SharedPlayer *player) {
    (void)player;
    return 10.0f;
}
s32 CCollision_SweepPoint(SharedPlayer *player, CVector3 from, CVector3 to, char *result) {
    (void)player;
    (void)from;
    (void)to;
    (void)result;
    return s_walled;
}
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b) {
    *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z};
}
void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b) {
    *out = (CVector3){a->x + b->x, a->y + b->y, a->z + b->z};
}
void Graphu64_TransformDirectionTranspose(void *matrix, void *in, void *out) {
    (void)matrix;
    *(CVector3 *)out = *(CVector3 *)in;
}
void Graphu64_TransformPoint(void *matrix, void *in, void *out) {
    (void)matrix;
    (void)in;
    *(CVector3 *)out = (CVector3){0.0f, 0.0f, s_rail_z};
}
void BuildYawMatrix(void *matrix, f32 angle) {
    (void)matrix;
    (void)angle;
}
void Graphu64_InterpolateVector(CVector3 *out, f32 t, CVector3 *from, CVector3 *to) {
    *out = (CVector3){from->x + (to->x - from->x) * t, from->y + (to->y - from->y) * t,
                      from->z + (to->z - from->z) * t};
}
CQuatern CVector3_GetDirectionRotation2(CVector3 *direction) {
    (void)direction;
    return (CQuatern){0};
}
void MatrixFromQuaternion(f32 *rotation, f32 *matrix) {
    (void)rotation;
    (void)matrix;
}
f32 Graphu64_GetVerticalAngle(f32 *delta) {
    (void)delta;
    return 0.0f;
}
f32 Graphu64_ArcCos(f32 value) {
    return acosf(value);
}
void Graphu64_WrapPeriodicValue(f32 *value) {
    *value = remainderf(*value, 2.0f * PI);
}
void Barrel_AddActorYaw(void *actor, f32 delta) {
    ((LevelActor *)actor)->yaw += delta;
    s_turned = delta;
}
void Barrel_UpdateTrackGoals(LevelActor *actor, struct Dest *tracker, CTargetInfo *goals,
                             s32 tracked, s32 anchor) {
    (void)actor;
    (void)tracker;
    (void)goals;
    (void)tracked;
    (void)anchor;
}
void Barrel_SetLoopingSound(void *actor, void *state, s32 sound) {
    (void)actor;
    (void)state;
    (void)sound;
}
void Barrel_StopActorLoopingSound(void *actor, void *state) {
    (void)actor;
    (void)state;
}
s32 Actor_RequestActorState(void *actor, void *state, s32 action) {
    (void)actor;
    (void)state;
    s_destroyed += action == DESTROYED;
    return 1;
}

/** A turret at the origin, owned by its own player, with a number of other players listed at x =
 * 100, 200 and on. */
static void place(int players) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(s_players, 0, sizeof s_players);
    memset(&s_self, 0, sizeof s_self);
    memset(&s_turret, 0, sizeof s_turret);
    memset(&s_track, 0, sizeof s_track);
    memset(&s_rider, 0, sizeof s_rider);
    s_walled = 0;
    s_turned = 0.0f;
    s_destroyed = 0;
    s_rail_z = 0.0f;
    g_frameElapsedTime = 1.0f;
    s_self.record = &g_gameSettings.playerSettings[0];
    for (int i = 0; i < players; ++i) {
        s_players[i].record = &g_gameSettings.playerSettings[i];
        s_players[i].health = 100;
        s_players[i].actor.position0.x = 100.0f * (f32)(i + 1);
        s_players[i].next = i + 1 < players ? &s_players[i + 1] : NULL;
    }
    g_transientPlayerList = players > 0 ? (void *)&s_players[0] : NULL;
    s_track.segment.range = 1000.0f;
    s_track.segment.m_SightRadius = 1000.0f;
    s_track.segment.m_FireAngle = 0.5f;
    s_track.segment.rate = 10.0f;
    s_track.segment.limit = 7.0f;
    s_turret.player.actor.definition = (void *)&s_track;
    s_turret.player.actor.behavior.animation = &s_self;
    s_turret.player.actor.type = TURRET_ACTOR;
}

static SharedPlayer *search(void) {
    CTargetInfo found = {0};
    s_rider.anchorTarget = &s_self;
    AI_DynTurretGetTargetInfo(&s_turret.player, &s_rider, &found);
    Test_Check(found.target == s_rider.anchorTarget, "the rider and the result name one target");
    return s_rider.anchorTarget;
}

static void target_search(void) {
    const int sizes[] = {0, 1, 4, SEATS};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        place(sizes[i]);
        Test_Check(search() == (sizes[i] ? &s_players[0] : NULL),
                   "the nearest of any number of players");
    }
    place(4);
    for (int i = 0; i < 4; ++i) {
        s_players[i].actor.position0 = (CVector3){0.0f, 0.0f, i % 2 ? 50.0f : -50.0f};
    }
    Test_Check(search() == &s_players[0], "the first listed of equal distances wins");
    s_players[0].health = 0;
    Test_Check(search() == &s_players[1], "the dead are passed over");
    g_gameSettings.counters.teams = 1;
    s_self.record = &g_gameSettings.playerSettings[1];
    for (int i = 0; i < 4; ++i) {
        g_gameSettings.playerSettings[i].rank = (u8)(i / 2);
    }
    Test_Check(search() == &s_players[2], "team mates are passed over");

    place(1);
    s_players[0].actor.position0.x = 1000.0f;
    Test_Check(search() == NULL, "a player on the range is out of it");
    s_players[0].actor.position0.x = 999.0f;
    Test_Check(search() == &s_players[0], "a player inside the range is seen");
    s_walled = 1;
    g_collisionCurrentActor = &s_blocker;
    s_blocker.actor = &s_self.actor;
    Test_Check(search() == NULL, "a wall hides the player");
    s_blocker.actor = &s_players[0].actor;
    Test_Check(search() == &s_players[0], "a sweep stopped by the player sees the player");

    place(3);
    s_players[0].actor.position0 = (CVector3){NAN, 0.0f, 0.0f};
    s_players[1].actor.position0 = (CVector3){INFINITY, -INFINITY, 0.0f};
    Test_Check(search() == &s_players[2], "NaN and infinite positions are never in range");
    s_turret.player.actor.position0.x = NAN;
    Test_Check(search() == NULL, "a NaN turret sees nobody");
}

/** The turret of Player 1 and the turret of the bot of Player 2 pick each other's owner in a two player Trial without teams.
 * In a team Trial and in a run they pass over each other for the opponent. A turret of the level fires at all. */
static void trial_pair(void) {
    Shared_PlayerSettingsRecord *human = &g_gameSettings.playerSettings[0];
    Shared_PlayerSettingsRecord *partner = &g_gameSettings.playerSettings[1];
    for (int owner = 0; owner < 2; ++owner) {
        place(2);
        g_gameSettings.controllerMode = PARTNER_MODE_TWO_PLAYER;
        *partner = (Shared_PlayerSettingsRecord){.enabled = 1, .locked = 1, .partner = PARTNER_CHOSEN};
        human->enabled = 1;
        g_gameSettings.playerSettings[2] = (Shared_PlayerSettingsRecord){.enabled = 1, .locked = 1, .rank = 1};
        s_self.record = owner == 0 ? human : partner;
        s_self.computerControlled = (u8)owner;
        s_players[0].record = owner == 0 ? partner : human;
        s_players[0].computerControlled = (u8)(owner == 0);
        s_players[1].record = &g_gameSettings.playerSettings[2];
        s_players[1].computerControlled = 1;
        Test_Check(search() == &s_players[0], "without teams a turret of one player fires at the other");
        g_gameSettings.counters.teams = 1;
        Test_Check(search() == &s_players[1], "with teams it passes over its team mate for the opponent");
        g_gameSettings.counters.teams = 0;
        g_gameSettings.controllerMode = PARTNER_MODE_RUN;
        Test_Check(search() == &s_players[1], "in a run it passes over the other of the players");
        s_players[1].health = 0;
        Test_Check(search() == NULL, "with only the other player left in a run it fires at nobody");
        s_players[1].health = 100;
    }
    place(1);
    s_turret.player.actor.behavior.animation = NULL;
    Test_Check(search() == &s_players[0], "a turret of the level has no owner and fires at all");
}

/** In a regular Trial with two players the turret of an opponent fires at every person and at the partner, with and without
 * teams, and the turret of a person fires at the opponent. Without teams all fighters hold the same rank. */
static void trial_opponents(void) {
    enum { FIRST = 0, SECOND = 1, OPPONENT = 2, FIGHTERS = 3 };
    for (int row = 0; row < 4; ++row) {
        const bool teams = row % 2 != 0, partnered = row / 2 != 0;
        for (int target = FIRST; target < FIGHTERS; ++target) {
            place(1);
            g_gameSettings.controllerMode = PARTNER_MODE_TWO_PLAYER;
            g_gameSettings.counters.teams = teams;
            for (int i = 0; i < FIGHTERS; ++i) {
                const bool bot = i == OPPONENT || (i == SECOND && partnered);
                g_gameSettings.playerSettings[i] = (Shared_PlayerSettingsRecord){
                    .enabled = 1, .locked = bot, .rank = teams && i == OPPONENT,
                    .partner = bot && i == SECOND ? PARTNER_CHOSEN : PARTNER_NONE};
            }
            const int owner = target == OPPONENT ? FIRST : OPPONENT;
            s_self.record = &g_gameSettings.playerSettings[owner];
            s_self.computerControlled = s_self.record->locked;
            s_players[0].record = &g_gameSettings.playerSettings[target];
            s_players[0].computerControlled = s_players[0].record->locked;
            Test_Check(search() == &s_players[0], "the turret of an opponent and those of the players fire at the other side");
        }
    }
}

static void tracking_and_turn_limit(void) {
    place(0);
    s_turret.player.actor.yaw = 1.0f;
    Test_Check(Turret_TrackTarget(&s_turret, &s_rider) == 0, "nobody to fire at");
    Test_Check(s_turned == -1.0f, "an idle turret turns back to its rest heading");

    place(1);
    s_players[0].actor.position0 = (CVector3){0.0f, 0.0f, -100.0f};
    Test_Check(Turret_TrackTarget(&s_turret, &s_rider) == 1,
               "a player straight ahead is in the fire cone");
    Test_Check(s_turned == 0.0f, "and needs no turn");

    place(1);
    s_players[0].actor.position0 = (CVector3){-100.0f, 0.0f, 0.0f};
    Test_Check(Turret_TrackTarget(&s_turret, &s_rider) == 0,
               "a player at a right angle is outside the cone");
    Test_Check(fabsf(s_turned - PI / 2.0f) < 0.001f, "an unlimited turret turns the whole way");

    const f32 sides[] = {-100.0f, 100.0f};
    for (int i = 0; i < 2; ++i) {
        place(1);
        s_track.segment.limit = 1.0f;
        s_players[0].actor.position0 = (CVector3){sides[i], 0.0f, 0.0f};
        for (int tick = 0; tick < 20; ++tick) {
            (void)Turret_TrackTarget(&s_turret, &s_rider);
            Test_Check(fabsf(s_turret.player.actor.yaw) <= 0.5f + 0.001f,
                       "half the arc limit on each side");
        }
        Test_Check(fabsf(fabsf(s_turret.player.actor.yaw) - 0.5f) < 0.001f,
                   "the turret stops on its limit");
    }

    place(1);
    s_track.segment.range = 2000.0f;
    s_track.segment.m_SightRadius = 50.0f;
    s_players[0].actor.position0 = (CVector3){0.0f, 0.0f, -100.0f};
    Test_Check(Turret_TrackTarget(&s_turret, &s_rider) == 0,
               "a player past the sight radius is ignored");
}

static void clamped_turn(void) {
    LevelActor actor = {0};
    const int rates[] = {1, 37, 984};
    const f32 wanted[] = {-INFINITY, -1000.0f, -2.0f,   -0.001f, 0.0f,
                          0.001f,    2.0f,     1000.0f, INFINITY};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        g_frameElapsedTime = (f32)UNITS_PER_SECOND / (f32)rates[r];
        for (size_t w = 0; w < sizeof wanted / sizeof wanted[0]; ++w) {
            Barrel_ApplyClampedTurn(&actor, NULL, 1.5f, wanted[w]);
            Test_Check(isfinite(s_turned), "a turn is finite");
            Test_Check(fabsf(s_turned) <= fabsf(wanted[w]), "a turn never passes the wanted angle");
            Test_Check(fabsf(s_turned) <= 1.5f * g_frameElapsedTime + 0.0001f,
                       "a turn never passes the rate");
            Test_Check(s_turned * wanted[w] >= 0.0f, "a turn goes the wanted way");
        }
    }
}

/** Sizes of odd screens serve as odd ground plane offsets. */
static void signed_angle(void) {
    LevelActor actor = {0};
    const CVector3 points[] = {{1.0f, 0.0f, 1.0f},          {1337.0f, 0.0f, 777.0f},
                               {419.0f, 0.0f, -1999.0f},    {-20000.0f, 0.0f, 10984.0f},
                               {1.0e-18f, 0.0f, -1.0e-18f}, {-1.0e18f, 1.0e30f, 1.0e18f}};
    for (size_t i = 0; i < sizeof points / sizeof points[0]; ++i) {
        f32 angle = Barrel_GetSignedAngleToPoint(&actor, points[i]);
        Test_Check(isfinite(angle) && fabsf(angle) <= PI + 0.001f,
                   "the angle stays within half a turn");
        Test_Check(angle * points[i].x <= 0.0f, "the sign follows the side");
    }
    Test_Check(Barrel_GetSignedAngleToPoint(&actor, (CVector3){0.0f, 500.0f, 0.0f}) == 0.0f,
               "a point straight above has no angle");
}

static void rail_travel(void) {
    place(1);
    s_track.segment.segmentRadius = 100.0f;
    s_track.segment.segmentLength = 25.0f;
    s_track.segment.segmentAngle = 1.0f;
    const f32 offsets[] = {INFINITY, -INFINITY, NAN, 1.0e30f, -1.0e30f};
    for (size_t i = 0; i < sizeof offsets / sizeof offsets[0]; ++i) {
        s_rail_z = offsets[i];
        for (int tick = 0; tick < 100; ++tick) {
            Turret_Move(&s_turret.player.actor, &s_rider, 2, &s_players[0]);
            Test_Check(s_rider.cueTimer >= 0.0f && s_rider.cueTimer <= 1.0f,
                       "the rider stays on the rail");
        }
    }
    for (int tick = 0; tick < 100; ++tick) {
        Turret_Move(&s_turret.player.actor, &s_rider, 1, NULL);
        Test_Check(s_rider.cueTimer >= 0.0f && s_rider.cueTimer <= 1.0f,
                   "a patrol stays on the rail");
    }
    s_track.segment.segmentRadius = 0.0f;
    s_rider.cueTimer = 7.0f;
    Turret_Move(&s_turret.player.actor, &s_rider, 99, NULL);
    Test_Check(s_rider.cueTimer == 1.0f, "an unknown motion on a rail of no length still clamps");
}

static void health_and_lifetime(void) {
    place(0);
    CDamageInfo hit = {0};
    s_rider.health = 10;
    hit.m_Hits = 9;
    Turret_DecreaseHealth(&s_turret.player.actor, &s_rider, &hit);
    Test_Check(s_rider.health == 1 && s_destroyed == 0, "a turret survives on one point");
    hit.m_Hits = 2000000000;
    Turret_DecreaseHealth(&s_turret.player.actor, &s_rider, &hit);
    Test_Check(s_rider.health == 0 && s_destroyed == 1, "overkill stops at zero and destroys");

    const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        place(0);
        s_rider.actionDuration = 200;
        g_frameElapsedTime = (f32)UNITS_PER_SECOND / (f32)rates[r];
        int tick = 0;
        while (s_destroyed == 0 && tick < 100 * rates[r]) {
            Turret_Advance(&s_turret.player.actor, &s_rider);
            ++tick;
        }
        f32 seconds = (f32)tick / (f32)rates[r];
        Test_Check(seconds > 22.3f && seconds <= 23.6f,
                   "the lifetime is the same at any tick rate");
    }
}

int main(void) {
    target_search();
    trial_pair();
    trial_opponents();
    tracking_and_turn_limit();
    clamped_turn();
    signed_angle();
    rail_travel();
    health_and_lifetime();
    (void)printf("bot_edges_turrets: search, Trial pair, turn limit, rail, health and aim clamping\n");
    return 0;
}
