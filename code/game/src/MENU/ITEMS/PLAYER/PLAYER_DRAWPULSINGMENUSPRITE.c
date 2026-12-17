#include "COMMON/ACTORRECAT260.H"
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
#if RAGE_NATIVE_SETTINGS
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#endif
extern CMenuFontInfo g_menuFontStyles[];
extern void *Menu_GetListContext(s8 *);
extern f32 g_menuTextFontHeightPadding;
extern f32 g_menuTextFontHeightScale;
extern s32 g_screenImageResourcesEnabled;
extern s32 Scene_StartWorldEffect(void *world, s32 id, s32 flags, s32 extra);
extern void Cache_MarkResourceInUse(s32 unused0, void *resource);
extern void Cache_UnlockResource(void *cacheContext, void *resource);
extern const char *n64c_frontend_any_button_prompt(void);
/* Menu_DrawStyledMenuText draws an entry of style flag 0x400 in menu font style 5, and the selected entry 1.25 times as
   bright as its style's colours. */
enum { RESPAWN_PROMPT_STYLE = 5 };
#define RESPAWN_PROMPT_COLOR_SCALE 1.25f
#endif

extern void Player_PlacePlayerForRound(void *player);
/* Forwards menuState's word at 0x1C to Player_PlacePlayerForRound and always reports success. */



/* Pulses the caption intensity on a 512-step triangle wave and redraws the caption sprite centred on the entry, dropped one full line or a short line when the wide-layout flag is clear. */



/* When team sync is enabled, copies a player's team flag from its actor (byte 0x8F of the record at
   0x5D8) into g_matchRoundCounters if it is 1; then resumes the script g_gameSession through Match_ResetMatchControllerState in mode
   1 or else clears the actor's word at 0x5D0; returns 1. Matched through a local pointer to
   g_matchRoundCounters and the team byte held in a local. */










#include "COMMON/GAME_SESSION.H"

extern void Match_ResetMatchControllerState(char *);

/* Advances the actor inactivity timer and reports pending menu state. */
s32 Playerai_IsPlayerInactive(void *);

 /* extern */


/* Points a field's text at g_fragTagOnLabelText when the option g_resultExitPending is set and at g_fragTagOffLabelText otherwise, and returns
   zero: the label an option menu shows for that option. */





/* Sets the byte at offset 0x8E of the object reached through offset 0x1C of the second argument
   and then offset 0x5D8, and returns one. */






s32 Player_SetNestedItemFlag(void *unused, struct NestedPlayerMenuFlagContext *root) {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(root->middle, struct Middle *)->leaf, struct Leaf *)->flag = 1;
#else
#line 61
    root->middle->leaf->flag = 1;
#endif
#line 62
    return 1;
}

s32 Player_RespawnItemPlayer(void *unused0, PlayerRespawnMenuContext *menuState) {
#if __SIZEOF_POINTER__ > 4
    Player_PlacePlayerForRound(GUEST_GET(menuState->actor, void *));
#else
#line 66
    Player_PlacePlayerForRound(menuState->actor);
#endif
#line 67
    return 1;
}

