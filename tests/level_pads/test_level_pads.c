/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Two teleporters that lead onto each other and a spring, a fighter who walks into them and a bot whose route takes them.
 * The arena in play, the ground, the sound and the placement are stand ins. */
#include "PORT/LEVEL_PADS.H"

#include "AI/NAV/BEHAVIOR_STATE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "level/level_nav.h"
#include "level/level_things.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { LEVEL = 64, AIRBORNE = 6, STATES = 8, FLIGHT_STEPS = 4000 };
enum { NEAR_PAD, NEAR_WAY, FAR_PAD, SPRING, LEDGE, NODES };

extern CNavData g_navigationGraph;

#define WRAPS(symbol) __asm__("__wrap_" #symbol)

static uint32_t s_level;
static s32 s_grounded;
static bool s_has_cue, s_round_over;
static int s_cues, s_sounds, s_places;
static uint32_t s_sound;

uint32_t in_play(void) WRAPS(LevelThings_InPlay);
uint32_t in_play(void) { return s_level; }
s32 grounded(void *actor) WRAPS(InstHdr_GetActorMotionState);
s32 grounded(void *actor) { return (void)actor, s_grounded; }
s32 set_state(SharedPlayer *player, void *body, s32 state) WRAPS(Player_SetPlayerState);
s32 set_state(SharedPlayer *player, void *body, s32 state) {
    (void)body;
    if (s_round_over) return 0;
    player->actionState = (s16)state;
    return 1;
}
s32 set_behaviour(AiController *controller, s32 state) WRAPS(Scaled_SetBehaviourState);
s32 set_behaviour(AiController *controller, s32 state) {
    controller->state = state;
    return 1;
}
void place_at(SharedPlayer *player, CVector3 *place, f32 yaw) WRAPS(Player_PlacePlayerAt);
void place_at(SharedPlayer *player, CVector3 *place, f32 yaw) {
    player->actor.position0 = *place;
    player->actor.yaw = yaw;
    ++s_places;
}
bool level_cue(const char *cue, CVector3 position, intptr_t owner) WRAPS(G_PackLevelCue);
bool level_cue(const char *cue, CVector3 position, intptr_t owner) {
    (void)position, (void)owner;
    s_cues += strcmp(cue, "portal") == 0;
    return s_has_cue;
}
uint32_t sound_at(uint32_t cue, CVector3 position, intptr_t owner) WRAPS(G_SoundAt);
uint32_t sound_at(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)position, (void)owner;
    s_sound = cue;
    return ++s_sounds;
}

static struct { s32 stride, count; NavigationPoint records[NODES]; } s_points;
static struct { s32 stride, count; NavigationPortal records[5]; } s_links;
static SharedPlayer s_player;
static AiController s_brain;
static CCollisionInfo2_t s_air = {.GravityAcceleration = -2100.0f};
static struct ActionState s_states[STATES];

