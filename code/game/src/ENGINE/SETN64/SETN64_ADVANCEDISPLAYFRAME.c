#include "n64c_guest_os.h"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/SETN64_ADVANCEDISPLAYFRAME.H"
#include "RESMGR/X_PLUS.H"


#line 14










/* Advances the frame ring and alternates the color and depth buffer pointers for the next frame. */


extern unsigned int g_gameFrameCounter;

extern int g_gameLoopFrameCount;


void SetN64_StartGameThreadAndIdle(s32 *gameSession, s32 threadArgument);
extern GameSession g_gameSession;

void SetN64_StartBootstrapThread(void) {
    SetN64_StartGameThreadAndIdle(&g_gameSession, 0);
}

/* The game has no thread: the frame driver calls it for every scheduler message, and Sys_OsStartGame owes it its first call. */
extern void Sys_OsStartGame(void);
void SetN64_StartGameThreadAndIdle(s32 *gameSession, s32 threadArgument) {
    (void)threadArgument;
    ((GameSession *)gameSession)->enabled = 0;
    Sys_OsStartGame();
}

void SetN64_AdvanceDisplayFrame(Display *display) {
 unsigned int index;
 index=++g_gameFrameCounter%g_renderFrameBufferCount;
 g_gameLoopFrameCount++;
 g_lightingBufferIndex^=1;
#if __SIZEOF_POINTER__ > 4
 GUEST_SET(display->current, &display->frames[index]);
#else
#line 57
 display->current=&display->frames[index];
#endif
}
