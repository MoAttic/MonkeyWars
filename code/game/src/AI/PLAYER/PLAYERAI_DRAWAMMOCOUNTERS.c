#include "TYPES.H"
#if RAGE_NATIVE_SETTINGS
#include "PORT/SPLIT_TEXT_SCALE.H"
#endif
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/TRIPLE.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#if RAGE_NATIVE_SETTINGS
#include "COMMON/GAME_SESSION.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "PORT/HUD_ANCHOR.H"
#include "../debug/n64c_probe.h"
#else
#define N64C_AMMO_PROBE(slot, count) ((void)0)
#line 7 /* Preserve the original OFF debug locations. */
#endif

void Playerai_DrawAmmoCounters(PowerHudPlayer *player, Shared_HudView *view) {
    f32 sx,sy,numberScale,offset,halfWidth,x,y;
#if RAGE_NATIVE_SETTINGS
    /* The counters are placed from the view's left edge (player->a.x * sx + view->x). */
    HUD_ANCHOR_BEGIN(HUD_ANCHOR_LEFT);
#else
#line 10
#endif
    sx=view->width/(f32)g_hudReferenceViewportWidth;
    sy=view->height/(f32)g_hudReferenceViewportHeight;
#if RAGE_NATIVE_SETTINGS
    sx=sy=SplitText_Uniform(sx,sy);
#endif
    if (Frontend_GetScreenMode()==0) {
        numberScale=g_playerAmmoNumberScaleStandard;
        offset=g_playerAmmoNumberOffsetStandard;
    } else {
        numberScale=g_playerAmmoNumberScaleAlternate;
        offset=g_playerAmmoNumberOffsetAlternate;
    }
    halfWidth=sx*g_playerAmmoIconHalfWidth;
    if(player->first!=player->a.last || player->refreshA) {
        if(Frontend_GetScreenMode()==0) OnScreen_StartMoverScript(&player->a,g_playerAmmoFirstMoverScript);
        else OnScreen_StartMoverScript(&player->a,g_playerAmmoFirstMoverScript+12);
        player->refreshA=0;
        player->a.last=player->first; N64C_AMMO_PROBE(0, player->first);
    }
    if(player->second!=player->b.last || player->refreshB) {
        if(Frontend_GetScreenMode()==0) OnScreen_StartMoverScript(&player->b,g_playerAmmoSecondMoverScript-12);
        else OnScreen_StartMoverScript(&player->b,g_playerAmmoSecondMoverScript);
        player->refreshB=0;
        player->b.last=player->second; N64C_AMMO_PROBE(1, player->second);
    }
    if(player->third!=player->c.last || player->refreshC) {
        if(Frontend_GetScreenMode()==0) OnScreen_StartMoverScript(&player->c,g_playerAmmoThirdMoverScriptStandard);
        else OnScreen_StartMoverScript(&player->c,g_playerAmmoThirdMoverScriptAlternate);
        player->refreshC=0;
        player->c.last=player->third; N64C_AMMO_PROBE(2, player->third);
    }
    if(Playerai_GetSelectedAmmoIcon(player)!=-1) {
#if __SIZEOF_POINTER__ > 4
        if(GUEST_GET_WORD(player->a.object) && player->a.state && player->weapon<18) {
#else
#line 40
        if(player->a.object && player->a.state && player->weapon<18) {
#endif
#line 41
            x=player->a.x*sx+view->x;
            y=player->a.y*sy+view->y+view->height;
            x+=offset;
            OnScreen_DrawSpriteResource(3050,0,(s16)(x-halfWidth),(s16)(y-sy*g_playerAmmoFirstIconYOffset),sx,sy,1);
            x-=sx*g_playerAmmoFirstNumberXOffset;
            y-=sy*g_playerAmmoFirstNumberYOffset;
            OnScreen_DrawSpriteNumber(player->first,x,y,sx*numberScale,sy,1,0,0);
        }
#if __SIZEOF_POINTER__ > 4
        if(GUEST_GET_WORD(player->b.object) && player->b.state && player->weapon<18) {
#else
#line 49
        if(player->b.object && player->b.state && player->weapon<18) {
#endif
#line 50
            x=player->b.x*sx+view->x;
            y=player->b.y*sy+view->y+view->height;
            x+=offset;
            OnScreen_DrawSpriteResource(3051,0,(s16)(x-halfWidth),(s16)(y-sy*g_playerAmmoSecondIconYOffset),sx,sy,1);
            x-=sx*g_playerAmmoSecondNumberXOffset;
            y-=sy*g_playerAmmoSecondNumberYOffset;
            OnScreen_DrawSpriteNumber(player->second,x,y,sx*numberScale,sy,1,0,0);
        }
#if __SIZEOF_POINTER__ > 4
        if(GUEST_GET_WORD(player->c.object) && player->c.state && player->weapon<18) {
#else
#line 58
        if(player->c.object && player->c.state && player->weapon<18) {
#endif
#line 59
            x=player->c.x*sx+view->x;
            y=player->c.y*sy+view->y+view->height;
            x+=offset;
            OnScreen_DrawSpriteResource(3052,0,(s16)(x-halfWidth),(s16)(y-sy*g_playerAmmoThirdIconYOffset),sx,sy,1);
            x-=sx*g_playerAmmoThirdNumberXOffset;
            y-=sy*g_playerAmmoThirdNumberYOffset;
            OnScreen_DrawSpriteNumber(player->third,x,y,sx*numberScale,sy,1,0,0);
        }
    }
#if RAGE_NATIVE_SETTINGS
    HUD_ANCHOR_END();
#else
#line 67
#endif
}