/** Metres: the near pad round 5 0 5, the far one round 25 6 5 and the spring round 5 0 15, which throws to 5 6 25. */
static void reset(void) {
    static const Pack_Teleporter teleporters[2] = {{{4, -1, 4}, {6, 1, 6}, {25, 6, 5}, 1.5f},
                                                   {{24, 5, 4}, {26, 7, 6}, {5, 0, 5}, -0.5f}};
    static const Pack_Spring spring = {{4, -1, 14}, {6, 1, 16}, {5, 6, 25}, 0.5f};
    static const CVector3 at[NODES] = {{250, 0, 250}, {250, 0, 450}, {1250, 300, 250}, {250, 0, 750}, {250, 300, 1250}};
    const Pack_ArenaFile file = {.teleporters = (Pack_Teleporter *)teleporters, .teleporter_count = 2,
                                 .springs = (Pack_Spring *)&spring, .spring_count = 1};
    Test_Check(LevelThings_Register(LEVEL, 0, 0, NULL, 0) == 0 && LevelThings_RegisterPads(LEVEL, &file) == 0,
               "the pads register");
    memset(&s_player, 0, sizeof s_player);
    memset(&s_brain, 0, sizeof s_brain);
    s_points.stride = (s32)sizeof s_points.records[0];
    s_points.count = NODES;
    for (int i = 0; i < NODES; ++i) s_points.records[i] = (NavigationPoint){at[i], 0};
    s_links.stride = (s32)sizeof s_links.records[0];
    s_links.count = 5;
    s_links.records[0] = (NavigationPortal){NEAR_PAD, FAR_PAD, LEVEL_LINK_TELEPORTER};
    s_links.records[1] = (NavigationPortal){FAR_PAD, NEAR_PAD, LEVEL_LINK_TELEPORTER};
    s_links.records[2] = (NavigationPortal){NEAR_WAY, NEAR_PAD, LEVEL_LINK_STEP};
    s_links.records[3] = (NavigationPortal){SPRING, LEDGE, LEVEL_LINK_SPRING};
    s_links.records[4] = (NavigationPortal){NEAR_WAY, SPRING, LEVEL_LINK_STEP};
    g_navigationGraph.points = &s_points;
    g_navigationGraph.m_nNavNodes = NODES;
    g_navigationGraph.m_pusNavLinks = &s_links;
    g_navigationGraph.m_nNavLinks = 5;
    for (int i = 0; i < STATES; ++i) s_states[i].collisionInfo = &s_air;
    s_player.character = s_states;
    s_player.aiController = &s_brain;
    s_player.health = 100;
    s_brain.player = &s_player;
    for (int i = 0; i < 4; ++i) s_brain.queue[i] = -1;
    s_level = LEVEL;
    s_grounded = 1;
    s_has_cue = s_round_over = false;
    s_cues = s_sounds = s_places = 0;
}

static void step_to(f32 x, f32 y, f32 z) {
    const CVector3 before = s_player.actor.position0;
    s_player.actor.position0 = (CVector3){x, y, z};
    G_LevelPadsTouch(&s_player, &before);
}

static void test_teleporter(void) {
    reset();
    s_brain.queue[0] = NEAR_PAD;
    s_brain.queue[1] = FAR_PAD;
    s_player.movementSpeed = 7.0f;
    step_to(250, 0, 350);
    Test_Check(s_places == 0, "beside the box nothing happens");
    step_to(250, 0, 299);
    Test_Check(s_places == 1 && s_player.actor.position0.x == 1250.0f && s_player.actor.position0.y == 300.0f,
               "the edge of the box sends the fighter to the destination");
    Test_Check(s_player.actor.yaw == 1.5f && s_player.movementSpeed == 7.0f, "with the yaw of the pad, and still running");
    Test_Check(s_cues == 1 && s_sounds == 1 && s_sound == 560, "an arena without the cue has the sound of the cartridge");
    Test_Check(s_brain.queue[0] == -1 && s_brain.queue[1] == -1 && s_brain.current == FAR_PAD,
               "a bot plans anew from where it came out");
    for (int i = 0; i < 100; ++i) step_to(1250.0f + (f32)(i % 40), 300, 250);
    s_brain.goal = s_brain.mode = FAR_PAD;
    Test_Check(s_places == 1, "the pad it came out on leaves it alone");
    step_to(1350, 300, 250);
    s_has_cue = true;
    step_to(1290, 300, 250);
    Test_Check(s_places == 2 && s_player.actor.position0.x == 250.0f && s_player.actor.yaw == -0.5f,
               "off the pad and on again leads back");
    Test_Check(s_brain.mode == NEAR_PAD && s_brain.goal == NEAR_PAD, "and a bot that wanted onto it gives that up");
    s_brain.goal = s_brain.mode = LEDGE;
    step_to(250, 0, 350);
    step_to(250, 0, 290);
    Test_Check(s_places == 3 && s_brain.mode == LEDGE && s_brain.goal == LEDGE, "while any other goal stays");
    Test_Check(s_cues == 3 && s_sounds == 1, "the cue of the arena is heard alone");
}

