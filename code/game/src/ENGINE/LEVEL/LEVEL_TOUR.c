/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The intro of a pack arena. A cartridge level plays a camera track before the match. A pack arena has none and
 * flies the camera through its camera_tour.json once, or goes straight to the match when it has no such file.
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
#include "SCENE/LEVEL_SECTIONS.H"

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
static LevelTour *s_tour;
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

/**
 * Drops the tour of an earlier intro and reads the one of an arena. A broken tour stops the run.
 * @param arena The arena.
 */
static void open_tour(const Pack_Arena *arena) {
    char why[256] = "";
    LevelTour_Free(s_tour);
    s_tour = nullptr;
    s_ticks = 0.0f;
    if (LevelTour_Load(Scene_LevelsVfs(), arena->directory, &s_tour, why, sizeof why) != MOTECH_OK)
        G_Fatal("the arena %s: %s", arena->name, why);
}

/**
 * Picks the mode a match starts with.
 * @param key The scene key of the level.
 * @return The intro mode, or the match mode for a pack arena without a tour.
 */
s32 G_LevelIntroMode(s32 key) {
    const Pack_Arena *arena = arena_of(key);
    if (!arena)
        return INTRO_MODE;
    open_tour(arena);
    return s_tour ? INTRO_MODE : MATCH_MODE;
}

/**
 * Sets up the intro of a pack arena: its level loads by its scene key and the one player only holds the view. The
 * player takes no input, so no button opens a menu and nothing but the tour moves the camera.
 * @param session The session entering the intro.
 * @return False when the session holds no pack arena with a tour, and nothing was done.
 */
bool G_LevelTourReset(GameSession *session) {
    const Pack_Arena *arena = arena_of(session->selector);
    if (arena)
        open_tour(arena);
    else {
        LevelTour_Free(s_tour);
        s_tour = nullptr;
    }
    if (!s_tour)
        return false;
    Pools_ResetActorPools(&session->players[0], 1);
    Player_InitializePlayerPool(&session->menu[0], 1, 0);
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

/**
 * Ends the tour on any button, after one pass, or when a running sequence asks to go on. The session fades to black and
 * starts the match, and the camera flies on until the picture is gone.
 * @param session The session in the intro.
 * @return False when no tour runs, and the cartridge input rules apply.
 */
bool G_LevelTourInput(GameSession *session) {
    if (!s_tour)
        return false;
    if (session->phase == FADE_OUT)
        return true;
    const bool sequence = !g_gameSettings.counters.transitionActive && G_SequenceEnterTake();
    if (sequence || g_combinedControllerProfile.pressedButtons != 0 ||
        s_ticks >= LevelTour_Seconds(s_tour) * g_gameClockTicksPerSecond) {
        g_combinedControllerProfile.pressedButtons = 0;
        SetTransitionTarget(session, MATCH_MODE);
    }
    return true;
}

/** Moves the view to where the tour is, before the world is drawn. The clock waits while the level loads. */
void G_LevelTourFrame(void) {
    if (!s_tour)
        return;
    if (g_world.frozen != 1)
        s_ticks += g_frameElapsedTime;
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
    /* A running world rebuilds the view with its player. The fade in does not run the world. */
    if (g_world.frozen == 2)
        Camera_UpdateViewProjectionAndEffects(view);
}
