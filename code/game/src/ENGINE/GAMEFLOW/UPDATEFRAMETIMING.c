#include "PORT/MENU_SEAM.H"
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
#include "PORT/SHOWCASE.H"
extern u32 g_gameFrameCounter;
#line 15


static inline s32 idlePause(GameSession *world) {
 if(Menu_CountLiveNodes(&g_gameSession.match.messages)==0 && Cinema_IsSequenceInWindow()!=0 && Cinema_GetSequenceRequest()==120) {
 if(g_gameSettings.counters.first==0) {
 if(world->clockPaused==0) { g_gameSettings.counters.first=1;Track_RequestCameraRefresh(); }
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
/* Tells the still capture where the frame just built stands: the flyover camera or the match in play. */
static void noteBuiltFrame(int drawn) {
    const int playing = Runner_MatchInPlay();
    const int flyover = playing && Cinema_IsSequenceActive() != 0;
    Capture_FrameBuilt(flyover, flyover ? ((Shared_MenuContext *)g_cinemaSequenceState)->time : 0.0f,
                       playing && !flyover && g_world.frozen == 0, drawn);
}
/* Update the frame timestep, render the frame, and advance the session mode. */
void UpdateFrameTiming(GameSession *world) {
    const u32 framesBuilt = g_gameFrameCounter;
    s32 idle;

    if (!G_FrontendActive()) {
        if (IsModeThirteen() == 0) {
            world->clockPaused = 0;
        } else {
            world->clockPaused = Menu_CountLiveNodes((void *)&world->players->rendering.messageList.list.head);
        }
    }
    if (g_initialMatchStartPending != 0 && world->mode == 11) {
        world->clockPaused = 1;
    }
    /* Every frame passes the same game time, cinema sequences included: the step never reads the host clock. */
    g_frameElapsedTime = GAME_FRAME_TIME_UNITS;
    Cache_RunCompactionPasses(0);
    ((g_currentTaskFrame) = (((Frame *)(g_gameSession.ring.current))));
#line 121
    BuildAndSubmitSessionFrame(world);
    noteBuiltFrame(g_gameFrameCounter != framesBuilt);
    if (g_gameFrameCounter != framesBuilt) {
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
