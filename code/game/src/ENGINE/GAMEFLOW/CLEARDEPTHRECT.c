#include "include_asm.h"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/HUD_REFERENCE.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "ONSCRN/HUD_DRAW.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "RENDER/DRAWTEXTLINES.H"
#include "ENGINE/GAMEFLOW/CLEARDEPTHRECT.H"

/* The renderer clears depth for the open HUD pass, which is the view being drawn, so the rectangle and the other
 * arguments of the callers play no part. */
void ClearDepthRect(void *, s32, s32, s32, s32, s32) {
    Hud_DepthClear();
}
