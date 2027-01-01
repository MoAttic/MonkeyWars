#include "COMMON/LEVEL_ACTOR.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/ACTORRECAT260.H"
#include "PORT/HUMAN_SEAT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "stddef.h"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/MENU_ITEM_METRICS.H"
#include "MENU/OPTION_AND_TEXT_LAYER_VIEWS.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
extern TextBoundsFont g_menuFontStyles[];
extern void *Menu_GetListContext(s8 *);
extern f32 g_menuTextFontHeightPadding;
extern f32 g_menuTextFontHeightScale;
extern s32 g_screenImageResourcesEnabled;
extern void *Scene_StartWorldEffect(void *world, s32 id, s32 flags, s32 extra);
extern void Cache_MarkResourceInUse(s32 unused0, void *resource);
extern void Cache_UnlockResource(void *cacheContext, void *resource);
/** The respawn prompt words. */
static char s_respawn_prompt[] = "PRESS ANY BUTTON";
/* Menu_DrawStyledMenuText draws an entry of style flag 0x400 in menu font style 5, and the selected entry 1.25 times as
   bright as its style's colours. */
enum { RESPAWN_PROMPT_STYLE = 5 };
#define RESPAWN_PROMPT_COLOR_SCALE 1.25f

extern void Player_PlacePlayerForRound(void *player);
/* Forwards menuState's word at 0x1C to Player_PlacePlayerForRound and always reports success. */



/* Pulses the caption intensity on a 512-step triangle wave and redraws the caption sprite centred on the entry, dropped one full line or a short line when the wide-layout flag is clear. */



/* Has the next monkey chosen when the player is the monkey of Frag Tag; then resumes the script g_gameSession through Match_ResetMatchControllerState in mode
   1 or else clears the actor's word at 0x5D0; returns 1. */










#include "COMMON/GAME_SESSION.H"
#include "COMMON/GAMEPLAY_CAMERA.H"

extern void Match_ResetMatchControllerState(char *);

/* Advances the actor inactivity timer and reports pending menu state. */
#include "PORT/NET_SEAM.H"
#include "COMMON/FIXED_STEP.H"
s32 Playerai_IsPlayerInactive(void *);

 /* extern */


/* Points a field's text at g_fragTagOnLabelText when Frag Tag runs and at g_fragTagOffLabelText otherwise, and returns
   zero: the label an option menu shows for that option. */





/* Sets the byte at offset 0x8E of the object reached through offset 0x1C of the second argument
   and then offset 0x5D8, and returns one. */






s32 Player_SetNestedItemFlag(void *unused, MenuBuildState *menu) {
    (void)unused;
    ((Shared_PlayerSettingsRecord *)(menu->selectionPlayer->record))->roundEnded = 1;
    return 1;
}

s32 Player_RespawnItemPlayer(MenuBuildEntry *unusedEntry, MenuBuildState *menu, MessageList *unusedList) {
    (void)unusedEntry;
    (void)unusedList;
    if (menu->selectionPlayer != 0) {
        Player_PlacePlayerForRound(menu->selectionPlayer);
    }
    return 1;
}

