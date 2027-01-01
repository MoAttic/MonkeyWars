/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real platform push and cinema sequence under odd viewports, refresh rates, messages and
 * timers. The sweep of the rider, the actor sizes, the track, the cache and the text drawing are
 * fakes. */
#include "ANIM/RAY180.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GROUP.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "PORT/CINEMA_MESSAGE_FIT.H"
#include "PORT/LEVEL_TOUR.H"
#include "test_check.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void CPlatformCollision_PushActorFromBox(ActorMotion *, LevelActor *, RayCornerBounds *,
                                                SurfaceHit *, LevelActor *);
extern void CPlatformCollision_PushActorFromCylinder(ActorMotion *, LevelActor *, RayCornerBounds *,
                                                     SurfaceHit *, LevelActor *);
extern void CPlatformCollision_LiftActorToSurface(ActorMotion *, void *, LevelActor *,
                                                  SurfaceHit *);
extern void CCinema_ResetSequenceContext(void);
extern void CCinema_UpdateSequence(void);
extern void CCinema_DrawMessages(void);
extern void Cinema_AddMessage(const char *);
extern void Cinema_DrawSequenceOverlay(GameplayCamera *);
extern void Cinema_SetViewport(int, int, int, int);
extern void Cinema_SuspendViewport(void);
extern void Cinema_ResumeViewport(void);
extern int Cinema_IsSequenceInWindow(void);
extern s32 Cinema_HasSequenceEnded(void);
extern int g_cinemaLastUpdatedFrame;
extern u32 g_gameFrameCounter;

/* Globals the units read. */
static Shared_MenuContext cinema;
void *g_cinemaSequenceState = &cinema;
float g_frameElapsedTime;
s32 g_hudReferenceViewportWidth;
s32 g_hudReferenceViewportHeight;
float g_cinemaHighResolutionMessageScale = 0.5f;
float g_cinemaLowResolutionMessageScale = 0.5f;
float g_cinemaFirstMessageScale = 1.0f;
float g_cinemaFollowingMessageScale = 0.35f;
struct FontStyle g_tutorialStatusBars;
GameState g_gameStateBlock;
GameSession g_gameSession;
Shared_World g_world;
struct MemoryUsageStats g_activeSequenceTargetFound;
u32 g_nearestPlacedObjectResult[5];
struct RumbleNodePoolView g_controllerRumblePool;
CollisionResult *g_collisionCurrentActor;
CCollisionInfo2_t g_playerCollisionProbe;
CCollisionInfo2_t g_supportingPlatformCollisionQuery;
float g_platformCollisionHeightClearance = 0.4096f;
/* A display list of resident.c names it, and a sanitized build keeps every table. */
Shared_ParticleLighting g_playerModelLighting[1];

/* Fakes. */
static int blocked;
static int sweeps;
static float rider_radius;
static int releases;
static int cues;
static int ends;
static int draws;
static int overlays;
static bool tour_flies;
static int text_setups;
static s32 draw_y[8];
static float last_scale_x;
static float last_scale_y;

s32 Unicol_SweepActorMotion(void *actor, CVector3 from, CVector3 to, CCollisionInfo2_t *profile,
                            f32 a, f32 b, f32 c, f32 d) {
    (void)actor, (void)from, (void)to, (void)profile, (void)a, (void)b, (void)c, (void)d;
    ++sweeps;
    return blocked;
}
f32 InstHdr_GetActorReach(void *actor) {
    return (void)actor, 0.0f;
}
f32 InstHdr_GetActorBaseOffset(void *actor) {
    return (void)actor, 0.0f;
}
f32 Gobjinst_GetActorHeight(void *actor) {
    return (void)actor, 0.0f;
}
f32 Gobjinst_GetActorRadius(LevelActor *actor) {
    return (void)actor, rider_radius;
}
void Cache_ReleaseResource(void *cache, void *resource) {
    (void)cache, (void)resource, ++releases;
}
void Cache_SetResourceActivityState(unsigned int channel) {
    (void)channel;
}
_Noreturn void G_Fatal(const char *format, ...) {
    (void)fprintf(stderr, "the units stopped the game: %s\n", format);
    abort();
}
void Menu_ProcessTrackItemEvents(void) {}
s32 Track_LoadTrackSequence(s32 resource) {
    return resource;
}
s32 Track_HasNoTrackRequestItems(void) {
    return 1;
}
void Playerai_ResetControllerMotion(void *player) {
    (void)player;
}
void Gsky_ActivateAllMessagePools(struct ScreenMessageOwner *owner) {
    (void)owner;
}
void Rumble_FreeAllPoolNodes(void *pool) {
    (void)pool;
}
s32 Scene_FindNearestPlacedObject(void *world, Vec3Words *from, s32 target, void *out) {
    return (void)world, (void)from, (void)target, (void)out, 0;
}
void Scene_LoadLevelResources(void *world, s32 level, s32 found) {
    (void)world, (void)level, (void)found;
}
void OnScreen_SetupTextRendering(void) {
    ++text_setups;
}
void OnScreen_SetTextScale(float x, float y) {
    last_scale_x = x;
    last_scale_y = y;
}
void Onscrn_DrawText(void *text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 sx, f32 sy) {
    (void)text, (void)x, (void)alpha, (void)centred, (void)shadow, (void)sx, (void)sy;
    if (draws < 8) {
        draw_y[draws] = y;
    }
    ++draws;
}
void Track_DrawTrackOverlay(GameplayCamera *view) {
    (void)view, ++overlays;
}
bool G_LevelTourFlies(float *seconds) {
    return (void)seconds, tour_flies;
}
static void count_cue(void) {
    ++cues;
}
static void count_end(void) {
    ++ends;
}