/** A bot that runs for something. On the teleporter it can not get it, and anywhere else it still can. */
static void test_chase(void) {
    for (int beside = 0; beside < 2; ++beside) {
        reset();
        s_brain.state = BEHAVIOR_OBJECT_CHASE;
        s_brain.mode = s_brain.goal = LEDGE;
        s_brain.destination = (CVector3){250, 0, beside ? 150 : 290};
        step_to(250, 0, 350);
        step_to(250, 0, 299);
        Test_Check(s_places == 1 && s_brain.state == (beside ? BEHAVIOR_OBJECT_CHASE : BEHAVIOR_ROAM),
                   "a teleporter ends the chase after what lies on it, and no other");
    }
}

/** A fighter in the air: a hop on a pad, a jump onto one and a walk on a floor over it. */
static void test_air(void) {
    reset();
    step_to(250, 0, 299);
    s_grounded = 0;
    step_to(1250, 400, 250);
    step_to(1250, 550, 250);
    step_to(1250, 340, 250);
    s_grounded = 1;
    step_to(1250, 300, 250);
    Test_Check(s_places == 1, "a hop out over the top of the box and back is no way off the pad");
    step_to(1350, 300, 250);
    s_grounded = 0;
    step_to(1290, 450, 250);
    Test_Check(s_places == 2, "a jump onto the pad takes it");

    reset();
    s_player.actor.position0 = (CVector3){250, 200, 400};
    step_to(250, 200, 290);
    Test_Check(s_places == 0, "a floor over the pad is not the pad");
}
static void test_nobody(void) {
    reset();
    s_player.health = 0;
    step_to(250, 0, 250);
    step_to(250, 0, 750);
    Test_Check(s_places == 0 && s_player.actor.position1.y == 0.0f, "a dead fighter stays");
    reset();
    s_level = 0;
    step_to(250, 0, 250);
    step_to(250, 0, 750);
    Test_Check(s_places == 0 && s_player.actor.position1.y == 0.0f, "a cartridge level has no pad");
}

/** Flies as CCollision_IntegrateGravityAndDrag moves a body, until the fighter is down at a height. A wall across z holds it
 * while it is lower than its top, and takes its speed. */
static void fly(f32 floor, f32 wall, f32 top) {
    const f32 seconds = 1.0f / 1000.0f;
    LevelActor *body = (LevelActor *)&s_player;
    s_grounded = 0;
    for (int i = 0; i < FLIGHT_STEPS && (body->position1.y > 0.0f || body->position0.y > floor); ++i) {
        const CVector3 before = body->position0;
        body->position0.x += body->position1.x * seconds;
        body->position0.y += (body->position1.y - 1050.0f * seconds) * seconds;
        body->position0.z += body->position1.z * seconds;
        body->position1.y -= 2100.0f * seconds;
        if (body->position0.z > wall && before.z <= wall && body->position0.y < top) {
            body->position0.z = before.z;
            body->position1.z = 0.0f;
        }
        s_player.movementSpeed = 5.0f; /* the stick is pushed all the way */
        G_LevelPadsTouch(&s_player, &before);
        Test_Check(s_player.movementSpeed == 0.0f, "no step of its own counts in a flight");
    }
    s_grounded = 1;
    step_to(body->position0.x, floor, body->position0.z);
    Test_Check(s_brain.linkTraversalPhase == 0, "the flight ends on the floor");
}

static void test_spring(void) {
    reset();
    s_player.movementSpeed = s_player.sideSpeed = s_player.forwardBoostSpeed = s_player.boostStrength = 9.0f;
    s_grounded = 0;
    step_to(220, 40, 720);
    Test_Check(s_player.actor.position1.y == 0.0f, "a fighter over the pad is not thrown");
    s_grounded = 1;
    step_to(220, 0, 720);
    Test_Check(s_player.actionState == AIRBORNE && s_player.actor.position1.y > 0.0f, "one who stands on it is");
    Test_Check(s_player.movementSpeed == 0.0f && s_player.sideSpeed == 0.0f && s_player.forwardBoostSpeed == 0.0f &&
                   s_player.boostStrength == 0.0f,
               "its own run ends");
    const f32 up = s_player.actor.position1.y;
    step_to(220, 0, 720);
    Test_Check(s_player.actor.position1.y == up, "it is thrown once");
    fly(300.0f, 1e6f, 0.0f);
    Test_Check(fabsf(s_player.actor.position0.x - 250.0f) < 2.0f && fabsf(s_player.actor.position0.z - 1250.0f) < 2.0f,
               "from the edge of the pad it lands at the landing");

    reset();
    step_to(250, 0, 750);
    fly(300.0f, 800.0f, 200.0f);
    Test_Check(fabsf(s_player.actor.position0.x - 250.0f) < 2.0f && fabsf(s_player.actor.position0.z - 1250.0f) < 10.0f,
               "a wall beside the pad holds it back and it still lands there");

    reset();
    s_round_over = true;
    step_to(250, 0, 750);
    Test_Check(s_player.actor.position1.y == 0.0f, "after the round nobody is thrown");
}