void Player_DrawPulsingMenuSprite(MenuBuildEntry *spriteState, CItemInfo *caption, CItemInfo *unusedBounds, MenuBuildState *menuStyle) {
    s32 phase;
    s32 amount;
    (void)unusedBounds;
    /* The pulse moves on by authored frames. */
    phase = spriteState->selection = (spriteState->selection + (Game_AuthoredFrameDue() ? 20 : 0)) % 512;
    if (phase >= 256) {
        amount = (s32) ((f32) (512 - phase) * menuStyle->openA * menuStyle->openB);
    } else {
        amount = (s32) ((f32) phase * menuStyle->openA * menuStyle->openB);
    }
    {
        /* Every pulsing menu sprite is the killed by screen's respawn prompt (the respawn entries of the object data
           are its only users): the port draws it as words that take any button, in the menu's language
           (frontend_any_button_prompt), centred in the viewport of its player so it clears the HUD icons in 4:3
           as well as 16:9. The words take the style and the brightness Menu_DrawStyledMenuText gives the screen's
           selected entry of style flag 0x400, the style of the FRAGGED BY caption above them. The sprite resource is
           still pinned so the cache state stays the same as the sprite draw it replaces. */
        u8 *prompt = (u8 *)s_respawn_prompt;
        s32 styleIndex = RESPAWN_PROMPT_STYLE;
        TextBoundsFont *fontInfo;
        s16 centerX, textTop;
        f32 colorScale = RESPAWN_PROMPT_COLOR_SCALE;
        s32 red, green, blue, shadowRed, shadowGreen, shadowBlue;
        fontInfo = &g_menuFontStyles[styleIndex];
        if (g_screenImageResourcesEnabled != 0) {
            void *resourceHandle = Scene_StartWorldEffect(&g_world, (s32)spriteState->resource, 0, 1);
            if (resourceHandle != 0) {
                void *resource = ((void *)(resourceHandle));
                Cache_MarkResourceInUse(0, resource);
                Cache_UnlockResource(0, resource);
            }
        }
        {
            /* The viewport of the player this menu belongs to: the camera behind the list context of the entry. */
            GameplayCamera *view = (GameplayCamera *)Menu_GetListContext(
                (s8 *)(((MenuBuildState *)(spriteState->menu))->owner));
            f32 textHeight = Player_MeasureRespawnPromptHeight(fontInfo->kind, fontInfo->height,
                                                               g_menuTextFontHeightPadding, g_menuTextFontHeightScale,
                                                               g_hudReferenceViewportHeight);
            Player_GetRespawnPromptAnchor(caption, view->viewTop, view->viewHeight, (f32)menuStyle->y, textHeight, &centerX,
                                          &textTop);
        }
        red = (s32)((f32)fontInfo->color0 * colorScale);
        green = (s32)((f32)fontInfo->color1 * colorScale);
        blue = (s32)((f32)fontInfo->color2 * colorScale);
        shadowRed = (s32)((f32)fontInfo->color3 * colorScale);
        shadowGreen = (s32)((f32)fontInfo->color4 * colorScale);
        shadowBlue = (s32)((f32)fontInfo->color5 * colorScale);
        OnScreen_SetupTextRendering();
        switch (fontInfo->kind) {
        case 1:
            OnScreen_LoadTextTileModeOne();
            break;
        case 2:
            OnScreen_LoadTextTileModeTwo();
            break;
        default:
            break;
        }
        g_multiplayerItemRenderState = fontInfo->kind;
        if (red > 255) red = 255;
        if (green > 255) green = 255;
        if (blue > 255) blue = 255;
        if (shadowRed > 255) shadowRed = 255;
        if (shadowGreen > 255) shadowGreen = 255;
        if (shadowBlue > 255) shadowBlue = 255;
        OnScreen_SetTextColors(red, green, blue, shadowRed, shadowGreen, shadowBlue);
        OnScreen_SetTextScale(fontInfo->scaleX * (f32)g_hudReferenceViewportWidth * HUD_PER_REF_W,
                              fontInfo->scaleY * (f32)g_hudReferenceViewportHeight * HUD_PER_REF_H);
        Onscrn_DrawText(prompt, centerX, textTop, Player_RespawnPromptAlpha(amount), 1,
                        (s32)fontInfo->shadow, 1.0f, 1.0f);
    }
}

int Player_ResumePlayerFromMenu(int unused, MenuBuildState *menu) {
    (void)unused;
    CGameStatus *sync = &g_gameSettings.counters;
    SharedPlayer *player = menu->selectionPlayer;

    if (G_IsMonkey(player->record)) {
        sync->m_FragTagMode = 1;
    }
    if (g_sessionOptionResetMode == 1) {
        Match_ResetMatchControllerState((char *)&g_gameSession);
    } else {
        player->controlKind = 0;
    }
    return 1;
}

static bool round_over(const CGameStatus *state) {
    return state->round || state->elapsed || state->state;
}

/* True once a human has pressed a button on the open death dialog. */
static bool pressed_to_respawn(const MenuBuildState *menu, SharedPlayer *player) {
    const struct ControllerProfile *profile = (const struct ControllerProfile *)(menu->input);

    if (player == 0 || menu->state != 2 || profile == 0) {
        return false;
    }
    return Player_IsHumanSeat(player) && Player_IsAnyButtonPressed(profile->pressedButtons);
}

/* Counts the wait of an idle human, told in authored frames though the dialog runs on every tick. Returns true once it
   is over. */
static bool idle_wait_over(SharedPlayer *player) {
    if (player == 0 || !Player_IsHumanSeat(player) || Playerai_IsPlayerInactive(player) == 0) {
        return false;
    }
    const s32 respawnFrames = player->lapTimer + (Game_AuthoredFrameDue() ? 1 : 0);
    player->lapTimer = respawnFrames;
    return respawnFrames >= 76;
}

/* True once a watched bot is back in the match. Its own timer brings it back, and the dialog over its view only has to close. */
static bool bot_is_back(const SharedPlayer *player) {
    return player != 0 && !Player_IsHumanSeat(player) && player->health != 0;
}

s32 Player_UpdatePlayerRespawnDelay(MenuBuildState *menu, MessageList *unusedList) {
    (void)unusedList;
    SharedPlayer *player = menu->selectionPlayer;
    if (Net_SeamShadow()) {
        /* The host brings the fighter back, and the dialog closes when it has. */
        return player == 0 || player->health != 0 || round_over(&g_gameSettings.counters);
    }
    if (idle_wait_over(player) || pressed_to_respawn(menu, player)) {
        Player_PlacePlayerForRound(player);
        return 1;
    }
    return bot_is_back(player) || round_over(&g_gameSettings.counters);
}

