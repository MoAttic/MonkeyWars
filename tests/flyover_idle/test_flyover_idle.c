/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Under the camera that flies over an arena no one moves. With g_flyoverRun 0, the default, every
 * player and bot stands idle, whatever they did when it began. With 1 a held stick or the walk of a
 * bot runs in place. Both hold for the camera track of a cartridge level and for the tour of a pack
 * arena. The body update, the state tables, the track record, the tour and the cvars are real. */
#include "COMMON/AIPROFILE.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_STATE.H"
#include "COMMON/PROBE.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WEAPON_RECORD.H"
#include "COMMON/WORLD.H"
#include "PORT/FLYOVER.H"
#include "PORT/LEVEL_TOUR.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "assets/pack_additive.h"
#include "level/level_tour.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "test_check.h"

#include <string.h>

extern float g_frameElapsedTime;
extern void Player_UpdateBodyMovementAndActions(SharedPlayer *player);

/* What a player stands in while the body runs. */
#define QUIET(symbol)                                                                              \
    int quiet_##symbol(void) __asm__("__wrap_" #symbol);                                           \
    int quiet_##symbol(void) {                                                                     \
        return 0;                                                                                  \
    }
QUIET(Sys_Engine)
QUIET(Scene_LevelsVfs)
QUIET(LevelTour_Free)
QUIET(Portal_UpdateActorCurrentNode)
QUIET(Scene_UpdateMovementTriggers)
QUIET(G_LevelThingsKill)
QUIET(G_EffectMix)
QUIET(G_SoundAt)
QUIET(Player_UpdatePlayerEffectLights)
QUIET(Playerai_UpdateModelBlend)
QUIET(TeamSelect_UpdateDraftPanel)
QUIET(Cteamselect_UpdateTeamWheel)
QUIET(ItemMenu_UpdateToggleMenu)
QUIET(ContPad_PlaceController)
QUIET(Scene_ChangeInstanceModel)
QUIET(Gobjinst_UpdateActorGroundRotation)
QUIET(Gobjinst_UpdateActorRootDisplacement)
QUIET(Gobjinst_ChooseAnimationVariant)
QUIET(Actor_ApplySupportingPlatformMotion)
QUIET(use_hd_weapon_models)
QUIET(use_hd_actor_weapon_models)
void *no_model_entry(void *actor) __asm__("__wrap_InstHdr_FindActorModelEntry");
void *no_model_entry(void *actor) {
    return (void)actor, nullptr;
}

enum { STAND = 2, WALK = 3, CROUCH = 4, JUMP = 6, WADE = 10, FLOAT_MOVING = 12, FALL = 22 };
enum { ARENA_TRACK = 601, PICKUP_TRACK = 500, PACK_LEVEL = 40, WEAPON = 1, FRAMES = 60 };
enum { TOUR_MODE = 12, MATCH_MODE = 13 };
static const float TRACK_END = 100.0f;

typedef enum Camera { CAMERA_TRACK, CAMERA_TOUR, CAMERAS } Camera;
typedef struct Wish {
    float lift, strafe, stick;
    s32 runs; /* the animation of a walk that has speed */
} Wish;

static const Wish FORWARD = {.lift = 1.0f, .runs = 2010};
static const Wish wishes[] = {{.lift = 1.0f, .runs = 2010},
                              {.lift = -1.0f, .runs = 2015},
                              {.strafe = -1.0f, .runs = 2050},
                              {.strafe = 1.0f, .runs = 2060}};
enum { WISHES = sizeof wishes / sizeof wishes[0] };

static MoTechCvarRegistry *cvars;
static SharedPlayer player;
static Shared_PlayerSettingsRecord record;
static AiController brain;
static WeaponRecord weapon;
static uintptr_t weapon_states[8];
static _Alignas(16) u8 definition[1024];
static Wish wish;
static bool grounded;
static s32 asked; /* the animation asked for last */

MoTechCvarRegistry *own_cvars(MoTechEngine *engine) __asm__("__wrap_motech_engine_cvars");
MoTechCvarRegistry *own_cvars(MoTechEngine *engine) {
    return (void)engine, cvars;
}

