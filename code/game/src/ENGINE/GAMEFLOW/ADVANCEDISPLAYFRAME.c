#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/ADVANCEDISPLAYFRAME.H"
#include "RESMGR/X_PLUS.H"

extern unsigned int g_gameFrameCounter;
extern int g_gameLoopFrameCount;

/**
 * Advances the frame ring and alternates the color and depth buffer pointers for the next frame.
 * @param display Frame ring of the session.
 */
void AdvanceDisplayFrame(Display *display) {
 unsigned int index;
 index=++g_gameFrameCounter%g_renderFrameBufferCount;
 g_gameLoopFrameCount++;
 g_lightingBufferIndex=(s32)((u32)g_lightingBufferIndex^1U);
 ((display->current) = (&display->frames[index]));
}
