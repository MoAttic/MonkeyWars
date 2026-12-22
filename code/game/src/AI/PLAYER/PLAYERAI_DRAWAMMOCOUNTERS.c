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

void Playerai_DrawAmmoCounters(PowerHudPlayer *player, GameplayCamera *view) {
    f32 sx,sy,numberScale,offset,halfWidth,x,y;
    /* The counters are placed from the view's left edge (((SharedPlayer *)player)->hudMovers[0].x * sx + ((GameplayCamera *)view)->viewLeft). */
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
    halfWidth=sx*g_playerAmmoIconHalfWidth*Hud_TextAspectScale();
    if(((SharedPlayer *)player)->ammo[0]!=((SharedPlayer *)player)->hudMovers[0].handle || ((SharedPlayer *)player)->weaponChanged) {
        if(Frontend_GetScreenMode()==0) OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[0],g_playerAmmoFirstMoverScript);
        else OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[0],g_playerAmmoFirstMoverScript+12);
        ((SharedPlayer *)player)->weaponChanged=0;
        ((SharedPlayer *)player)->hudMovers[0].handle=((SharedPlayer *)player)->ammo[0]; DBG_AMMO_PROBE(0, ((SharedPlayer *)player)->ammo[0]);
    }
    if(((SharedPlayer *)player)->ammo[1]!=((SharedPlayer *)player)->hudMovers[1].handle || ((SharedPlayer *)player)->secondaryChanged) {
        if(Frontend_GetScreenMode()==0) OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[1],g_playerAmmoSecondMoverScript);
        else OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[1],g_playerAmmoSecondMoverScript+12);
        ((SharedPlayer *)player)->secondaryChanged=0;
        ((SharedPlayer *)player)->hudMovers[1].handle=((SharedPlayer *)player)->ammo[1]; DBG_AMMO_PROBE(1, ((SharedPlayer *)player)->ammo[1]);
    }
    if(((SharedPlayer *)player)->ammo[2]!=((SharedPlayer *)player)->hudMovers[2].handle || ((SharedPlayer *)player)->specialChanged) {
        if(Frontend_GetScreenMode()==0) OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[2],g_playerAmmoThirdMoverScriptStandard);
        else OnScreen_StartMoverScript(&((SharedPlayer *)player)->hudMovers[2],g_playerAmmoThirdMoverScriptAlternate);
        ((SharedPlayer *)player)->specialChanged=0;
        ((SharedPlayer *)player)->hudMovers[2].handle=((SharedPlayer *)player)->ammo[2]; DBG_AMMO_PROBE(2, ((SharedPlayer *)player)->ammo[2]);
    }
    if(Playerai_GetSelectedAmmoIcon(player)!=-1) {
        if(((uintptr_t)(((SharedPlayer *)player)->hudMovers[0].active)) && ((SharedPlayer *)player)->hudMovers[0].state && ((SharedPlayer *)player)->selectedWeapon<18) {
#line 41
            x=((SharedPlayer *)player)->hudMovers[0].x*sx+((GameplayCamera *)view)->viewLeft;
            y=((SharedPlayer *)player)->hudMovers[0].y*sy+((GameplayCamera *)view)->viewTop+((GameplayCamera *)view)->viewHeight;
            x+=offset;
            OnScreen_DrawSpriteResource(3050,0,x-halfWidth,(y-sy*g_playerAmmoFirstIconYOffset),sx,sy,1, 0xffffffffu);
            x-=sx*g_playerAmmoFirstNumberXOffset;
            y-=sy*g_playerAmmoFirstNumberYOffset;
            OnScreen_DrawSpriteNumber(((SharedPlayer *)player)->ammo[0],x,y,sx*numberScale,sy,1,0,0, 0xffffffffu);
        }
        if(((uintptr_t)(((SharedPlayer *)player)->hudMovers[1].active)) && ((SharedPlayer *)player)->hudMovers[1].state && ((SharedPlayer *)player)->selectedWeapon<18) {
#line 50
            x=((SharedPlayer *)player)->hudMovers[1].x*sx+((GameplayCamera *)view)->viewLeft;
            y=((SharedPlayer *)player)->hudMovers[1].y*sy+((GameplayCamera *)view)->viewTop+((GameplayCamera *)view)->viewHeight;
            x+=offset;
            OnScreen_DrawSpriteResource(3051,0,x-halfWidth,(y-sy*g_playerAmmoSecondIconYOffset),sx,sy,1, 0xffffffffu);
            x-=sx*g_playerAmmoSecondNumberXOffset;
            y-=sy*g_playerAmmoSecondNumberYOffset;
            OnScreen_DrawSpriteNumber(((SharedPlayer *)player)->ammo[1],x,y,sx*numberScale,sy,1,0,0, 0xffffffffu);
        }
        if(((uintptr_t)(((SharedPlayer *)player)->hudMovers[2].active)) && ((SharedPlayer *)player)->hudMovers[2].state && ((SharedPlayer *)player)->selectedWeapon<18) {
#line 59
            x=((SharedPlayer *)player)->hudMovers[2].x*sx+((GameplayCamera *)view)->viewLeft;
            y=((SharedPlayer *)player)->hudMovers[2].y*sy+((GameplayCamera *)view)->viewTop+((GameplayCamera *)view)->viewHeight;
            x+=offset;
            OnScreen_DrawSpriteResource(3052,0,x-halfWidth,(y-sy*g_playerAmmoThirdIconYOffset),sx,sy,1, 0xffffffffu);
            x-=sx*g_playerAmmoThirdNumberXOffset;
            y-=sy*g_playerAmmoThirdNumberYOffset;
            OnScreen_DrawSpriteNumber(((SharedPlayer *)player)->ammo[2],x,y,sx*numberScale,sy,1,0,0, 0xffffffffu);
        }
    }
    HUD_ANCHOR_END();
}