const Pack_Arena *own_arena(uint32_t level) __asm__("__wrap_Pack_ArenaByLevel");
const Pack_Arena *own_arena(uint32_t level) {
    static const Pack_Arena arena = {
        .level = PACK_LEVEL, .name = "fixture:hall", .directory = "levels/fixture/hall"};
    return level == PACK_LEVEL ? &arena : nullptr;
}

int own_tour(MoTechVfs *vfs, const char *directory, LevelTour **out, char *why,
             size_t capacity) __asm__("__wrap_LevelTour_Load");
int own_tour(MoTechVfs *vfs, const char *directory, LevelTour **out, char *why, size_t capacity) {
    static int tour;
    (void)vfs, (void)directory, (void)why, (void)capacity;
    *out = (LevelTour *)&tour;
    return MOTECH_OK;
}

/* The bot asks to walk with every thought. */
void think(AiController *mind) __asm__("__wrap_Nav_UpdateComputerPlayerStatus");
void think(AiController *mind) {
    Test_Check(mind == &brain, "a bot thinks with its own brain");
    player.liftInput = wish.lift;
    player.strafe = wish.strafe;
    player.stick = wish.stick;
}

s32 on_ground(void *actor) __asm__("__wrap_InstHdr_GetActorMotionState");
s32 on_ground(void *actor) {
    return (void)actor, grounded;
}

int move(LevelActor *actor, CVector3 to, void *collision,
         f32 step) __asm__("__wrap_Unicol_MoveActorWithCollision");
int move(LevelActor *actor, CVector3 to, void *collision, f32 step) {
    (void)collision, (void)step;
    actor->position0 = to;
    return 0;
}

s32 ask(void *actor, s32 animation, s32 blending) __asm__("__wrap_Gobjinst_RequestAnimationKind");
s32 ask(void *actor, s32 animation, s32 blending) {
    (void)actor, (void)blending;
    asked = animation;
    return 1;
}

static struct Shared_MenuContext *track(void) {
    return g_cinemaSequenceState;
}

static void option(bool runs) {
    Test_Check(motech_cvar_set(cvars, "g_flyoverRun", runs ? "1" : "0") == MOTECH_OK,
               "the option turns");
}

/* A fighter that stands in a match with no camera in the air. */
static void reset(bool bot) {
    static ControllerProfile pad;
    memset(&player, 0, sizeof player);
    memset(&record, 0, sizeof record);
    memset(&brain, 0, sizeof brain);
    memset(&weapon, 0, sizeof weapon);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(track(), 0, sizeof *track());
    track()->resourceDC = -1;
    g_gameSettings.local = 1;
    g_gameSession.mode = MATCH_MODE;
    g_world.frozen = 0;
    g_frameElapsedTime = GAME_AUTHORED_STEP;
    Game_AuthoredFrameNote(true);
    weapon.states = weapon_states;
    g_weaponInfoByType[WEAPON] = &weapon;
    ((struct Model *)definition)->flags = 2;
    ((Resource_u1 *)definition)->value20 = 1.0f;
    record.locked = bot;
    record.yawSensitivity = record.sensitivity = 128;
    brain.player = (void *)&player;
    player.record = &record;
    player.controller = &pad;
    player.aiController = &brain;
    player.computerControlled = bot;
    player.actor.kind = 1;
    player.actor.definition = definition;
    player.actor.rotation.w = 1.0f;
    player.weapon.behavior.animation = &player;
    player.selectedWeapon = player.requestedWeapon = WEAPON;
    player.character = g_playerActionStateHandlers;
    player.actionState = STAND;
    player.animationId = player.previousAnimationId = 1;
    player.health = 25600;
    player.runType = 1;
    wish = (Wish){0};
    grounded = true;
    asked = 1;
}

static void step(int frames) {
    for (int i = 0; i < frames; ++i) {
        if (player.computerControlled == 0) {
            player.liftInput = wish.lift;
            player.strafe = wish.strafe;
            player.stick = wish.stick;
        }
        Player_UpdateBodyMovementAndActions(&player);
    }
}

/* The level load asks for the track, and the frame ends before it is active. */
static void ask_for_track(s32 key) {
    track()->requestE0 = key;
    track()->resourceDC = 5;
}

