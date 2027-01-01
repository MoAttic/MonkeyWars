/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The motions of the game that step on each call, each run tick by tick at every tick rate: the springs of the aim marker,
 * the spin and the lift of a fighter in a current, the turn of a platform on its path, the height of the camera over a
 * surface, the near pull of a force marker and the random frame of a ribbon. Each one moves as far in a time as on the
 * cartridge. */
#include "tick_clock.h"

#include "COMMON/AIPROFILE.H"
#include "CAMERA/GAMEOBJECT_MOVETOXZKEEPHEIGHT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "RENDER/MOVINGAI.H"
#include "RENDER/TRIGGERED_UPDATETRIGGEREDMOTION.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

extern float g_frameElapsedTime;
extern void Playerai_UpdateAimAndLockMarker(SharedPlayer *player);
extern void Playerai_UpdateModelBlend(void *player, void *body, f32 frameStep);
extern void Playerai_ApplyPlayerForces(void *players, void *particle, f32 frameStep);
extern s32 Fx_SelectAnimationFrame(ItemMenuRenderNode *state, AnimationFrameDefinition *definition, s32 *frameCount);
extern s32 Fx_UpdateRibbonLifetime(void *owner, ItemMenuRenderNode *state);

/* ---- what surrounds the motions ---- */

s32 open_air(void) __asm__("__wrap_CCollision_SweepPoint");
s32 open_air(void) {
    return 0;
}

void level_eye(void *player, f32 *matrix) __asm__("__wrap_Player_BuildPlayerViewTransform");
void level_eye(void *player, f32 *matrix) {
    (void)player;
    memset(matrix, 0, 16 * sizeof *matrix);
    matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
}

void eye_at_origin(void *player, f32 *origin) __asm__("__wrap_Player_GetPlayerViewTranslation");
void eye_at_origin(void *player, f32 *origin) {
    (void)player;
    origin[0] = origin[1] = origin[2] = 0.0f;
}

CQuatern no_aim(void *actor) __asm__("__wrap_Gobjinst_BuildActorAimQuaternion");
CQuatern no_aim(void *actor) {
    (void)actor;
    return (CQuatern){0};
}

static struct PathMotionWaypoint s_waypoint;
void *route_point(void *cursor) __asm__("__wrap_Playerai_GetRouteCursorPoint");
void *route_point(void *cursor) {
    (void)cursor;
    return &s_waypoint;
}

void *route_next_point(void *cursor) __asm__("__wrap_Playerai_GetRouteCursorNextPoint");
void *route_next_point(void *cursor) {
    (void)cursor;
    return &s_waypoint;
}

static ModelBlend s_surface;
void *surface_under(void *actor) __asm__("__wrap_InstHdr_FindActorModelEntry");
void *surface_under(void *actor) {
    (void)actor;
    return &s_surface;
}

static uint32_t s_draws; /* the ribbon frames drawn at random */
MoTechRng *any_generator(Com_RngModule module) __asm__("__wrap_Com_RngLocal");
MoTechRng *any_generator(Com_RngModule module) {
    (void)module;
    return nullptr;
}

int next_in_turn(MoTechRng *rng, uint32_t low, uint32_t high, uint32_t *value) __asm__("__wrap_motech_rng_range_u32");
int next_in_turn(MoTechRng *rng, uint32_t low, uint32_t high, uint32_t *value) {
    (void)rng;
    *value = low + s_draws++ % (high - low);
    return MOTECH_OK;
}

/** Passes one tick, the step of the world with it. */
static void next(int hz) {
    Tick_Next(hz);
    g_frameElapsedTime = Game_StepUnits(1.0 / hz);
}

static bool close_to(double got, double want, double within) {
    return fabs(got - want) <= within;
}

/* ---- the motions ---- */

/** One authored frame of a spring from rest toward a goal, as the cartridge steps it. */
static void spring_frame(double *position, double *velocity, double goal, double acceleration, double damping) {
    *velocity += (goal - *position) * acceleration;
    *position += *velocity;
    *velocity *= damping;
}

