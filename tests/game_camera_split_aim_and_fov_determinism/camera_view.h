/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A world of one to four players and their views, over the real camera pool records of the game
 * session. */
#ifndef TESTS_CAMERA_VIEW_H
#define TESTS_CAMERA_VIEW_H

#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "CAMERA/CAMERA_LENS.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "PORT/PLAYER_COMMAND.H"
#include "input/in_look.h"
#include "motech/engine.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"

extern void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera);
extern void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *state);
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

enum { VIEW_PLAYERS = 4 };

typedef struct ViewSurface {
    int width, height;
} ViewSurface;

/* The player camera update ends by sweeping the aim ray through the level's collision, which these
 * tests do not load. This definition wins over the game's. */
void Playerai_UpdateAimAndLockMarker(SharedPlayer *player);
void Playerai_UpdateAimAndLockMarker(SharedPlayer *player) {
    (void)player;
}

static int failures;
static MoTechEngine *view_engine;

#define EXPECT(cond, ...)                                                                          \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            failures++;                                                                            \
            (void)printf("FAIL line %d: ", __LINE__);                                              \
            (void)printf(__VA_ARGS__);                                                             \
            (void)printf("\n");                                                                    \
        }                                                                                          \
    } while (0)

static GameplayCamera view_cams[VIEW_PLAYERS];
static SharedPlayer view_players[VIEW_PLAYERS];
static Shared_PlayerSettingsRecord view_records[VIEW_PLAYERS];

static inline bool close_to(float a, float b, float tolerance) {
    return fabsf(a - b) <= tolerance;
}

static inline bool all_finite(const float *values, int count) {
    for (int i = 0; i < count; i++)
        if (!isfinite(values[i]))
            return false;
    return true;
}

/* Loads the view's own shake channel the way the camera reads it: a radius and an amplitude on each
 * axis. A view is always at the centre of its own channel. */
static inline void view_shake(GameplayCamera *camera, float amplitude) {
    camera->shake.m_Radius = 500.0f;
    camera->shake.x.mode = camera->shake.y.mode = camera->shake.z.mode = 1;
    camera->shake.x.value = camera->shake.y.value = camera->shake.z.value = amplitude;
}

static inline bool finite_point(CVector3 point) {
    return isfinite(point.x) && isfinite(point.y) && isfinite(point.z);
}

/* The render target the camera takes AUTO's aspect from: 4:3 unless a test sets another. No window
 * is open here, so this definition stands in for the video layer's. */
static uint32_t view_target_width = 640;
static uint32_t view_target_height = 480;

bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height);
bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    *width = view_target_width;
    *height = view_target_height;
    return true;
}

static inline void view_boot(void) {
    view_engine = motech_engine_create(nullptr);
    assert(view_engine != nullptr);
    const int registered = Sys_CvarsRegister(motech_engine_cvars(view_engine));
    assert(registered == MOTECH_OK);
    Sys_EngineBind(view_engine);
}

static inline int view_finish(const char *name) {
    Sys_EngineBind(nullptr);
    motech_engine_destroy(view_engine);
    if (failures) {
        (void)printf("%s: %d failure(s)\n", name, failures);
        return 1;
    }
    (void)printf("%s: ok\n", name);
    return 0;
}

/* Passes the turn of a player's device through a move command, as the match does before the view moves. */
static inline void view_pass_look(int seat) {
    const NativeMouseLook turn = IN_LookTakeStep(seat);
    Com_RngReseed(1); /* a command names the step of the shared record */
    Player_CommandLook(&view_players[seat], turn.x, turn.y);
    Player_CommandPass(&view_players[seat]);
}

/* One camera as the pool leaves it: cleared, then the fields the game sets before its first update.
 */
static inline void view_camera_init(GameplayCamera *camera, int index) {
    memset(camera, 0, sizeof *camera);
    camera->index = index;
    camera->farPlane = 7168.0f;
    camera->previousFarPlane = 7168.0f;
    camera->verticalFieldOfView = 60.0f;
    camera->stretchX = 1.0f;
    camera->stretchY = 1.0f;
    camera->kickStep = 50;
    camera->floorSampleData.f[3] = 1.0f;
}

/* Clears the session and links count players, each owning a view on the reference surface of width
 * by height. */
static inline void view_world(int count, ViewSurface surface, float step) {
    memset(&g_gameSession.players[0], 0, sizeof g_gameSession.players[0]);
    memset(&g_gameSession.menu[0], 0, sizeof g_gameSession.menu[0]);
    memset(view_players, 0, sizeof view_players);
    memset(view_records, 0, sizeof view_records);
    g_hudReferenceViewportWidth = surface.width;
    g_hudReferenceViewportHeight = surface.height;
    g_frameElapsedTime = step;
    Camera_SetCullPane(0.0f, 0.0f, 0.0f);
    Camera_SetFov(0);
    view_camera_init(&g_gameSession.players[0].rendering, 0);
    for (int i = 0; i < count; i++) {
        view_camera_init(&view_cams[i], i);
        view_cams[i].next = i + 1 < count ? &view_cams[i + 1] : nullptr;
        view_players[i].view = &view_cams[i];
        view_players[i].record = &view_records[i];
        view_players[i].playerIndex = i;
        view_players[i].controller = &g_controllerProfiles[i];
        view_players[i].next = i + 1 < count ? &view_players[i + 1] : nullptr;
    }
    g_gameSession.players[0].active.head = (void *)&view_cams[0];
    g_gameSession.players[0].active.count = count;
    g_gameSession.menu[0].m_ActiveList.head = (void *)&view_players[0];
    g_gameSession.menu[0].m_ActiveList.count = count;
    g_gameSession.menu[0].count = count;
}

#endif