static void fly(Camera camera) {
    if (camera == CAMERA_TOUR) {
        Test_Check(G_LevelIntroMode(3010 + 10 * PACK_LEVEL) == TOUR_MODE,
                   "the pack arena has a tour");
        g_gameSession.mode = TOUR_MODE;
        Test_Check(G_LevelTourFlies(nullptr), "the tour flies");
        return;
    }
    if (track()->requestE0 == 0)
        track()->requestE0 = ARENA_TRACK;
    track()->resourceDC = -1;
    track()->active = 1;
    track()->start = 0.0f;
    track()->end = TRACK_END;
    track()->time = 1.0f;
}

static void land(void) {
    track()->active = 0;
    g_gameSession.mode = MATCH_MODE;
    Test_Check(!Player_FlyoverFlies(), "no camera flies");
}

static bool stands_at(CVector3 place, s32 animation) {
    const CVector3 now = player.actor.position0;
    return now.x == place.x && now.y == place.y && now.z == place.z &&
           player.animationId == animation && asked == animation;
}

/* Every frame of the flyover shows the idle pose at the same place, inside the window of a track
 * and after it. */
static void check_idle(Camera camera, s32 state, s32 animation, const char *what) {
    const CVector3 place = player.actor.position0;
    for (int frame = 0; frame < 2 * FRAMES; ++frame) {
        if (camera == CAMERA_TRACK && frame == FRAMES)
            track()->time = TRACK_END + 1.0f;
        step(1);
        Test_Check(player.actionState == state && stands_at(place, animation), what);
        Test_Check(player.movementSpeed == 0.0f && player.sideSpeed == 0.0f &&
                       player.bobSpeed >= 0.0f,
                   "nothing moves");
    }
}

/** The option starts at 0. */
static void the_default_is_idle(void) {
    Test_Check(!strcmp(Sys_CvarText(cvars, "g_flyoverRun"), "0"), "the bug starts off");
    reset(false);
    Test_Check(!Player_FlyoverHoldsIdle() && !Player_FlyoverRunsInPlace(&player),
               "no camera holds no one");
    for (Camera camera = CAMERA_TRACK; camera < CAMERAS; ++camera) {
        reset(false);
        fly(camera);
        Test_Check(Player_FlyoverHoldsIdle(), "a flyover holds the players from the start");
        land();
    }
}

static void nobody_starts_to_walk(Camera camera, bool bot) {
    option(false);
    for (size_t i = 0; i < WISHES; ++i) {
        reset(bot);
        wish = wishes[i];
        fly(camera);
        check_idle(camera, STAND, 1, "a wish to move leaves everyone standing");
        land();
        step(3);
        Test_Check(player.actionState == WALK && player.animationId == wishes[i].runs,
                   "the match takes the same wish");
    }
}

/* The players take a tick between the request of the track and its start. */
static void nobody_slips_in_before_the_track(bool bot) {
    option(false);
    reset(bot);
    wish = FORWARD;
    ask_for_track(ARENA_TRACK);
    const CVector3 place = player.actor.position0;
    step(1);
    Test_Check(player.actionState == STAND && stands_at(place, 1),
               "the request already holds the players");
    fly(CAMERA_TRACK);
    check_idle(CAMERA_TRACK, STAND, 1, "and the window freezes no run");
}

static void a_walk_stops(Camera camera, bool bot) {
    option(false);
    for (size_t i = 0; i < WISHES; ++i) {
        reset(bot);
        wish = wishes[i];
        step(FRAMES);
        Test_Check(player.actionState == WALK && player.animationId == wishes[i].runs,
                   "the walk is on");
        fly(camera);
        check_idle(camera, STAND, 1, "the flyover stops who walks");
        land();
    }
}

static void every_other_move_stops(Camera camera) {
    static const struct {
        s32 state, animation, still;
    } moves[] = {
        {CROUCH, 2661, 2660}, {WADE, 2210, 20}, {WADE, 2215, 20}, {FLOAT_MOVING, 2210, 20}};
    option(false);
    for (size_t i = 0; i < sizeof moves / sizeof moves[0]; ++i) {
        reset(false);
        wish = FORWARD;
        player.actionState = (s16)moves[i].state;
        player.animationId = moves[i].animation;
        player.movementSpeed = player.sideSpeed = player.forwardBoostSpeed = 20.0f;
        fly(camera);
        check_idle(camera, moves[i].state, moves[i].still,
                   "a crouch, a wade and a float stay where they are");
        land();
    }
    reset(false);
    wish.stick = 1.0f;
    player.animationId = 2910;
    fly(camera);
    check_idle(camera, STAND, 1, "no one turns on the spot");
    land();

    reset(false);
    player.actionState = JUMP;
    player.animationId = 2030;
    grounded = false;
    fly(camera);
    step(2);
    Test_Check(player.actionState == JUMP, "a jump goes on in the air");
    grounded = true;
    step(1);
    check_idle(camera, STAND, 1, "and ends where it lands");
    land();
}