static CVector3 vec(float x, float y, float z) {
    CVector3 v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

static bool near(float a, float b) {
    return fabsf(a - b) <= 1e-5f * fmaxf(1.0f, fabsf(b));
}

/* The corners of a box from -half to half across, standing from 0 to `top`, in the order the game
 * builds them. */
static RayCornerBounds box_bounds(float half, float top) {
    RayCornerBounds b;
    for (int level = 0; level < 2; ++level) {
        const float y = level == 0 ? top : 0.0f;
        b.corners[level * 4 + 0] = vec(-half, y, half);
        b.corners[level * 4 + 1] = vec(half, y, half);
        b.corners[level * 4 + 2] = vec(half, y, -half);
        b.corners[level * 4 + 3] = vec(-half, y, -half);
    }
    return b;
}

typedef struct {
    ActorMotion motion;
    LevelActor owner;
    LevelActor rider;
    SurfaceHit query;
} Push;

/* A platform that moves by `velocity` past a rider at `at`: the rider sweeps the other way. */
static Push push(int cylinder, RayCornerBounds bounds, CVector3 at, CVector3 velocity) {
    static float definition[32];
    Push p;
    CollisionResult *const before = g_collisionCurrentActor;

    memset(&p, 0, sizeof p);
    definition[7] = 1.0f; /* the radius of the cylinder shape */
    p.owner.definition = definition;
    p.rider.position0 = at;
    p.motion.start = at;
    p.motion.end = vec(at.x - velocity.x, at.y - velocity.y, at.z - velocity.z);
    p.motion.velocity = velocity;
    p.motion.distance =
        sqrtf(velocity.x * velocity.x + velocity.y * velocity.y + velocity.z * velocity.z);
    p.motion.blend = 1.0f;
    p.query.kind = 1;
    if (cylinder) {
        CPlatformCollision_PushActorFromCylinder(&p.motion, &p.owner, &bounds, &p.query, &p.rider);
    } else {
        CPlatformCollision_PushActorFromBox(&p.motion, &p.owner, &bounds, &p.query, &p.rider);
    }
    Test_Check(g_collisionCurrentActor == before, "the push restores the collision result");
    return p;
}

static void check_platform_push(void) {
    for (int cylinder = 0; cylinder < 2; ++cylinder) {
        const RayCornerBounds b = box_bounds(1.0f, 1.0f);

        rider_radius = 0.0f;
        blocked = 0;
        sweeps = 0;
        Push p = push(cylinder, b, vec(0.0f, 2.0f, 0.0f), vec(0.0f, 2.0f, 0.0f));
        Test_Check(sweeps == 1 && near(p.rider.position0.y, 1.4096f) && p.motion.flags == 0x20 &&
                       p.rider.motionState == 2,
                   "a rising platform lifts its rider onto the top");
        blocked = 1;
        p = push(cylinder, b, vec(0.0f, 2.0f, 0.0f), vec(0.0f, 2.0f, 0.0f));
        Test_Check(near(p.motion.blend, 0.5f) && p.motion.flags == 8 &&
                       p.rider.motionState == 0x10 && p.rider.position0.y == 2.0f,
                   "a rider under a ceiling blocks the platform");
        p = push(cylinder, b, vec(0.0f, -1.0f, 0.0f), vec(0.0f, -2.0f, 0.0f));
        Test_Check(p.motion.flags == 8 && p.rider.motionState == 0x10,
                   "a falling platform meets the rider below");

        sweeps = 0;
        p = push(cylinder, b, vec(0.0f, 2.0f, 0.0f), vec(0.0f, 0.0f, 0.0f));
        Test_Check(sweeps == 0 && p.motion.flags == 0 && p.rider.motionState == 0,
                   "a resting platform pushes nobody");
        p = push(cylinder, b, vec(10.0f, 2.0f, 0.0f), vec(0.0f, 2.0f, 0.0f));
        Test_Check(sweeps == 0 && p.motion.flags == 0, "a rider beside the platform is not lifted");
        p = push(cylinder, box_bounds(0.0f, 0.0f), vec(5.0f, 1.0f, 5.0f), vec(0.0f, 2.0f, 0.0f));
        Test_Check(p.motion.flags == 0, "a platform of no size pushes nobody");
    }

    Push p = push(0, box_bounds(1.0f, 1.0f), vec(2.0f, 0.5f, 0.0f), vec(2.0f, 0.0f, 0.0f));
    Test_Check(p.motion.flags == 8 && p.rider.position1.x == 2.0f,
               "a box wall carries the rider with it");
    /* The normal of a face is scaled by its squared cross product, in float range up to about 1e9.
     */
    blocked = 0;
    p = push(0, box_bounds(1e9f, 1e9f), vec(0.0f, 2e9f, 0.0f), vec(0.0f, 2e9f, 0.0f));
    Test_Check(near(p.rider.position0.y, 1e9f), "a huge platform lifts");
    p = push(0, box_bounds(1e15f, 1e15f), vec(0.0f, 2e15f, 0.0f), vec(0.0f, 2e15f, 0.0f));
    Test_Check(isfinite(p.rider.position0.y) && isfinite(p.rider.position1.x),
               "a platform past float range leaves the rider finite");
}

static void check_platform_lift(void) {
    CollisionResult result;
    ActorMotion m;
    LevelActor rider;
    SurfaceHit floor;

    g_collisionCurrentActor = &result;
    memset(&m, 0, sizeof m);
    memset(&rider, 0, sizeof rider);
    memset(&floor, 0, sizeof floor);
    floor.normal = vec(0.0f, 1.0f, 0.0f);
    floor.vertices[0] = vec(0.0f, 3.0f, 0.0f);
    rider.kind = 1;
    rider.flags = 0x100000;
    rider.position1.y = -5.0f;
    rider.motionState = 0x11;
    blocked = 0;
    CPlatformCollision_LiftActorToSurface(&m, NULL, &rider, &floor);
    Test_Check(near(rider.position0.y, 3.4096f) && rider.position1.y == 0.0f && m.flags == 0x60 &&
                   rider.motionState == 0x12 && g_collisionCurrentActor == &result,
               "a lifted player stops falling");
}

static void reset_cinema(int width, int height) {
    g_hudReferenceViewportWidth = width;
    g_hudReferenceViewportHeight = height;
    memset(&cinema, 0xA5, sizeof cinema);
    CCinema_ResetSequenceContext();
    memset(&g_gameStateBlock, 0, sizeof g_gameStateBlock);
    releases = cues = ends = 0;
}

/* A running sequence: the cue at `end`, the close at `clip_end`, both in seconds. */
static void start_sequence(float end, float clip_end) {
    reset_cinema(320, 240);
    cinema.active = 1;
    cinema.end = end;
    cinema.clipEnd = clip_end;
    cinema.callback10 = (void *)count_cue;
    cinema.onClose = (void *)count_end;
    cinema.owner = &cinema;
}

static void frame(void) {
    ++g_gameFrameCounter;
    CCinema_UpdateSequence();
}

static void check_reset(void) {
    const int sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}};

    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        reset_cinema(sizes[i][0], sizes[i][1]);
        Test_Check(cinema.time == 0.0f && cinema.clipEnd == 0.0f && !cinema.active &&
                       !cinema.fadeRequested && cinema.elementCursor[0] == -1 &&
                       cinema.elementCursor[1] == -1 && cinema.targetD8 == -1 &&
                       cinema.resourceDC == -1 && cinema.requestE0 == -1 &&
                       cinema.messageCount == 0,
                   "the reset clears a dirty context");
        Test_Check(cinema.loopBounds[0] == 0 && cinema.loopBounds[1] == sizes[i][0] &&
                       cinema.loopBounds[2] == sizes[i][1] && cinema.loopBounds[3] == 0 &&
                       cinema.loopBounds[4] == 0,
                   "the reset takes the whole viewport");
        Test_Check(Cinema_HasSequenceEnded() == 1 && !Cinema_IsSequenceInWindow(),
                   "no sequence after the reset");
    }
}

