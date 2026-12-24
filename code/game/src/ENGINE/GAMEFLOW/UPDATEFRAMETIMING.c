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
#include "COMMON/FRAMETIMING_RATE.H"
#include "RENDER/BUILDANDSUBMITSESSIONFRAME.H"
#include "RENDER/UPDATEFADETRANSITION.H"
#include "SCENE/CACHE_RUNCOMPACTIONPASSES.H"
#include "PORT/GAME_LOOP.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/WORLD.H"
#include "PORT/CAPTURE.H"
#include "PORT/RUNNER_MATCH.H"
extern u32 g_gameFrameCounter;
#line 15


#if defined(VERSION_DE)
extern f32 g_systemTimeFrameRateDe;
#endif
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
    f32 scaledFrameTime;
    f32 unusedTimingFloat1;
    s32 unusedTimingWord2;
    s32 unusedTimingWord3;
    s32 unusedTimingWord4;
    s32 unusedTimingWord5;
    s32 unusedTimingWord6;
    s32 unusedTimingWord7;
    s32 unusedTimingWord8;
    s32 unusedTimingWord9;
    s32 idle;
    u32 unusedTimingWord10;
    u32 unusedTimingWord11;
    u32 unusedTimingWord12;
    u32 sessionMode;
    u32 unusedTimingWord13;
    u32 unusedTimingWord14;
    u32 unusedTimingWord15;
    u32 unusedTimingWord16;
    u32 unusedTimingWord17;
    u32 unusedTimingWord18;
    u64 nowTicks;
    u64 elapsedUnits;
    u64 unusedTimingTicks19;

    nowTicks = Game_ClockTicks();
    elapsedUnits = ((nowTicks - g_previousFrameSystemTime) << 6) / 3000u;
#if defined(VERSION_DE)
    scaledFrameTime = (f32)elapsedUnits * g_systemTimeFrameScale * g_systemTimeFrameRateDe;
#else
    scaledFrameTime = (f32)elapsedUnits * g_systemTimeFrameScale * g_systemTimeFrameRate[0];
#endif
    g_previousFrameSystemTime = nowTicks;
    if (!G_FrontendActive()) {
        if (IsModeThirteen() == 0) {
            world->clockPaused = 0;
        } else {
            world->clockPaused = Menu_CountLiveNodes(&world->players->rendering.messageList.list.head);
        }
    }
    if (g_initialMatchStartPending != 0) {
        sessionMode = world->mode;
        if (sessionMode == 11) {
            world->clockPaused = 1;
            goto block_10;
        }
    } else {
block_10:
        sessionMode = world->mode;
    }
    (void)sessionMode;
    g_frameTimingTicks = (int)Game_FrameTimingTicks(g_lastFrameRetraceCount, g_previousFrameRetraceCount,
                                                    g_secondPreviousFrameRetraceCount, g_thirdPreviousFrameRetraceCount);
    g_frameElapsedTime = Game_FrameElapsedUnits((u32)g_frameTimingTicks, g_displayedFramebufferAndRefreshRate[1]);
    if (Cinema_IsSequenceInWindow() != 0 && !Capture_FixedStep()) {
        g_frameElapsedTime = scaledFrameTime;
    }
#if defined(VERSION_DE)
    if (Cinema_IsSequenceInWindow() != 0 && !Capture_FixedStep()) {
        g_frameElapsedTime = g_frameElapsedTime * g_systemTimeFrameRate[0];
    }
#endif
    Cache_RunCompactionPasses(0);
    ((g_currentTaskFrame) = (((Frame *)(g_gameSession.ring.current))));
#line 121
    BuildAndSubmitSessionFrame(world);
    noteBuiltFrame(g_gameFrameCounter != framesBuilt);
    world->transitionTime = world->transitionTime + g_frameElapsedTime;
    AdvanceGameClock(world);
    idle=idlePause(world);
    if ((idle != 0) && (world->mode != 16) && (world->target != 16)) {
        world->phase = 2;
        world->target = 16;
    }
}
