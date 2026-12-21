#ifndef TEXTURE_SOUND_UPDATEAUDIOCONTEXT_H
#define TEXTURE_SOUND_UPDATEAUDIOCONTEXT_H
#include "TYPES.H"
extern void Sound_AcquireContextLock(s32 *engine);
extern void Sound_ReleaseContextLock(s32 *engine);
extern s32 Sound_UpdateAudioContext(void *context);
extern s32 Sound_FinishAudioContext(void *context);
/* In a native task step: are the pager mapped pages of a range in? When not, the first missing page is asked of the pager and
 * the step leaves the read for a later run, since a step has no thread a miss could stop. Outside a step always yes. */
extern int native_task_pages_ready(const void *start, unsigned long bytes);
/* True once after a pages_ready that answered no: the caller reads and clears it to know a page was asked for. */
extern int native_task_take_page_wait(void);
extern int g_audioPumpDeferred;
#endif
