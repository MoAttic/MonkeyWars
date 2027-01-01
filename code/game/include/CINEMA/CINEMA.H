#ifndef CINEMA_CINEMA_H
#define CINEMA_CINEMA_H
#include "COMMON/GROUP.H"
extern void Cinema_EndSequence(void);
extern void Cinema_RequestSequenceFade(void);
extern int Cinema_HasSequenceResource(void);
extern s32 Cinema_HasSequenceEnded(void);
extern void Cinema_UpdateSequenceTrack(void *camera);
extern unsigned int Cinema_GetPlaybackFlag(void);
extern void Cinema_ClearPlaybackPauseState(void);
extern int Cinema_IsSequenceFlagTwoSet(void);
extern int Cinema_GetActiveSettingOne(void);
extern int Cinema_GetActiveSettingZero(void);
extern void Cinema_SetLetterboxState(void *letterboxEnabled);
extern void Cinema_SetResponse(float responseValue);
extern void Cinema_ClearResponse(void);
extern void Cinema_SetLoopMode(int loopMode);
extern void Cinema_ResetViewport(void);
extern void Cinema_SetViewport(int viewportWidth, int viewportHeight, int viewportLeft, int viewportTop);
extern void Cinema_SuspendViewport(void); /* port: a full screen page covers the sequence viewport; holds nest */
extern void Cinema_ResumeViewport(void);  /* port: the page is gone; the last hold restores the viewport */
/**
 * Carries the viewport of the sequence over to a reference screen of another size, so it keeps its share of the picture. The running
 * camera moves with it.
 * @param fromWidth Width of the reference screen before the change, above 0.
 * @param fromHeight Height of that screen, above 0.
 */
extern void Cinema_ReferenceScreenChanged(int fromWidth, int fromHeight);
extern void Cinema_ClearMessageCount(void);
extern float Cinema_GetScaledSequenceValue(void);
extern void Cinema_InitializeSequenceOnce(s32 unused);
extern void Cinema_CloseSequenceOnce(void);
extern void Cinema_AdvanceSequenceTime(void);
extern int Cinema_GetSequenceActiveState(void);
#endif
