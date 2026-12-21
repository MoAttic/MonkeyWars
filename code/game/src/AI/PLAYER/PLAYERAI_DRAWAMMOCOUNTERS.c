#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "TYPES.H"
#include "PORT/SPLIT_TEXT_SCALE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/TRIPLE.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "PORT/HUD_ANCHOR.H"
#include "debug/dbg_probe.h"

void Playerai_DrawAmmoCounters(PowerHudPlayer *player, Shared_HudView *view) {
    f32 sx,sy,numberScale,offset,halfWidth,x,y;
    /* The counters are placed from the view's left edge (((Shared_ActorView *)player)->hudMovers[0].x * sx + ((GameplayCamera *)view)->viewLeft). */
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT);
    sx=((GameplayCamera *)view)->viewWidth/(f32)g_hudReferenceViewportWidth;
    sy=((GameplayCamera *)view)->viewHeight/(f32)g_hudReferenceViewportHeight;
    sx=sy=SplitText_Uniform(sx,sy);
    if (Frontend_GetScreenMode()==0) {
        numberScale=g_playerAmmoNumberScaleStandard;
        offset=g_playerAmmoNumberOffsetStandard;
    } else {
        numberScale=g_playerAmmoNumberScaleAlternate;
        offset=g_playerAmmoNumberOffsetAlternate;
    }
    halfWidth=sx*g_playerAmmoIconHalfWidth;
    if(((Shared_ActorView *)player)->ammo[0]!=((Shared_ActorView *)player)->hudMovers[0].handle || ((Shared_ActorView *)player)->weaponChanged) {
        if(Frontend_GetScreenMode()==0) OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[0],g_playerAmmoFirstMoverScript);
        else OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[0],g_playerAmmoFirstMoverScript+12);
        ((Shared_ActorView *)player)->weaponChanged=0;
        ((Shared_ActorView *)player)->hudMovers[0].handle=((Shared_ActorView *)player)->ammo[0]; DBG_AMMO_PROBE(0, ((Shared_ActorView *)player)->ammo[0]);
    }
    if(((Shared_ActorView *)player)->ammo[1]!=((Shared_ActorView *)player)->hudMovers[1].handle || ((Shared_ActorView *)player)->secondaryChanged) {
        if(Frontend_GetScreenMode()==0) OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[1],g_playerAmmoSecondMoverScript-12);
        else OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[1],g_playerAmmoSecondMoverScript);
        ((Shared_ActorView *)player)->secondaryChanged=0;
        ((Shared_ActorView *)player)->hudMovers[1].handle=((Shared_ActorView *)player)->ammo[1]; DBG_AMMO_PROBE(1, ((Shared_ActorView *)player)->ammo[1]);
    }
    if(((Shared_ActorView *)player)->ammo[2]!=((Shared_ActorView *)player)->hudMovers[2].handle || ((Shared_ActorView *)player)->specialChanged) {
        if(Frontend_GetScreenMode()==0) OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[2],g_playerAmmoThirdMoverScriptStandard);
        else OnScreen_StartMoverScript(&((Shared_ActorView *)player)->hudMovers[2],g_playerAmmoThirdMoverScriptAlternate);
        ((Shared_ActorView *)player)->specialChanged=0;
        ((Shared_ActorView *)player)->hudMovers[2].handle=((Shared_ActorView *)player)->ammo[2]; DBG_AMMO_PROBE(2, ((Shared_ActorView *)player)->ammo[2]);
    }
    if(Playerai_GetSelectedAmmoIcon(player)!=-1) {
        if(((uintptr_t)(((Shared_ActorView *)player)->hudMovers[0].active)) && ((Shared_ActorView *)player)->hudMovers[0].state && ((Shared_ActorView *)player)->selectedAction<18) {
#line 41
            x=((Shared_ActorView *)player)->hudMovers[0].x*sx+((GameplayCamera *)view)->viewLeft;
            y=((Shared_ActorView *)player)->hudMovers[0].y*sy+((GameplayCamera *)view)->viewTop+((GameplayCamera *)view)->viewHeight;
            x+=offset;
            OnScreen_DrawSpriteResource(3050,0,x-halfWidth,(y-sy*g_playerAmmoFirstIconYOffset),sx,sy,1, 0xffffffffu);
            x-=sx*g_playerAmmoFirstNumberXOffset;
            y-=sy*g_playerAmmoFirstNumberYOffset;
            OnScreen_DrawSpriteNumber(((Shared_ActorView *)player)->ammo[0],x,y,sx*numberScale,sy,1,0,0, 0xffffffffu);
        }
        if(((uintptr_t)(((Shared_ActorView *)player)->hudMovers[1].active)) && ((Shared_ActorView *)player)->hudMovers[1].state && ((Shared_ActorView *)player)->selectedAction<18) {
#line 50
            x=((Shared_ActorView *)player)->hudMovers[1].x*sx+((GameplayCamera *)view)->viewLeft;
            y=((Shared_ActorView *)player)->hudMovers[1].y*sy+((GameplayCamera *)view)->viewTop+((GameplayCamera *)view)->viewHeight;
            x+=offset;
            OnScreen_DrawSpriteResource(3051,0,x-halfWidth,(y-sy*g_playerAmmoSecondIconYOffset),sx,sy,1, 0xffffffffu);
            x-=sx*g_playerAmmoSecondNumberXOffset;
            y-=sy*g_playerAmmoSecondNumberYOffset;
            OnScreen_DrawSpriteNumber(((Shared_ActorView *)player)->ammo[1],x,y,sx*numberScale,sy,1,0,0, 0xffffffffu);
        }
        if(((uintptr_t)(((Shared_ActorView *)player)->hudMovers[2].active)) && ((Shared_ActorView *)player)->hudMovers[2].state && ((Shared_ActorView *)player)->selectedAction<18) {
#line 59
            x=((Shared_ActorView *)player)->hudMovers[2].x*sx+((GameplayCamera *)view)->viewLeft;
            y=((Shared_ActorView *)player)->hudMovers[2].y*sy+((GameplayCamera *)view)->viewTop+((GameplayCamera *)view)->viewHeight;
            x+=offset;
            OnScreen_DrawSpriteResource(3052,0,x-halfWidth,(y-sy*g_playerAmmoThirdIconYOffset),sx,sy,1, 0xffffffffu);
            x-=sx*g_playerAmmoThirdNumberXOffset;
            y-=sy*g_playerAmmoThirdNumberYOffset;
            OnScreen_DrawSpriteNumber(((Shared_ActorView *)player)->ammo[2],x,y,sx*numberScale,sy,1,0,0, 0xffffffffu);
        }
    }
    HUD_ANCHOR_END();
}