/* The melee weapon has animations of its own. */
static void the_weapon_of_slot_0_is_still(void) {
    static WeaponRecord claws;
    option(false);
    reset(false);
    claws.states = weapon_states;
    g_weaponInfoByType[0] = &claws;
    player.selectedWeapon = player.requestedWeapon = 0;
    wish = FORWARD;
    step(FRAMES);
    Test_Check(player.animationId == 24105, "the walk with it");
    fly(CAMERA_TRACK);
    check_idle(CAMERA_TRACK, STAND, 24100, "stands with it");
}

/** A state change from outside the body update, such as the end of a wade or a word of a host,
 * starts no walk. */
static void no_state_change_starts_a_walk(void) {
    option(false);
    reset(false);
    fly(CAMERA_TRACK);
    Test_Check(Player_SetPlayerState(&player, &player.actor, WALK) == 0 &&
                   player.actionState == STAND,
               "who stands stays");
    player.actionState = WADE;
    player.movementSpeed = 20.0f;
    Test_Check(Player_SetPlayerState(&player, &player.actor, WALK) == 1 &&
                   player.actionState == STAND && player.movementSpeed == 0.0f &&
                   player.animationId == 1,
               "who leaves the water stands");
    player.actionState = FALL;
    Test_Check(Player_SetPlayerState(&player, &player.actor, STAND) == 1,
               "and everyone may stand up");
}

/* With the option on the run shows on every frame, at the same place, from the third one on. */
static void the_bug_runs_in_place(Camera camera, bool bot) {
    option(true);
    reset(bot);
    wish = FORWARD;
    if (camera == CAMERA_TRACK) {
        ask_for_track(ARENA_TRACK);
        step(1);
    }
    fly(camera);
    const CVector3 place = player.actor.position0;
    step(2);
    for (int frame = 0; frame < 2 * FRAMES; ++frame) {
        if (camera == CAMERA_TRACK && frame == FRAMES)
            track()->time = TRACK_END + 1.0f;
        step(1);
        Test_Check(player.actionState == WALK && stands_at(place, 2010),
                   "the option brings back the run in place");
    }
    wish = (Wish){0};
    step(2);
    Test_Check(player.actionState == STAND && stands_at(place, 1),
               "and it ends with the wish to move");
    wish = FORWARD;
    step(3);
    option(false);
    step(1);
    check_idle(camera, STAND, 1, "turned off in the air it stops at once");
    land();
}

/* The option is about the flyover of an arena. The track of a pickup or a boss stops the players as
 * it did. */
static void another_track_stays_frozen(void) {
    option(true);
    reset(false);
    wish = FORWARD;
    ask_for_track(PICKUP_TRACK);
    fly(CAMERA_TRACK);
    const CVector3 place = player.actor.position0;
    step(FRAMES);
    Test_Check(player.actionState == STAND && stands_at(place, 1),
               "the window of another track runs no walk");
}

int main(void) {
    cvars = motech_cvar_registry_create();
    Test_Check(cvars && Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    the_default_is_idle();
    for (Camera camera = CAMERA_TRACK; camera < CAMERAS; ++camera) {
        for (int bot = 0; bot < 2; ++bot) {
            nobody_starts_to_walk(camera, bot != 0);
            a_walk_stops(camera, bot != 0);
            the_bug_runs_in_place(camera, bot != 0);
        }
        every_other_move_stops(camera);
    }
    nobody_slips_in_before_the_track(false);
    nobody_slips_in_before_the_track(true);
    the_weapon_of_slot_0_is_still();
    no_state_change_starts_a_walk();
    another_track_stays_frozen();
    motech_cvar_registry_destroy(cvars);
    return 0;
}