static void test_flight(void) {
    reset();
    Test_Check(!G_LevelPadsFlight(&s_brain), "a bot on its feet is not in flight");
    step_to(250, 0, 750);
    Test_Check(s_brain.current == LEDGE && s_brain.queue[0] == -1, "a thrown bot plans from the landing");
    Test_Check(G_LevelPadsFlight(&s_brain) && s_brain.holdMovement == 1 && s_brain.routeComplete == 0,
               "it holds still on the way up, before it has left the ground");
    Test_Check(s_brain.destination.z > s_player.actor.position0.z, "it looks where it flies");
    s_grounded = 0;
    s_player.actor.position1 = (CVector3){0.0f, -300.0f, 0.0f};
    Test_Check(G_LevelPadsFlight(&s_brain), "and on the way down");
    Test_Check(hypotf(s_brain.destination.x - s_player.actor.position0.x, s_brain.destination.z - s_player.actor.position0.z) >
                   1.0f,
               "a straight fall keeps its look");
    s_grounded = 1;
    s_player.actor.position1.y = 0.0f;
    Test_Check(G_LevelPadsCarrier(&s_brain) != NULL, "the spring carries it until its step ends on the floor");
    step_to(250, 300, 1250);
    Test_Check(!G_LevelPadsFlight(&s_brain) && G_LevelPadsCarrier(&s_brain) == NULL, "the landing gives it back to its route");
    s_brain.linkTraversalPhase = 9;
    step_to(250, 300, 1250);
    Test_Check(s_brain.linkTraversalPhase == 0, "a flight from a spring that this arena lacks ends");
}

static bool leads_to(int node) {
    const CVector3 *at = &s_points.records[node].position;
    return s_brain.destination.x == at->x && s_brain.destination.y == at->y && s_brain.destination.z == at->z;
}

static void test_approach(void) {
    reset();
    s_brain.current = NEAR_PAD;
    s_brain.queue[0] = FAR_PAD;
    s_player.actor.position0 = (CVector3){250, 0, 400};
    Test_Check(G_LevelPadsApproach(&s_brain, &s_links.records[0]) && leads_to(NEAR_PAD),
               "a bot goes onto the pad and not to where it leads");
    s_player.actor.position0 = (CVector3){250, 0, 260};
    Test_Check(G_LevelPadsApproach(&s_brain, &s_links.records[0]) && leads_to(NEAR_WAY),
               "a bot that stands in the teleporter steps off it first");
    s_brain.current = FAR_PAD;
    Test_Check(!G_LevelPadsApproach(&s_brain, &s_links.records[0]), "past the link its route goes on");
    s_brain.current = SPRING;
    s_brain.queue[0] = LEDGE;
    s_player.actor.position0 = (CVector3){250, 0, 600};
    Test_Check(G_LevelPadsApproach(&s_brain, &s_links.records[3]) && leads_to(SPRING), "a bot goes onto the spring");
    s_brain.current = NEAR_WAY;
    s_brain.queue[0] = NEAR_PAD;
    Test_Check(!G_LevelPadsApproach(&s_brain, &s_links.records[2]), "a step is no pad");
    s_brain.current = NEAR_PAD;
    s_brain.queue[0] = FAR_PAD;
    s_level = 0;
    Test_Check(!G_LevelPadsApproach(&s_brain, &s_links.records[0]), "a cartridge level keeps its own way");
}

int main(void) {
    test_teleporter();
    test_chase();
    test_air();
    test_nobody();
    test_spring();
    test_flight();
    test_approach();
    puts("level_pads: ok");
    return 0;
}