/** Both springs of the aim marker are as far along after a sixth of a second as five frames take them. */
static void check_marker(int hz) {
    enum { FRAMES = 5 };
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord record;
    memset(&player, 0, sizeof player);
    player.record = &record;
    const double goal = -1024.0, scale = 1.25;
    double target = 0.0, targetSpeed = 0.0, carried = 0.0, carriedSpeed = 0.0;
    for (int frame = 0; frame < FRAMES; ++frame) {
        spring_frame(&target, &targetSpeed, goal, 0.08f * scale, 0.52f * scale);
        spring_frame(&carried, &carriedSpeed, goal, 0.08f, 0.52f);
    }
    for (int tick = 0; tick < FRAMES * hz / (int)GAME_AUTHORED_HZ; ++tick) {
        next(hz);
        Playerai_UpdateAimAndLockMarker(&player);
    }
    Test_Check(close_to(player.targetPosition.z, target, 0.05), "the target spring converges as fast at any tick rate");
    Test_Check(close_to(player.carriedPosition.z, carried, 0.05), "the carried spring converges as fast at any tick rate");
}

static void drift(LevelActor *rider, HorizontalMovementSurfaceView *surface, int hz, int ticks) {
    CVector3 movement = {0};
    for (int tick = 0; tick < ticks; ++tick) {
        next(hz);
        GameObject_ApplyMaterialCurrents(rider, surface, &movement, 1, g_frameElapsedTime);
    }
}

/** A spinning current turns a fighter as far in half a second. */
static void check_current_spin(int hz) {
    enum { STRENGTH = 10 };
    static LevelActor rider;
    static HorizontalMovementSurfaceView surface = {.flags = 0x300, .strength = STRENGTH};
    memset(&rider, 0, sizeof rider);
    rider.kind = 1;
    rider.motionState = 0x1000;
    drift(&rider, &surface, hz, hz / 2);
    const double spin = (STRENGTH + 1.0) * 0.00872664712369442;
    Test_Check(close_to(rider.yaw, spin * GAME_AUTHORED_HZ / 2, 1e-4), "a current spins as fast at any tick rate");
}

/** A current lifts a fighter as fast, and its vertical drift dies away as fast. */
static void check_current_rise(int hz) {
    enum { FRAMES = 15 };
    static LevelActor rider;
    static HorizontalMovementSurfaceView lifting = {.flags = 0x100}, still = {.flags = 0x8000};
    memset(&rider, 0, sizeof rider);
    rider.kind = 1;
    rider.motionState = 0x1000;
    rider.motionAngles.y = 1.0f;
    drift(&rider, &lifting, hz, hz / 2);
    const double left = pow(0.8, FRAMES);
    Test_Check(close_to(rider.motionAngles.y, left, 1e-5), "the rise of a current fades as fast at any tick rate");
    Test_Check(close_to(rider.position1.y, 4.0 * FRAMES + 20.48 * 4.0 * (1.0 - left), 0.01),
               "a current lifts as fast at any tick rate");
    rider.motionAngles.y = 1.0f;
    drift(&rider, &still, hz, hz / 2);
    Test_Check(close_to(rider.motionAngles.y, left, 1e-5), "the drift of a flat current fades as fast at any tick rate");
}

/** A platform turns its yaw and its tilts toward those of its path a tenth of the way a frame. */
static void check_path_steer(int hz) {
    enum { FRAMES = 15 };
    static LevelActor platform;
    static Dest path;
    memset(&platform, 0, sizeof platform);
    memset(&path, 0, sizeof path);
    memset(&s_waypoint, 0, sizeof s_waypoint);
    const float ahead = 10000.0f;
    memcpy(&s_waypoint.pos, &ahead, sizeof ahead); /* the position is three floats kept as words */
    s_waypoint.flags = 0x1C;
    s_waypoint.headingDegrees = s_waypoint.secondaryAngleDegrees = s_waypoint.tertiaryAngleDegrees = 90.0f;
    for (int tick = 0; tick < hz / 2; ++tick) {
        next(hz);
        Triggered_AdvancePathMotion(&platform, &path);
    }
    const double turned = 90.0 * 0.017453294 * (1.0 - pow(0.9, FRAMES));
    Test_Check(close_to(platform.yaw, turned, 1e-4), "a platform turns as fast at any tick rate");
    Test_Check(close_to(path.tilt.y, turned, 1e-4) && close_to(path.tilt.z, turned, 1e-4),
               "a platform tilts as fast at any tick rate");
}

