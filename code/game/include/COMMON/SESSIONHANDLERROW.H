#include "PORT/STORAGE_VIEW.H"
#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SESSIONHANDLERROW_H
#define COMMON_SESSIONHANDLERROW_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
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







#include "COMMON/DISPLAY.H"





extern int g_gameThreadPriority;

extern int g_sessionUpdateCount;




#include "COMMON/RENDERCOUNTERS.H"

extern OSMesg g_gameSchedulerMessages[];

extern void * g_displayListCursor;
extern s32 g_schedulerThreadPriority;
extern u32 g_renderFrameBufferCount;
extern void *g_colorImageBuffers[];
extern void Sched_InitializeSchedulerThread(Panel *, s32, s32, s32, u8);
#include "COMMON/SCHEDULER_OPERATIONS.H"
extern void R_MtxIdent(s32 *);
extern void Items_ResetGameOptions(void *);

typedef Node_Pak_CountLiveNodes TimingQueue;

/* Drawing callback followed by the remaining two state-dispatch slots. */
typedef struct FrameCallback {
 void *draw;
#line 73
 void *auxiliary0;
#line 74
 void *auxiliary1;
#line 75
} FrameCallback;
extern FrameCallback g_sessionDrawHandlers[];
extern u64 osGetTime(void);
extern s32 Cinema_GetSequenceRequest(void);
extern u32 Cinema_GetPlaybackPauseState(void);
extern s32 Menu_CountLiveNodes(Node_Pak_CountLiveNodes **);
struct GameSession;
extern void AdvanceGameClock(struct GameSession *);
extern void Track_RequestCameraRefresh(void);
extern u32 g_previousFrameRetraceCount;
extern u32 g_secondPreviousFrameRetraceCount;
extern u32 g_thirdPreviousFrameRetraceCount;
extern u32 g_lastFrameRetraceCount;
extern f32 g_displayedFramebufferAndRefreshRate[2];
extern void *g_matchEndingTeamWheelClose;

extern u32 g_maximumDisplayListBytes;
extern f32 rwFrameBuildSeconds;
extern f32 g_sessionFrameFadeMaximum;
extern void Cache_SelectResourceSlot(s32,s32);
extern void CommitSessionInputs(void *);

extern int Control_IsSnapshotActive(void);

extern unsigned int native_fpu_get_control(void);
extern char g_buildVersionTextBuffer[];
extern char g_buildVersionFormat[];
extern char g_buildDateTimeTextRev1[];
extern char g_buildVersionSuffix[];

extern void SelectSpawnAfterCredits(void *session, s32 selectionValues);

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
