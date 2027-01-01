/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What the eye of a walking player does from picture to picture. The frame loop, the MoTech engine, the walking state, the
 * mouse look and the collision with the mesh of a pack arena are the real ones. The display, the clock and the mouse are
 * faked, so each run is the same. The loop wakes up a little early or late for every picture, which must move nothing.  The place of the feet is measured beside the eye, and it proves that the arena of the test does shake a
 * view that is fixed to the feet. */
#include "locomotion_rig.h"

#include "COMMON/FIXED_STEP.H"
#include "PORT/PLAYER_COMMAND.H"
#include "PORT/PLAYER_EYE.H"
#include "input/in_look_host.h"
#include "level/level_build.h"
#include "level/level_mesh.h"
#include "motech/engine.h"
#include "qcommon/com_rng.h"
#include "sys/sys_frame.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_process.h"
#include "sys/sys_public.h"

extern s32 Unicol_MoveActorWithCollision(LevelActor *actor, CVector3 pos, u32 *motionSettings, f32 frameStep);
extern s32 InstHdr_GetActorMotionState(void *actor);
struct Dest;
struct ActorRenderSettings;
extern void Player_DrawPlayerBodyAndWeapon(LevelActor *actor, struct Dest *context, struct ActorRenderSettings *settings);
extern ControllerProfile g_controllerProfiles[];

enum { TICK_HZ = 60, SECONDS = 4, WARM_SECONDS = 1, PICTURES_MAX = 240 * SECONDS, PLAYER_PC = 2, KIND_FIGHTER = 11 };
enum { CELLS_X = 8, CELLS_Z = 200 };
enum { VERTS = (CELLS_X + 1) * (CELLS_Z + 1) * 2, TRIS = CELLS_X * CELLS_Z * 4 };

/* Metres and seconds. The game goes 50 units in a metre. */
static constexpr float UNITS = 50.0f;
static constexpr double WAKE_ERROR = 0.002; /* the most a wake up is early or late */
static constexpr double MOUSE_PER_SECOND = 240.0; /* 6 degrees a second, so the walk stays on the strip */
static constexpr double RATE_SWING = 0.4; /* how far a variable display leaves its mean rate, as a part of it */
static constexpr double TURN = 6.283185307179586;
/* The engine fits a curve to the wake ups of a display that names no rate, and gives back what the curve missed at 2 parts in
 * a hundred of a step at most (motech/picture_clock.h). A step on such a display is off by this part of it at most. */
static constexpr double VARIABLE_SLACK = 0.035;
static constexpr float BODY_RADIUS = 25.6f, BODY_HEIGHT = 91.0f;

typedef enum { GROUND_FLAT, GROUND_SLOPE, GROUND_STAIRS, GROUND_RUBBLE, GROUNDS } Ground;
static const char *const ground_names[GROUNDS] = {"flat", "slope", "stairs", "rubble"};
/* The height of each ground where the walk starts, in game units. */
static const float start_heights[GROUNDS] = {0.0f, 22.5f, 30.0f, 8.0f};

typedef struct { float along, height, raw_height, body, yaw; double at; } Picture;
typedef struct { CVector3 feet; float eye, lift, yaw; } Pose;

static struct {
    Rig *rig;
    LevelMesh *mesh;
    Pose before, now;
    Picture pictures[PICTURES_MAX];
    unsigned count, wanted, frame;
    double hz, shown_at;
    bool vrr;
    uint64_t now_ns;
    double mouse; /* units polled since the last tick */
    uint32_t noise;
    double travelled;
    Ground ground;
    unsigned airborne; /* steps that ended off the ground */
    float lift;        /* what the draws have now */
    float drawn_lift;  /* what the body was drawn with */
    unsigned bodies;
} s;

/* Defines fake_<symbol> under the name the linker gives the wrapped symbol, so no C identifier here is reserved. */
#define FAKE(type, symbol, ...)                                 \
    type fake_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol); \
    type fake_##symbol(__VA_ARGS__)