static void check_refresh_rates(void) {
    const int rates[] = {1, 37, 984};

    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        const int hz = rates[i];
        int cue_frame = 0;
        int end_frame = 0;

        /* A second is 15 units of frame time. */
        g_frameElapsedTime = 15.0f / (float)hz;
        start_sequence(1.0f, 2.0f);
        for (int n = 1; n <= 3 * hz; ++n) {
            frame();
            CCinema_UpdateSequence(); /* a second call in one frame does nothing */
            if (cues && !cue_frame) {
                cue_frame = n;
            }
            if (ends && !end_frame) {
                end_frame = n;
            }
        }
        Test_Check(cues == 1 && ends == 1 && releases == 1 && !cinema.active && cinema.closed,
                   "the sequence cues and closes once");
        Test_Check(abs(cue_frame - hz) <= 1 && abs(end_frame - 2 * hz) <= 2,
                   "the timers keep real time");
        Test_Check(cinema.time == 2.0f, "the time stops at the clip end");

        start_sequence(100.0f, 100.0f);
        cinema.fadeRequested = 1;
        cinema.fade = 1.0f;
        int fade_frames = 0;
        while (cinema.fadeRequested && fade_frames < 3 * hz) {
            frame();
            ++fade_frames;
        }
        Test_Check(abs(fade_frames - (3 * hz / 4 + 1)) <= 1 && cinema.fade == 0.0f,
                   "the fade lasts three quarters");
        Test_Check(cues == 1 && ends == 1 && releases == 1 && !cinema.active,
                   "a faded sequence closes once");

        start_sequence(100.0f, 2.5f);
        cinema.loopBounds[0] = 1;
        for (int n = 0; n < 8 * hz; ++n) {
            frame();
            Test_Check(cinema.time >= 0.0f && cinema.time < 2.5f, "a loop stays inside its clip");
        }
        Test_Check(cues == 0 && ends == 0 && cinema.active, "a loop never ends");
    }
}

