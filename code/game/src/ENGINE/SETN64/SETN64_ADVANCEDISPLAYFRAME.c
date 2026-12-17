#include "n64c_guest_os.h"
#include "COMMON/SESSIONHANDLERROW.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/SETN64_ADVANCEDISPLAYFRAME.H"
#include "RESMGR/X_PLUS.H"


extern void osCreateThread(void *, s32, void *, void *, void *, s32);
#line 14





extern s32 osSetThreadPri(s32 *, s32);





/* Advances the frame ring and alternates the color and depth buffer pointers for the next frame. */


extern unsigned int g_gameFrameCounter;

extern int g_gameLoopFrameCount;


void SetN64_StartBootstrapThread(void) {
#if __SIZEOF_POINTER__ > 4
    XPlus_FillMemory(g_bootstrapThreadStack, 0, 128);
    osCreateThread(g_bootstrapThread, 0, g_SetN64_RunBootstrapThreadPackedAddress24, 0, g_bootstrapThreadStack + 0x80, g_bootstrapThreadPriority);
#else
#line 34
    XPlus_FillMemory(GUEST_PTR(g_bootstrapThreadStack, void *), 0, 128);
    osCreateThread(g_bootstrapThread, 0, g_SetN64_RunBootstrapThreadPackedAddress24, 0, (g_bootstrapThreadStack + 0x80), g_bootstrapThreadPriority);
#endif
#line 36
    osStartThread(g_bootstrapThread);
}

void SetN64_StartGameThreadAndIdle(s32 *gameSession, s32 threadArgument) {
#if __SIZEOF_POINTER__ > 4
    XPlus_FillMemory(g_gameThreadStack, 1, 0x8000);
    osCreateThread(g_gameThread, 1, g_SetN64_RunGameThreadPackedAddress24, (void *)(__UINTPTR_TYPE__)(u32)threadArgument, g_schedulerThreadStack, g_gameThreadPriority);
#else
#line 40
    XPlus_FillMemory(GUEST_PTR(g_gameThreadStack, void *), 1, 0x8000);
    osCreateThread(g_gameThread, 1, g_SetN64_RunGameThreadPackedAddress24, GUEST_PTR(threadArgument, void *), g_schedulerThreadStack, g_gameThreadPriority);
#endif
#line 42
    osStartThread(g_gameThread);
    {
        s32 schedulingPriority = g_videoFrameSchedulingMode;
        ((GameSession *)gameSession)->enabled = 0;
        osSetThreadPri(0, schedulingPriority);
    }
loop_1:
    goto loop_1;
}

void SetN64_AdvanceDisplayFrame(Display *display) {
 unsigned int index; Frame *frame;
 index=++g_gameFrameCounter%g_renderFrameBufferCount;
 g_gameLoopFrameCount++;
 g_lightingBufferIndex^=1;
#if __SIZEOF_POINTER__ > 4
 GUEST_SET(display->current, &display->frames[index]);
#else
#line 57
 display->current=&display->frames[index];
#endif
#line 58
#if __SIZEOF_POINTER__ > 4
 GUEST_GET(display->current, Frame *)->commands = GUEST_WORD(unsigned int, displayListBuffer(g_lightingBufferIndex ? g_displayListBufferOne : g_displayListBufferZero));
#else
#line 58
 display->current->commands = g_lightingBufferIndex ? g_displayListBufferOne : g_displayListBufferZero;
#endif
#line 59
#if __SIZEOF_POINTER__ > 4
 frame = GUEST_GET(display->current, Frame *);
#else
#line 59
 frame = display->current;
#endif
#line 60
#if __SIZEOF_POINTER__ > 4
 frame->secondCommands = GUEST_WORD(unsigned int, displayListBuffer(g_lightingBufferIndex ? g_secondaryDisplayListBufferZero : g_secondaryDisplayListBufferOne));
#else
#line 60
 frame->secondCommands = g_lightingBufferIndex ? g_secondaryDisplayListBufferZero : g_secondaryDisplayListBufferOne;
#endif
#line 61
}