FAKE(uint64_t, Sys_Nanoseconds, void) { return s.now_ns; }
FAKE(void, Sys_SleepUntil, uint64_t deadline_ns) { (void)deadline_ns; }
FAKE(bool, Sys_Init, const Sys_Config *config) { return config != nullptr; }
FAKE(void, Sys_Shutdown, void) {}
FAKE(bool, Sys_GetDisplayInfo, Sys_DisplayInfo *info) {
    *info = (Sys_DisplayInfo){.refresh_hz = (float)s.hz, .vsync_available = true, .vrr_available = true};
    return true;
}
FAKE(bool, Sys_VideoSize, uint32_t *width, uint32_t *height) {
    *width = 1280;
    *height = 720;
    return true;
}
FAKE(bool, Sys_ApplyDisplay, const Sys_DisplayRequest *request, char *error, size_t size) {
    (void)request, (void)error, (void)size;
    return true;
}
FAKE(bool, Sys_SetPresentMode, Sys_PresentMode mode) {
    (void)mode;
    return true;
}
FAKE(bool, Sys_VideoPaused, void) { return false; }
FAKE(bool, Sys_GetTopology, Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer,
     size_t renderer_size, char *adapter, size_t adapter_size) {
    (void)monitors, (void)capacity, (void)count, (void)renderer, (void)renderer_size, (void)adapter, (void)adapter_size;
    return false;
}
FAKE(bool, Sys_WakeRequested, void) { return false; }
FAKE(void, Sys_CrashSetActivity, const char *activity) { (void)activity; }
FAKE(void, Sys_CrashSetGraphics, const char *driver, const char *renderer) { (void)driver, (void)renderer; }
FAKE(void, Sys_CrashFrame, void) {}
FAKE(void, Sys_CrashRecordStep, const char *step) { (void)step; }
FAKE(bool, SysLive_ReadDisplay, const MoTechCvarRegistry *cvars, SysDisplay *out) {
    (void)cvars;
    *out = (SysDisplay){.width = 1280, .height = 720};
    return true;
}
FAKE(bool, SysLive_ReadPresentation, const MoTechCvarRegistry *cvars, SysPresentation *out) {
    (void)cvars;
    *out = (SysPresentation){.unlock = true, .vsync = true, .vrr = s.vrr, .cap_policy = SYS_CAP_MAX};
    return true;
}
FAKE(int, Sys_CvarInt, const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry, (void)name, (void)value;
    return MOTECH_ERR_NOT_FOUND;
}
FAKE(const Level *, Level_InPlay, void) { return (const Level *)&s; }
FAKE(const LevelMesh *, Level_Mesh, const Level *level) {
    (void)level;
    return s.mesh;
}
FAKE(void *, Scene_ResolveFloorPolygon, void *triangle, CVector3 *position) {
    (void)triangle, (void)position;
    return nullptr;
}

/* The renderer has no model here, so the draw of the body keeps the lift it was given. */
FAKE(void, Geometry_LiftSet, float lift) { s.lift = lift; }
FAKE(void, Geometry_DrawActorModelParts, void **resource, void *owner, void *matrix, s32 segment, void *lights,
     void *textures, s32 variation) {
    (void)resource, (void)owner, (void)matrix, (void)segment, (void)lights, (void)textures, (void)variation;
    s.drawn_lift = s.lift;
    ++s.bodies;
}
FAKE(void **, Gobjinst_RequestAnimatedModelVariant, LevelActor *actor, s32 variant) {
    (void)actor, (void)variant;
    return nullptr;
}
FAKE(bool, Fighter_BodyOf, SharedPlayer *player, void *out) {
    (void)player, (void)out;
    return false;
}

/* An even spread from -1 to 1 that is the same in every run. */
static double noise(void) {
    s.noise = s.noise * 1664525u + 1013904223u;
    return (double)(s.noise >> 8u) / 8388607.5 - 1.0;
}

/* The next wake up: the picture before it came on the screen, and the mouse turned by its even speed. A variable display
 * follows the load, so its rate goes down and up again over the run. */