static void check_boundary_timers(void) {
    start_sequence(1.0f, 2.0f);
    cinema.start = 1.0f;
    cinema.time = 1.0f;
    Test_Check(Cinema_IsSequenceInWindow() && !Cinema_HasSequenceEnded(),
               "the window holds its ends");
    cinema.time = nextafterf(1.0f, 2.0f);
    Test_Check(!Cinema_IsSequenceInWindow() && Cinema_HasSequenceEnded(), "past the end");
    cinema.time = NAN;
    Test_Check(!Cinema_IsSequenceInWindow() && !Cinema_HasSequenceEnded(),
               "a NaN time is in no window");

    start_sequence(1.0f, 2.0f);
    g_frameElapsedTime = 0.0f;
    frame();
    Test_Check(cinema.time == 0.0f && cues == 0 && ends == 0, "no time passes in an empty frame");

    const float hitches[] = {1e15f, INFINITY};
    for (size_t i = 0; i < 2; ++i) {
        start_sequence(1.0f, 2.0f);
        g_frameElapsedTime = hitches[i];
        frame();
        frame();
        Test_Check(cinema.time == 2.0f && ends == 1 && cues == 1,
                   "a long hitch ends the sequence once");

        start_sequence(1.0f, 2.0f);
        cinema.sequenceEndRequested = 1;
        frame();
        Test_Check(cinema.time == 2.0f && cinema.state3C == 1 && !cinema.sequenceEndRequested &&
                       ends == 0 && cues == 0,
                   "a requested end holds the last frame");
    }

    start_sequence(1.0f, 2.0f);
    cinema.state3C = 1;
    cinema.time = 0.5f;
    g_frameElapsedTime = 15.0f;
    frame();
    Test_Check(cinema.time == 0.5f && cinema.time20 == 0.5f && cues == 0,
               "a paused sequence holds its time");

    start_sequence(1.0f, 2.0f);
    g_gameStateBlock.paused = 1;
    frame();
    frame();
    frame();
    Test_Check(cinema.time == 2.0f && cues == 0 && ends == 0 && cinema.active,
               "a paused game fires no callback");

    start_sequence(0.0f, 0.0f);
    frame();
    Test_Check(cues == 1 && ends == 1 && cinema.time == 0.0f,
               "an empty clip closes in its first frame");
}