/** The camera covers a fifth of the way to the height of a surface each frame. */
static void check_camera_height(int hz) {
    enum { FRAMES = 15 };
    static SharedPlayer player;
    memset(&player, 0, sizeof player);
    s_surface.blend = 100.0f;
    for (int tick = 0; tick < hz / 2; ++tick) {
        next(hz);
        Playerai_UpdateModelBlend(&player, &player, g_frameElapsedTime);
    }
    Test_Check(close_to(player.cameraHeightOffset, 100.0 * (1.0 - pow(0.8, FRAMES)), 0.001),
               "the camera follows a surface as fast at any tick rate");
}

/** A force marker a shot stands on pulls it by one unit a frame. */
static void check_force_near(int hz) {
    static SharedPlayer player;
    static CPlayerPool pool;
    static Shared_Particle shot;
    memset(&player, 0, sizeof player);
    memset(&shot, 0, sizeof shot);
    player.controlKind = 1;
    player.zoom = 1.0f;
    player.aimPosition.x = 0.001f;
    pool.m_ActiveList.head = &player;
    for (int tick = 0; tick < hz; ++tick) {
        next(hz);
        Playerai_ApplyPlayerForces(&pool, &shot, g_frameElapsedTime);
    }
    Test_Check(close_to(shot.inst.velocity.x, GAME_AUTHORED_HZ, 0.001), "a near marker pulls as hard at any tick rate");
}

/** A random ribbon takes a new frame each authored frame, and every view of a tick draws the same one. */
static void check_ribbon_frame(int hz) {
    enum { FRAMES = 64 };
    static RibbonWorld world;
    static union {
        AnimationFrameDefinition definition;
        struct CROMSwoosh_t swoosh;
    } record = {.definition = {.mode = 4}};
    ItemMenuRenderNode ribbon = {.node = &record, .value = 1000.0f, .cachedFrame = -1};
    s32 count = FRAMES;
    s_draws = 0;
    s32 shown = Fx_SelectAnimationFrame(&ribbon, &record.definition, &count);
    int changes = 0;
    for (int tick = 0; tick < hz; ++tick) {
        next(hz);
        (void)Fx_UpdateRibbonLifetime(&world, &ribbon);
        const s32 first = Fx_SelectAnimationFrame(&ribbon, &record.definition, &count);
        const s32 second = Fx_SelectAnimationFrame(&ribbon, &record.definition, &count);
        Test_Check(first == second, "every draw of a tick shows the same frame");
        Test_Check(Game_AuthoredFrameDue() || first == shown, "a ribbon holds its frame between two authored frames");
        changes += first != shown;
        shown = first;
    }
    Test_Check(changes == (int)GAME_AUTHORED_HZ, "a random ribbon changes as often at any tick rate");
}

static const struct {
    const char *name;
    void (*run)(int hz);
} k_motions[] = {
    {"marker", check_marker},
    {"current_spin", check_current_spin},
    {"current_rise", check_current_rise},
    {"path_steer", check_path_steer},
    {"camera_height", check_camera_height},
    {"force_near", check_force_near},
    {"ribbon_frame", check_ribbon_frame},
};

int main(int argc, char **argv) {
    Test_Check(argc == 2, "one motion is named");
    size_t at = 0;
    while (at < sizeof k_motions / sizeof k_motions[0] && strcmp(argv[1], k_motions[at].name) != 0)
        ++at;
    Test_Check(at < sizeof k_motions / sizeof k_motions[0], "no motion of that name");
    for (int rate = 0; rate < TICK_RATES; ++rate) {
        Tick_Start();
        k_motions[at].run(k_tickRates[rate]);
    }
    return 0;
}