static void next_picture(void) {
    const double rate = s.vrr ? s.hz * (1.0 + RATE_SWING * sin(s.shown_at * TURN / SECONDS)) : s.hz;
    const double length = 1.0 / rate;
    s.shown_at += length;
    const double wake = s.shown_at + (s.vrr ? 0.0 : WAKE_ERROR * noise());
    s.now_ns = (uint64_t)llround((10.0 + wake) * 1e9);
    s.mouse += MOUSE_PER_SECOND * length;
    IN_LookWaiting(0, (NativeMouseLook){.x = s.mouse});
}

FAKE(bool, Sys_PollInput, Sys_Input *input) {
    (void)input;
    next_picture();
    if (++s.frame == s.wanted)
        Sys_FrameRequestQuit();
    return false;
}

/* Draws the body as others see it, through the real drawer of a player. */
static float draw_body(SharedPlayer *p) {
    void *settings[8] = {nullptr};
    const unsigned before = s.bodies;
    p->actor.behavior.animation = (void *)p;
    Player_DrawPlayerBodyAndWeapon(&p->actor, nullptr, (struct ActorRenderSettings *)settings);
    Test_Check(s.bodies == before + 1u && s.lift == 0.0f, "the body is drawn once and its lift ends with it");
    return s.drawn_lift;
}

static Pose pose_now(void) {
    SharedPlayer *p = &s.rig->player;
    return (Pose){.feet = p->actor.position0, .eye = Player_EyeHeight(p, p->swim), .lift = draw_body(p), .yaw = p->actor.yaw};
}

static int mod_init(void *self, const MoTechHost *host) {
    (void)self, (void)host;
    return MOTECH_OK;
}
static void mod_shutdown(void *self) { (void)self; }

/* One step in the order of the game: the look, the walking state, the move through the arena, then the eye. */
static void mod_tick(void *self, double fixed_dt) {
    (void)self;
    SharedPlayer *p = &s.rig->player;
    LevelActor *body = Rig_Body(s.rig);
    const f32 step = Game_StepUnits(fixed_dt);
    Com_RngSharedAdvance();
    g_frameElapsedTime = step;
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){.x = s.mouse});
    s.mouse = 0.0;
    const IN_ModernInput input = IN_ModernInputRead(0);
    p->liftInput = 1.0f;
    Player_CommandLook(p, input.turn.x, 0.0);
    Player_CommandPass(p);
    /* The view takes its turn as in the camera of the game, which then says that the pictures may turn on from here. */
    double yaw, pitch;
    Test_Check(Player_CommandTakeLook(p, &yaw, &pitch), "every step turns the view");
    body->yaw = (f32)((double)body->yaw + yaw);
    IN_LookViewTurned(0, (IN_LookRoom){.yaw = true, .share = 1.0, .down = 1.0, .up = 1.0});
    s.before = s.now;
    p->movementTimeScale = step * p->movementRate;
    p->stateTime += step;
    p->movementPosition = body->position0;
    g_playerActionStateHandlers[p->actionState].update(p, body, step);
    const f32 from = body->position0.y;
    const bool stood = InstHdr_GetActorMotionState(body) != 0;
    (void)Unicol_MoveActorWithCollision(body, p->movementPosition,
                                        (u32 *)g_playerActionStateHandlers[p->actionState].collisionInfo, step);
    Player_EyeStep(p, body->position0.y - from, stood, InstHdr_GetActorMotionState(body) != 0, step);
    s.airborne += InstHdr_GetActorMotionState(body) == 0;
    s.now = pose_now();
    IN_LookFrameBuilt();
}

