#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SESSIONHANDLERROW_H
#define COMMON_SESSIONHANDLERROW_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GFX.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/RENDER_DIRECTION.H"



struct SessionPlayerItemResetView;
typedef struct SessionPlayerItemResetView SessionPlayerItemResetView;






struct SessionPlayerItemResetView;


extern int g_bootstrapThreadPriority;


extern int g_videoFrameSchedulingMode;



#include "COMMON/DISPLAY.H"





extern int g_gameThreadPriority;

extern int g_sessionUpdateCount;




#include "COMMON/RENDERCOUNTERS.H"

extern char g_gameSchedulerMessages[];

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 53
extern Gfx *g_displayListCursor;
#endif
extern s32 g_schedulerThreadPriority;
extern u32 g_renderFrameBufferCount;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_colorImageBuffers[];
#else
#line 56
extern void *g_colorImageBuffers[];
#endif
extern void Sched_InitializeSchedulerThread(Panel *, s32, s32, s32, u8);
#include "COMMON/SCHEDULER_OPERATIONS.H"
extern void guMtxIdent(s32 *);
extern void Items_ResetGameOptions(void *);

typedef Node_Pak_CountLiveNodes TimingQueue;
typedef struct TimingWorld {
 char pad0[0x255C8];
 RaceViewportState viewport;
 char pad267C8[0x5E8]; f32 elapsedTime;
 s32 previousMode; u32 currentMode,pendingMode;
 u8 fadeFast; u8 fadeMode;
 char pad26DC2[2]; f32 fade;
 char pad26DC8[0xC]; s32 menuNodeCount;
} TimingWorld;
/* Drawing callback followed by the remaining two state-dispatch slots. */
typedef struct FrameCallback {
#if __SIZEOF_POINTER__ > 4
 N64cGuestPtr draw;
#else
#line 72
 void (*draw)(TimingWorld *);
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
 N64cGuestPtr auxiliary0;
#else
#line 73
 void (*auxiliary0)(TimingWorld *);
#endif
#line 74
#if __SIZEOF_POINTER__ > 4
 N64cGuestPtr auxiliary1;
#else
#line 74
 void (*auxiliary1)(TimingWorld *);
#endif
#line 75
} FrameCallback;
extern FrameCallback g_sessionDrawHandlers[];
extern u64 osGetTime(void);
extern s32 Cinema_GetSequenceRequest(void);
extern u32 Cinema_GetPlaybackPauseState(void);
extern s32 Menu_CountLiveNodes(Node_Pak_CountLiveNodes **);
struct GameSession;
extern void SetN64_AdvanceGameClock(struct GameSession *);
extern void Track_RequestCameraRefresh(void);
extern u32 g_previousFrameRetraceCount;
extern u32 g_secondPreviousFrameRetraceCount;
extern u32 g_thirdPreviousFrameRetraceCount;
extern u32 g_lastFrameRetraceCount;
extern f32 g_displayedFramebufferAndRefreshRate[2];
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_matchEndingTeamWheelClose;
#else
#line 109
#undef g_matchEndingTeamWheelClose
extern GUEST_PTR_FIELD(void *) g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, TimingQueue *)
#endif

extern u32 g_maximumDisplayListBytes;
extern f32 rwFrameBuildSeconds;
extern f32 g_sessionFrameFadeMaximum;
extern void Cache_SelectResourceSlot(s32,s32);
extern void SetN64_CommitSessionInputs(void *);

extern int Control_IsSnapshotActive(void);

extern s32 __osGetFpcCsr(void);
extern char g_buildVersionTextBuffer[];
extern char g_buildVersionFormat[];
extern char g_buildDateTimeTextRev1[];
extern char g_buildVersionSuffix[];

extern void SetN64_SelectSpawnAfterCredits(void *session, s32 selectionValues);

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SESSIONHANDLERROW_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SESSIONHANDLERROW_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
