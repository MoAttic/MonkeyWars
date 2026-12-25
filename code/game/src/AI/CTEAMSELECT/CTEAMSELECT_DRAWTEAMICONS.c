#include <math.h>
#include "MENU/TEAMMENU.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/CTEAMSELECT_DRAWTEAMICONS.H"
#include "TYPES.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "ONSCRN/ONSCRN.H"
#include "PORT/HUD_VIEW.H"
#include "PORT/SPLIT_TEXT_SCALE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/GAMEPLAY_CAMERA.H"



extern s32 g_hudReferenceViewportWidth;



 /* "Select Team" */



extern void Onscrn_DrawText(void *, s32, s32, s32, s32, s32, f32, f32);

void Cteamselect_DrawTeamIcons(struct TeamMenu *menu, TeamMenuIconView *items, s32 count, SharedPlayer *player) {
    s32 width;
    s32 height;
    f32 fade;
    s32 level;
    f32 scaleX;
    f32 scaleY;
    f32 x;
    f32 y;
    f32 alpha;
    s32 red;
    s32 green;
    s32 blue;
    GameplayCamera *view;
    GameplayCamera *titleView;
    TeamMenuIconView *item;

    titleView = ((GameplayCamera *)(player->view));
#line 44
    level = g_gameSettings.hudFade + 64;
    fade = menu->open * (level < 256 ? (f32)level : 255.0f);
    item = items;
    while (--count != -1) {
        view = ((GameplayCamera *)(player->view));
#line 49
        const HudCounterView area = Hud_ViewOf(view);
        alpha = item->width;
        if (item->icon != 0) {
            OnScreen_GetImageDimensions(item->icon, 0, &width, &height);
            if (menu->cursor == item->slot) {
                red = (s32)(cosf(menu->spin) * 63.0f + 192.0f);
                alpha = 1.0f;
                green = red;
                blue = red;
            } else {
                red = 150;
                green = red;
                blue = red;
                alpha *= 0.75f;
            }
            const u32 tint = ((u32)(u8)red << 24U) | ((u32)(u8)green << 16U) |
                             ((u32)(u8)blue << 8U) | (u32)(u8)(s32)(alpha * fade);
            const HudSpritePlace place = Hud_CentredSprite(&area, 320.0f, 240.0f, item->position.x, item->position.y,
                                                           (f32)width, (f32)height, item->height);
            OnScreen_DrawSpriteResource(item->icon, 0, place.x, place.y, place.scaleX, place.scaleY, 1, tint);
        }
        item++;
    }
    scaleY = titleView->viewHeight / (f32)g_hudReferenceViewportHeight;
    scaleX = titleView->viewWidth / (f32)g_hudReferenceViewportWidth;
    scaleX = scaleY = SplitText_Uniform(scaleX, scaleY);
    OnScreen_SetupTextRendering();
    OnScreen_SetTextScale(0.6f, 0.6f);
    OnScreen_SetTextColors(0xFF, 0xFF, 0xFF, 200, 200, 200);
    x = titleView->viewLeft + titleView->viewWidth * 0.5f;
    y = titleView->viewTop + titleView->viewHeight * 0.5f;
    Onscrn_DrawText(s_selectTeamText, (s32)x, (s32)y, 200, 1, 1, scaleX, scaleY);
}

/* Returns the cardinal team-menu slot, or -1 inside the deadzone/diagonals. */
s32 Cteamselect_GetFourWayStickSlot(void *object) {
    SharedPlayer *player = object;
    ControllerProfile *input = player->controller;
#line 89
    const s8 x = input->previousStickX;
    const s8 y = input->previousStickY;
    if (x*x + y*y < 3600) return -1;
    const s32 across = x < 0 ? -x : x;
    const s32 up = y < 0 ? -y : y;
    if ((across > up ? across - up : up - across) < 46 && x != 0 && y != 0) return -1;
    if (across > up) return x > 0 ? 1 : 3;
    return y > 0 ? 0 : 2;
}