/* Places the eye between the last two steps, as the renderer does, and turns it by the late mouse. */
static void mod_render(void *self, double alpha) {
    (void)self;
    if (s.count == PICTURES_MAX)
        return;
    const double x = (double)s.before.feet.x + ((double)s.now.feet.x - (double)s.before.feet.x) * alpha;
    const double z = (double)s.before.feet.z + ((double)s.now.feet.z - (double)s.before.feet.z) * alpha;
    const double low = (double)s.before.feet.y + ((double)s.now.feet.y - (double)s.before.feet.y) * alpha;
    const double eye = (double)s.before.eye + ((double)s.now.eye - (double)s.before.eye) * alpha;
    const double lift = (double)s.before.lift + ((double)s.now.lift - (double)s.before.lift) * alpha;
    static double last_x, last_z;
    s.travelled = s.count == 0 ? 0.0 : s.travelled + hypot(x - last_x, z - last_z);
    last_x = x;
    last_z = z;
    s.pictures[s.count++] = (Picture){.along = (float)s.travelled,
                                      .height = (float)(low + eye),
                                      .raw_height = (float)low,
                                      .body = (float)(low + lift),
                                      .yaw = (float)((double)s.now.yaw + IN_LookLateOffset(0).x),
                                      .at = s.shown_at};
}
static void mod_input(void *self, const MoTechInputEvent *event) { (void)self, (void)event; }
/* The engine draws a fresh seed for each boot, and every run here takes the same one. */
static void mod_reseed(void *self, uint64_t seed) {
    (void)self, (void)seed;
    Com_RngReseed(1u);
}
static int mod_state(void *self, MoTechStateSet *out) {
    (void)self;
    *out = (MoTechStateSet){0};
    return MOTECH_OK;
}
static void mod_event(void *self, const MoTechTickEvent *event) { (void)self, (void)event; }

#define TABLE_HEADER(type) {(uint32_t)sizeof(type), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR}
static const MoTechGameModApi mod_api = {.table = TABLE_HEADER(MoTechGameModApi),
                                         .self = &s,
                                         .init = mod_init,
                                         .shutdown = mod_shutdown,
                                         .tick = mod_tick,
                                         .render = mod_render,
                                         .on_input = mod_input,
                                         .reseed = mod_reseed,
                                         .state = mod_state,
                                         .on_event = mod_event};

static float s_verts[VERTS][3];
static uint32_t s_tris[TRIS][3];
static uint16_t s_surface[TRIS];
static uint32_t s_vert_count, s_tri_count;

static uint32_t add_vert(float x, float y, float z) {
    float *v = s_verts[s_vert_count];
    v[0] = -x, v[1] = y, v[2] = z; /* a pack is the mirror of the game in x */
    return s_vert_count++;
}

/* A quad whose front looks up, or back at the walker for a riser. The walker goes toward lower z. */
static void add_quad(uint32_t far_left, uint32_t near_left, uint32_t near_right, uint32_t far_right) {
    const uint32_t corners[2][3] = {{far_left, near_right, near_left}, {far_left, far_right, near_right}};
    memcpy(s_tris[s_tri_count], corners, sizeof corners);
    s_tri_count += 2;
}

/* The height of the ground in metres, for the grounds with no upright face. */
static float ground_height(Ground ground, int x, int z) {
    if (ground == GROUND_SLOPE)
        return (float)z * 0.1f;
    if (ground == GROUND_RUBBLE)
        return 0.04f * (float)(((unsigned)x * 7u + (unsigned)z * 13u + ((unsigned)z * (unsigned)z) % 5u) % 5u);
    return 0.0f;
}

/* A strip in front of the walker. Stairs rise 15 cm on every 40 cm. */
static void build_ground(Ground ground) {
    static const float CELL = 0.4f, RISE = 0.15f;
    const float half = (float)CELLS_X * 4.0f * 0.5f;
    s_vert_count = s_tri_count = 0;
    if (ground == GROUND_STAIRS) {
        for (int z = 0; z < CELLS_Z; ++z) {
            const float near = 2.0f - (float)z * CELL, far = near - CELL, y = (float)z * RISE;
            const uint32_t a = add_vert(-half, y, far), b = add_vert(-half, y, near), c = add_vert(half, y, near),
                           d = add_vert(half, y, far), e = add_vert(-half, y + RISE, far), f = add_vert(half, y + RISE, far);
            add_quad(a, b, c, d);
            add_quad(e, a, d, f);
        }
    } else {
        for (int z = 0; z <= CELLS_Z; ++z)
            for (int x = 0; x <= CELLS_X; ++x)
                (void)add_vert((float)x * 4.0f - half, ground_height(ground, x, z), 2.0f - (float)z * CELL);
        for (uint32_t z = 0; z < CELLS_Z; ++z)
            for (uint32_t x = 0; x < CELLS_X; ++x) {
                const uint32_t near = z * (CELLS_X + 1) + x, far = near + CELLS_X + 1;
                add_quad(far, near, near + 1, far + 1);
            }
    }
    Pack_Surface surfaces[1] = {{.solid = true}};
    const Pack_ArenaFile file = {.surfaces = surfaces,
                                 .surface_count = 1,
                                 .solid = {.verts = s_verts,
                                           .vert_count = s_vert_count,
                                           .tris = s_tris,
                                           .surface = s_surface,
                                           .tri_count = s_tri_count}};
    LevelMesh_Destroy(s.mesh);
    Test_Check(LevelMesh_Create(&file, &s.mesh) == MOTECH_OK, "the arena is built");
}

