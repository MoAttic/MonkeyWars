#include <math.h>
#include <stdio.h>
#include "PORT/MENU_SEAM.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "renderer/r_level_light.h"
#include "renderer/r_model.h"
#include "renderer/r_rig.h"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/TRIPLE.H"
#include "COMMON/FIXED_STEP.H"
#include "RENDER/BUILDANDSUBMITSESSIONFRAME.H"
#include "RENDER/UPDATEFADETRANSITION.H"
#include "SCENE/CACHE_RUNCOMPACTIONPASSES.H"
#include "PORT/GAME_LOOP.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "PORT/CAPTURE.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/LEVEL_TOUR.H"
#include "PORT/SHOWCASE.H"
#include "PORT/PAUSE_STATE.H"
#include "ENGINE/GAMEFLOW/UPDATEFRAMETIMING.H"
extern u32 g_gameFrameCounter;
#line 15


static inline s32 idlePause(GameSession *world) {
 if(Menu_CountLiveNodes(&g_gameSession.match.messages)==0 && Cinema_IsSequenceInWindow()!=0 && Cinema_GetSequenceRequest()==120) {
 if(g_gameSettings.counters.first==0) {
 if(world->simFrozen==0) { g_gameSettings.counters.first=1;Track_RequestCameraRefresh(); }
 goto checkFlag;
 }
 goto active;
 }
 checkFlag:
 if(g_gameSettings.counters.first!=0) {
 active:
 if(Cinema_GetPlaybackPauseState()!=0) return 1;
 }
 return 0;
}
/* Tells whether the frame just built is one the still capture counts, thirty a second at any tick rate. The flyover counts by
 * the place of its camera and not by the authored clock: that clock can stand half a frame off the start of the flyover. */
static bool captureCounts(int flyover, float seconds) {
    static float s_place = -1.0f; /* the thirtieth the flyover camera counted last */
    if (!flyover) {
        s_place = -1.0f;
        return Game_AuthoredFrameDue();
    }
    const float place = floorf(seconds * (float)GAME_AUTHORED_HZ + 0.001f);
    const bool moved = place != s_place;
    s_place = place;
    return moved;
}
/* Tells the still capture where the frame just built stands: the flyover camera or the match in play. */
static void noteBuiltFrame(int drawn) {
    const int playing = Runner_MatchInPlay();
    const int track = playing && g_gameSession.simFrozen == 0 && Cinema_IsSequenceActive() != 0;
    float seconds = track ? ((Shared_MenuContext *)g_cinemaSequenceState)->time : 0.0f;
    const int flyover = G_LevelTourFlies(&seconds) || track;
    if (!captureCounts(flyover, seconds)) {
        return;
    }
    Capture_FrameBuilt(flyover, seconds, playing && !flyover && g_world.frozen == 0, drawn);
    const GameplayCamera *const view = g_gameSession.players->active.head;
    if (Capture_StillDue() && view != nullptr) {
        /* The first camera in metres, so another program can draw the same view. The row of w is the way it looks. */
        const f32 *m = view->viewProjection;
        const f32 metre = 1.0f / (float)R_RIG_UNITS_PER_METRE;
        (void)fprintf(stderr, "capture: camera at %.3f %.3f %.3f looks %.4f %.4f %.4f, %.2f degrees high, aspect %.4f\n",
                      (double)(view->position.x * metre), (double)(view->position.y * metre),
                      (double)(view->position.z * metre), (double)m[3], (double)m[7], (double)m[11], (double)view->fovY,
                      (double)view->aspect);
        size_t pieces = 0;
        const size_t left = R_LevelLightWallsLeft(&pieces);
        (void)fprintf(stderr, "capture: %zu of %zu baked walls are known to the lamps\n", pieces - left, pieces);
        R_WeaponLight held;
        R_ModelWeaponLight(&held);
        (void)fprintf(stderr,
                      "capture: weapon eye %.3f %.3f %.3f wall %.3f walls %u shown %.4f amount %.4f lamps %.4f level %.4f\n",
                      (double)(held.eye[0] * metre), (double)(held.eye[1] * metre), (double)(held.eye[2] * metre),
                      (double)(held.reach * metre), (unsigned)held.walls, (double)held.shown, (double)held.amount,
                      (double)held.lamps, (double)held.level);
    }
}
/* Update the frame timestep, render the frame, and advance the session mode. */
/** Tells whether mode thirteen is on with a message of the match still shown. */
static bool shows_match_messages(GameSession *world) {
    return IsModeThirteen() != 0 && Menu_CountLiveNodes((void *)&world->players->rendering.messageList.list.head) != 0;
}

void UpdateFrameTiming(GameSession *world) {
    const u32 framesBuilt = g_gameFrameCounter;
    s32 idle;

    const bool starting = g_initialMatchStartPending != 0 && world->mode == 11;
    if (!G_FrontendActive()) {
        /* No screen is up, so no pause bay stands. */
        G_PauseReason(MOTECH_PAUSE_MENU, false);
        G_PauseWorldHold(starting || shows_match_messages(world));
    } else if (starting) {
        G_PauseWorldHold(true);
    }
    /* A frame passes the time of its tick, cinema sequences included: the step never reads the host clock. */
    g_frameElapsedTime = Game_FrameStep();
    Cache_RunCompactionPasses(0);
    ((g_currentTaskFrame) = (((Frame *)(g_gameSession.ring.current))));
#line 121
    BuildAndSubmitSessionFrame(world);
    noteBuiltFrame(g_gameFrameCounter != framesBuilt);
    if (g_gameFrameCounter != framesBuilt && Game_AuthoredFrameDue()) {
        G_ShowcaseFrame();
    }
    world->transitionTime = world->transitionTime + g_frameElapsedTime;
    AdvanceGameClock(world);
    idle=idlePause(world);
    if ((idle != 0) && (world->mode != 16) && (world->target != 16)) {
        world->phase = 2;
        world->target = 16;
    }
}