void Player_DrawPulsingMenuSprite(PulsingMenuSpriteView *spriteState, CItemInfo *caption, s32 unusedEventKind, MenuStyle *menuStyle) {
    s32 phase;
    s32 amount;
#if !RAGE_NATIVE_SETTINGS
    s32 drop;
    s16 x, y;
    f32 scale;
    f32 sx;
#endif
    phase = spriteState->pulsePhase = (spriteState->pulsePhase + 20) % 512;
    if (phase >= 256) {
        amount = (s32) ((f32) (512 - phase) * menuStyle->alpha * menuStyle->fade);
    } else {
        amount = (s32) ((f32) phase * menuStyle->alpha * menuStyle->fade);
    }
    Onscrn_SetupSpriteMode(amount);
#if RAGE_NATIVE_SETTINGS
    {
        /* Every pulsing menu sprite is the killed by screen's respawn prompt (the respawn entries of the object data
           are its only users): the port draws it as words that take any button, in the menu's language
           (n64c_frontend_any_button_prompt), centred in the viewport of its player so it clears the HUD icons in 4:3
           as well as 16:9. The words take the style and the brightness Menu_DrawStyledMenuText gives the screen's
           selected entry of style flag 0x400, the style of the FRAGGED BY caption above them. The sprite resource is
           still pinned so the cache state stays the same as the sprite draw it replaces. */
        u8 *prompt = (u8 *)n64c_frontend_any_button_prompt();
        s32 styleIndex = RESPAWN_PROMPT_STYLE;
        CMenuFontInfo *fontInfo;
        s16 centerX, textTop;
        f32 colorScale = RESPAWN_PROMPT_COLOR_SCALE;
        s32 red, green, blue, shadowRed, shadowGreen, shadowBlue;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        styleIndex += g_languageIndex * 9;
#endif
        fontInfo = &g_menuFontStyles[styleIndex];
        if (g_screenImageResourcesEnabled != 0) {
            s32 resourceHandle = Scene_StartWorldEffect(&g_world, spriteState->spriteResource, 0, 1);
            if (resourceHandle != 0) {
#if __SIZEOF_POINTER__ > 4
                void *resource = GUEST_PTR(resourceHandle, void *);
#else
                void *resource = (void *)resourceHandle;
#endif
                Cache_MarkResourceInUse(0, resource);
                Cache_UnlockResource(0, resource);
            }
        }
        {
            /* The viewport of the player this menu belongs to: the camera behind the list context of the entry. */
            TextBoundsText *entry = (TextBoundsText *)spriteState;
#if __SIZEOF_POINTER__ > 4
            TextBoundsData *view = (TextBoundsData *)Menu_GetListContext(
                GUEST_GET(GUEST_GET(entry->descriptor, struct TextBoundsDescriptor *)->listContextKey, s8 *));
#else
            TextBoundsData *view = (TextBoundsData *)Menu_GetListContext(entry->descriptor->listContextKey);
#endif
            f32 textHeight = Player_MeasureRespawnPromptHeight(fontInfo->kind, ((TextBoundsFont *)fontInfo)->height,
                                                               g_menuTextFontHeightPadding, g_menuTextFontHeightScale,
                                                               g_hudReferenceViewportHeight);
            Player_GetRespawnPromptAnchor(caption, view->y, view->height, (f32)menuStyle->y, textHeight, &centerX,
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
        OnScreen_SetTextColors(red > 255 ? 255 : red, green > 255 ? 255 : green, blue > 255 ? 255 : blue,
                               shadowRed > 255 ? 255 : shadowRed, shadowGreen > 255 ? 255 : shadowGreen,
                               shadowBlue > 255 ? 255 : shadowBlue);
        g_tutorialStatusBars.shadowX = (s32)fontInfo->shadowOffset;
        g_tutorialStatusBars.shadowY = (s32)fontInfo->shadowOffset;
        OnScreen_SetTextScale(fontInfo->scaleX * (f32)g_hudReferenceViewportWidth * HUD_PER_REF_W,
                              fontInfo->scaleY * (f32)g_hudReferenceViewportHeight * HUD_PER_REF_H);
        Onscrn_DrawText(prompt, centerX, textTop, Player_RespawnPromptAlpha(amount), 1,
                        (s32)fontInfo->shadowOffset, 1.0f, 1.0f);
    }
#else
    drop = 80;
    if (g_frontendCurrentVideoModeIndex == 0) {
        drop = 45;
    }
    sx = caption->m_ScaleX;
    scale = k_playerMenuSpriteScaleConstants[1];
    Player_GetPulsingMenuSpritePosition(caption, drop, &x, &y);
    OnScreen_DrawSpriteResource(spriteState->spriteResource, 0, x, y, sx * scale, caption->m_ScaleY * scale, 1);
#endif
}

int Player_ResumePlayerFromMenu(int unused, PlayerMenuResumeContext *player) {
    CGameStatus *sync = &g_gameSettings.counters;
    int team;

    if (sync->m_bFragTagOn != 0) {
#if __SIZEOF_POINTER__ > 4
        team = GUEST_GET(GUEST_GET(player->actor, struct PlayerMenuResumeActor *)->info, FragTagProfileFlagView *)->fragTagEnabled;
#else
#line 99
        team = player->actor->info->fragTagEnabled;
#endif
#line 100
        if (team == 1) {
            sync->m_FragTagMode = team;
        }
    }
    if (g_sessionOptionResetMode == 1) {
        Match_ResetMatchControllerState(&g_gameSession);
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(player->actor, struct PlayerMenuResumeActor *)->waiting = 0;
#else
#line 107
        player->actor->waiting = 0;
#endif
#line 108
    }
    return 1;
}

s32 Player_UpdatePlayerRespawnDelay(PlayerRespawnMenuContext *menuState) {
    CGameStatus *state;
    s32 respawnFrames;
    s32 roundFinished;
    PlayerRespawnMenuActor *player;
#if __SIZEOF_POINTER__ > 4
    player = GUEST_GET(menuState->actor, PlayerRespawnMenuActor *);
#else
#line 117
    player = menuState->actor;
#endif
#line 118
    if ((player->computerControlled == 0) && (Playerai_IsPlayerInactive(player) != 0)) {
        respawnFrames = player->respawnDelayFrames + 1;
        player->respawnDelayFrames = respawnFrames;
        if (respawnFrames >= 76) {
#if __SIZEOF_POINTER__ > 4
            Player_PlacePlayerForRound(GUEST_GET(menuState->actor, void *));
#else
#line 122
            Player_PlacePlayerForRound(menuState->actor);
#endif
#line 123
            return 1;
        }
    }
#if RAGE_NATIVE_SETTINGS
    {
        /* The callback gets the PakMenu: input at 0x20 is the owning player's controller profile, state at 0x28 is 2
           once the panel is open. Any pad button, not only A, respawns that player. */
        struct RespawnMenuInputView {
            char pad0[0x20];
#if __SIZEOF_POINTER__ > 4
            N64cGuestPtr input;
#else
            struct ControllerProfile *input;
#endif
            char pad24[4];
            s16 state;
        } *view = (struct RespawnMenuInputView *)menuState;
#if __SIZEOF_POINTER__ > 4
        struct ControllerProfile *profile = GUEST_GET(view->input, struct ControllerProfile *);
#else
        struct ControllerProfile *profile = view->input;
#endif
        if (view->state == 2 && profile != 0 && player->computerControlled == 0 &&
            Player_IsAnyButtonPressed(profile->pressedButtons)) {
#if __SIZEOF_POINTER__ > 4
            Player_PlacePlayerForRound(GUEST_GET(menuState->actor, void *));
#else
            Player_PlacePlayerForRound(menuState->actor);
#endif
            return 1;
        }
    }
#endif
    roundFinished = 0;
    state = &g_gameSettings.counters;
    if (state->round || state->elapsed || state->state) roundFinished = 1;
    return roundFinished;
}

s32 Player_SelectFragTagLabel(struct PakActionLabelView *field) {
    if (g_gameSettings.counters.m_bFragTagOn != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_fragTagOnLabelText);
#else
#line 134
        field->text = g_fragTagOnLabelText;
#endif
#line 135
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(field->text, g_fragTagOffLabelText);
#else
#line 136
        field->text = g_fragTagOffLabelText;
#endif
#line 137
    }
    return 0;
}
