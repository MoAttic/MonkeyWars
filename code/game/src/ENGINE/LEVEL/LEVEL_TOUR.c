/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The intro of a pack arena. A cartridge level plays a camera track before the match. A pack arena has none and
 * flies the camera through its camera_tour.json once, or goes straight to the match when it has no such file. The arena of a pack
 * boss flies the pan of the boss instead, around the boss and the fighter of player 1.
 */
#include "assets/pack_additive.h"
#include "level/level_tour.h"

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "CONTPAD/CONTPAD.H"
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/LEVEL_TOUR.H"
#include "SCENE/LEVEL_SECTIONS.H"
#include "TRIALS/BOSS_MATCH.H"

extern void SetTransitionTarget(GameSession *object, int value);
extern void Pools_ResetActorPools(void *owner, s32 actorCount);
extern void Player_InitializePlayerPool(void *pool, s32 count, s32 forceActive);
extern void Scene_SetSelection(void *state, s32 selection, s32 mode);
extern void Scene_LoadPreviewBufferA(void *previewToLoad);
extern void Scene_LoadPreviewBufferB(void *state);
extern void Camera_UpdateViewProjectionAndEffects(GameplayCamera *camera);
extern void Gsky_SetPlayerViewInputs(GameplayCamera *camera, s32 bobSuppression, f32 yaw, f32 pitch, f32 sway, f32 roll,
                                     f32 x, f32 y, f32 z, f32 height, Shared_Quad rotation, void *floorPolygon,
                                     f32 zoomBlend, f32 zoomFov);
extern f32 Graphu64_GetHorizontalAngle(CVector3 *direction);
extern f32 Graphu64_GetVerticalAngle(CVector3 *direction);

/** The mode that plays the intro, the mode that starts the match and the phase in which a session fades to black. */
enum { INTRO_MODE = 12, MATCH_MODE = 13, FADE_OUT = 2 };

/** The tour of the intro that runs, null when the intro is the cartridge one, and its age in clock ticks. */
static const LevelTour *s_tour;
/** The tour that was read from the arena, which this file frees. The pan of a boss belongs to the boss. */
static LevelTour *s_own;
static f32 s_ticks;

/**
 * Finds the pack arena behind a scene key, level * 10 + 3010.
 * @param key The scene key.
 * @return The arena, or null for a cartridge level.
 */
static const Pack_Arena *arena_of(s32 key) {
    if (key < 3010 || (key - 3010) % 10 != 0)
        return nullptr;
    return Pack_ArenaByLevel((uint32_t)(key - 3010) / 10u);
}

/** Drops the tour of an earlier intro. */
static void close_tour(void) {
    LevelTour_Free(s_own);
    s_own = nullptr;
    s_tour = nullptr;
    s_ticks = 0.0f;
}

/**
 * Drops the tour of an earlier intro and takes the pan of the boss, or reads the tour of an arena. A broken tour stops the run.
 * @param arena The arena.
 */
static void open_tour(const Pack_Arena *arena) {
    char why[256] = "";
    close_tour();
    s_tour = BossMatch_Tour();
    if (s_tour)
        return;
    if (LevelTour_Load(Scene_LevelsVfs(), arena->directory, &s_own, why, sizeof why) != MOTECH_OK)
        G_Fatal("the arena %s: %s", arena->name, why);
    s_tour = s_own;
}

s32 G_LevelIntroMode(s32 key) {
    const Pack_Arena *arena = arena_of(key);
    if (!arena)
        return INTRO_MODE;
    open_tour(arena);
    return s_tour ? INTRO_MODE : MATCH_MODE;
}

bool G_LevelTourReset(GameSession *session) {
    const Pack_Arena *arena = arena_of(session->selector);
    if (arena)
        open_tour(arena);
    else
        close_tour();
    if (!s_tour)
        return false;
    Pools_ResetActorPools(&session->players[0], 1);
    Player_InitializePlayerPool(&session->menu[0], BossMatch_IntroSeats(), 0);
    BossMatch_IntroCast(session);
    for (SharedPlayer *player = (SharedPlayer *)session->menu[0].m_ActiveList.head; player;
         player = (SharedPlayer *)player->next) {
        player->controlKind = 0;
        ContPad_InitControllerInput(player->tuning, &g_botControllerProfile);
    }
    Scene_SetSelection(&g_world, session->selector, 0);
    Scene_LoadPreviewBufferA(&g_world);
    Scene_LoadPreviewBufferB(&g_world);
    return true;
}

bool G_LevelTourInput(GameSession *session) {
    if (!s_tour)
        return false;
    if (session->phase == FADE_OUT)
        return true;
    const bool confirmed = !g_gameSettings.counters.transitionActive && G_SequenceEnterTake();
    if (confirmed || s_ticks >= LevelTour_Seconds(s_tour) * g_gameClockTicksPerSecond)
        SetTransitionTarget(session, MATCH_MODE);
    return true;
}

bool G_LevelTourFlies(float *seconds) {
    if (!s_tour || g_gameSession.mode != INTRO_MODE || g_world.frozen == 1)
        return false;
    if (seconds)
        *seconds = s_ticks / g_gameClockTicksPerSecond;
    return true;
}

void G_LevelTourFrame(void) {
    if (!s_tour)
        return;
    if (g_world.frozen != 1)
        s_ticks += g_frameElapsedTime;
    BossMatch_IntroFrame();
    GameplayCamera *view = (GameplayCamera *)g_gameSession.players->active.head;
    if (!view)
        return;
    const f32 length = LevelTour_Seconds(s_tour);
    const f32 seconds = s_ticks / g_gameClockTicksPerSecond;
    float eye[3], target[3];
    if (!LevelTour_At(s_tour, seconds < length ? seconds : length, eye, target))
        G_Fatal("the camera tour has no place at %f seconds", (double)seconds);
    CVector3 direction = {target[0] - eye[0], target[1] - eye[1], target[2] - eye[2]};
    const Shared_Quad upright = {.f = {0.0f, 0.0f, 0.0f, 1.0f}};
    Gsky_SetPlayerViewInputs(view, 1, Graphu64_GetHorizontalAngle(&direction), -Graphu64_GetVerticalAngle(&direction),
                             0.0f, 0.0f, eye[0], eye[1], eye[2], 0.0f, upright, nullptr, 0.0f, 3.0f);
    /* The one player of an intro holds no control, so its update leaves the view as it stands. */
    if (g_world.frozen != 1)
        Camera_UpdateViewProjectionAndEffects(view);
}