static void put_float(Rig *rig, size_t offset, float value) {
    memcpy(rig->definition + offset, &value, sizeof value);
}

static void stand_player(void) {
    Rig *rig = s.rig = Rig_Fresh(0);
    SharedPlayer *p = &rig->player;
    ((struct Model *)rig->definition)->kind = KIND_FIGHTER;
    put_float(rig, 0xEC, BODY_RADIUS);
    put_float(rig, 0xF0, BODY_RADIUS);
    p->actor.kind = 1;
    p->actor.behavior.health = p->health;
    p->heightDelta = BODY_HEIGHT;
    p->weaponOffset.y = BODY_HEIGHT * 0.9f;
    p->cameraHeightOffset = 0.0f;
    p->controller = &g_controllerProfiles[0];
    rig->record.profileMode = PLAYER_PC;
    Player_EyeReset(p);
    p->actor.position0.y = start_heights[s.ground] + 2.0f;
    p->actor.position0.z = 0.2f * UNITS;
    s.airborne = 0;
    p->actor.floorDirection.y = 1.0f;
    Player_CommandReset();
    (void)IN_LookScheme(0, 0);
    (void)IN_LookScheme(0, PLAYER_PC);
    Rig_Enter(rig, STATE_WALK);
    s.before = s.now = pose_now();
}

static double engine_clock(void *user) {
    (void)user;
    return (double)s.now_ns / 1e9;
}

static void run(double hz, bool vrr) {
    const MoTechEngineConfig config = {.table = TABLE_HEADER(MoTechEngineConfig),
                                       .tick_rate = {.ticks = TICK_HZ, .period_ns = MOTECH_NS_PER_SECOND},
                                       .clock = engine_clock};
    const MoTechPluginInfo mod = {.table = TABLE_HEADER(MoTechPluginInfo),
                                  .kind = MOTECH_PLUGIN_GAMEMOD,
                                  .api_size = sizeof mod_api,
                                  .name = "motion_smoothness",
                                  .api = &mod_api};
    stand_player();
    s.hz = hz;
    s.vrr = vrr;
    s.count = s.frame = 0;
    s.wanted = (unsigned)lround(hz * SECONDS);
    s.shown_at = s.mouse = 0.0;
    s.noise = 7u;
    s.now_ns = UINT64_C(10000000000);
    MoTechEngine *engine = motech_engine_create(&config);
    Test_Check(engine && motech_engine_register_plugin(engine, &mod) == MOTECH_OK && motech_engine_boot(engine) == MOTECH_OK,
               "the engine boots");
    Sys_FrameHooksSet(nullptr);
    Test_Check(Sys_FrameOpen(engine, false) == MOTECH_OK && Sys_FrameRun(engine) == MOTECH_OK, "the loop runs");
    Sys_FrameClose();
    Test_Check(s.count == s.wanted, "every pass of the loop shows a picture");
    motech_engine_shutdown(engine);
    motech_engine_destroy(engine);
}

/** How uneven a run was after its first second. */
typedef struct {
    double along;  /* the most a step along the ground differs from the mean, as a part of it */
    double turn;   /* the same for the turn of the view */
    double height; /* the most the climb of the eye changes from one picture to the next, in units a picture of 60 Hz */
    double feet;   /* the same for the feet */
    double body;   /* the same for the body that others see */
    double lag;    /* the most the eye stands off its place over the feet */
    double climb;  /* how far the feet rise in a picture of 60 Hz, in the mean */
} Uneven;