static void check_viewports(void) {
    const int sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}};
    GameplayCamera camera;

    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        const int w = sizes[i][0];
        const int h = sizes[i][1];

        memset(&camera, 0, sizeof camera);
        g_gameSession.players->active.head = &camera;
        start_sequence(100.0f, 100.0f);
        Cinema_SetViewport(w, h, -w, INT32_MAX);
        g_frameElapsedTime = 15.0f;
        frame();
        Test_Check(camera.viewWidth == (float)w && camera.viewHeight == (float)h &&
                       camera.viewLeft == (float)-w,
                   "the started sequence hands its viewport to the camera");
        Cinema_SetViewport(w, h, 7, 11);
        Test_Check(camera.viewLeft == 7.0f && camera.viewTop == 11.0f && camera.viewWidth == (float)w,
                   "a window that moves takes the running camera with it");
        Cinema_SuspendViewport();
        Cinema_SuspendViewport();
        Test_Check(camera.viewWidth == 1.0f && camera.viewHeight == 1.0f,
                   "a covered viewport is one pixel");
        Cinema_SetViewport(w + 1, h + 1, 0, 0);
        Cinema_ResumeViewport();
        Test_Check(camera.viewWidth == 1.0f, "holds nest");
        Cinema_ResumeViewport();
        Cinema_ResumeViewport();
        Test_Check(camera.viewWidth == (float)(w + 1) && cinema.loopBounds[2] == h + 1,
                   "the last hold restores what was asked for");
        g_gameSession.players->active.head = NULL;
    }
}

static void check_messages(void) {
    const int sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}};
    char long_line[200];

    memset(long_line, 'W', sizeof long_line - 1);
    long_line[sizeof long_line - 1] = '\0';

    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        reset_cinema(sizes[i][0], sizes[i][1]);
        draws = text_setups = 0;
        CCinema_DrawMessages();
        Test_Check(draws == 0 && text_setups == 0, "no message draws nothing");

        Cinema_AddMessage("");
        Cinema_AddMessage(long_line);
        Cinema_AddMessage("one\ntwo\n\nthree");
        Cinema_AddMessage(long_line);
        Cinema_AddMessage(long_line);
        Test_Check(cinema.messageCount == 5 && cinema.messages[0][0] == '\0' &&
                       strlen(cinema.messages[1]) == 39 &&
                       strcmp(cinema.messages[2], "one\ntwo\n\nthree") == 0 &&
                       strlen(cinema.messages[4]) == 39,
                   "every slot keeps a terminated line");

        CCinema_DrawMessages();
        const CinemaMessageFit fit = Cinema_MessageFit(sizes[i][0], sizes[i][1]);
        Test_Check(draws == 5 && text_setups == 1 && draw_y[0] == (s32)fit.first_y,
                   "each line draws once");
        for (int line = 1; line < 5; ++line) {
            Test_Check(draw_y[line] >= draw_y[line - 1], "the lines run downward");
        }
        Test_Check(isfinite(last_scale_x) && isfinite(last_scale_y) && last_scale_x > 0.0f &&
                       last_scale_y > 0.0f,
                   "the text scale stays usable");
    }
}

/* A camera track draws its own overlay, lines and all. The tour of a pack arena has no track. */
static void check_overlay(void) {
    reset_cinema(320, 240);
    Cinema_AddMessage("PORT OF ADIA");
    Cinema_AddMessage("BLOOD LUST");

    draws = overlays = 0;
    tour_flies = false;
    Cinema_DrawSequenceOverlay(NULL);
    Test_Check(draws == 0 && overlays == 0, "a match in play shows no intro line");

    tour_flies = true;
    Cinema_DrawSequenceOverlay(NULL);
    Test_Check(draws == 2 && overlays == 0, "the tour of a pack arena shows the arena and the mode");

    draws = 0;
    cinema.active = 1;
    Cinema_DrawSequenceOverlay(NULL);
    Test_Check(draws == 0 && overlays == 1, "a camera track shows its own overlay and no line twice");
    tour_flies = false;
    Cinema_DrawSequenceOverlay(NULL);
    Test_Check(draws == 0 && overlays == 2, "a cartridge level keeps its overlay");

    reset_cinema(320, 240);
    tour_flies = true;
    Cinema_DrawSequenceOverlay(NULL);
    Test_Check(draws == 0, "a tour without lines draws none");
    tour_flies = false;
}

int main(void) {
    check_platform_push();
    check_platform_lift();
    check_reset();
    check_refresh_rates();
    check_boundary_timers();
    check_viewports();
    check_messages();
    check_overlay();
    return 0;
}