static Uneven measure(void) {
    const unsigned first = (unsigned)lround(s.hz * WARM_SECONDS);
    const Picture *const from = &s.pictures[first], *const last = &s.pictures[s.count - 1];
    const double span = last->at - from->at;
    const double speed = ((double)last->along - (double)from->along) / span, turned = ((double)last->yaw - (double)from->yaw) / span;
    Uneven out = {.climb = fabs((double)last->raw_height - (double)from->raw_height) / span / 60.0};
    double climb_before = 0.0, feet_before = 0.0, body_before = 0.0;
    for (unsigned i = first + 1; i < s.count; ++i) {
        const Picture *a = &s.pictures[i - 1], *b = &s.pictures[i];
        const double dt = b->at - a->at;
        const double climb = ((double)b->height - (double)a->height) / dt / 60.0;
        const double feet = ((double)b->raw_height - (double)a->raw_height) / dt / 60.0;
        const double body = ((double)b->body - (double)a->body) / dt / 60.0;
        out.along = fmax(out.along, fabs(((double)b->along - (double)a->along) / (speed * dt) - 1.0));
        out.turn = fmax(out.turn, fabs(((double)b->yaw - (double)a->yaw) / (turned * dt) - 1.0));
        if (i > first + 1) {
            out.height = fmax(out.height, fabs(climb - climb_before));
            out.feet = fmax(out.feet, fabs(feet - feet_before));
            out.body = fmax(out.body, fabs(body - body_before));
        }
        climb_before = climb;
        feet_before = feet;
        body_before = body;
        out.lag = fmax(out.lag, fabs((double)b->height - (double)b->raw_height - (double)(BODY_HEIGHT * 0.9f)));
    }
    if (!(speed > 100.0))
        printf("speed %.2f units a second over %.1f units\n", speed, (double)last->along);
    Test_Check(speed > 100.0, "the player walks");
    const double mouse = IN_LookMouseAngles((NativeMouseLook){.x = MOUSE_PER_SECOND}).x;
    Test_Check(fabs(turned / mouse - 1.0) < 1e-3, "the view turns at the speed of the mouse");
    return out;
}

int main(void) {
    static const struct { double hz; bool vrr; const char *name; } shows[] = {
        {60.0, false, "60 Hz"},   {59.94, false, "59.94 Hz"}, {120.0, false, "120 Hz"},
        {144.0, false, "144 Hz"}, {90.0, true, "variable"},
    };
    /* A walk over rubble goes up and down its facets, so its way along the ground is a little uneven by itself. */
    static const double along_limits[GROUNDS] = {0.015, 0.015, 0.015, 0.15}, height_limits[GROUNDS] = {0.01, 0.05, 0.6, 1.0};
    int failed = 0;
    for (int ground = 0; ground < GROUNDS; ++ground) {
        s.ground = (Ground)ground;
        build_ground(s.ground);
        for (size_t i = 0; i < sizeof shows / sizeof *shows; ++i) {
            run(shows[i].hz, shows[i].vrr);
            const Uneven now = measure();
            const double slack = shows[i].vrr ? VARIABLE_SLACK : 0.0;
            const double height_limit = height_limits[ground] + slack * now.climb;
            const bool even = now.along < along_limits[ground] + slack && now.turn < 1e-3;
            const bool level = now.height < height_limit && now.body < height_limit && s.airborne == 0u;
            failed += !(even && level);
            printf("%s %-7s %-9s along %.4f turn %.4f, height of the feet %.3f, of the eye %.3f and of the body %.3f, lag %.2f, %u steps in the air\n",
                   even && level ? "ok  " : "FAIL", ground_names[ground], shows[i].name, now.along, now.turn, now.feet,
                   now.height, now.body, now.lag, s.airborne);
            if (ground == GROUND_STAIRS || ground == GROUND_RUBBLE)
                Test_Check(now.feet > 4.0 * now.height && now.feet > 4.0 * now.body,
                           "the ground shakes the feet and neither the eye nor the body");
        }
    }
    LevelMesh_Destroy(s.mesh);
    Test_Check(failed == 0, "no picture steps out of the walk");
    puts("motion_smoothness: ok");
    return 0;
}
