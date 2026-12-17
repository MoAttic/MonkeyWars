#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/PLAYERSETTINGS.H"
#include "TYPES.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "MENU/MISC/CMENUPROFILE_ADJUSTGAMESPEEDFACTOR.H"
#include "SYSTEM/DEFS.H"

/** Always returns 0. */
s32 CMenuProfile_GameSpeedReturnZero(void) {
    return 0;
}

/* Returns 1 if any of g_matchRoundCounters's elapsed, state or round fields is nonzero, otherwise 0. */




s32 CMenuProfile_HasDialogRoundProgress(void) {
    CGameStatus *s = &g_gameSettings.counters;
    s32 result;

    result = 0;
    if ((s->round != 0) || (s->elapsed != 0) || (s->state != 0)) {
        result = 1;
    }
    return result;
}

/* Clears menuContext->selectionPlayer's alternateDialogFlag flag and its characterKindView's characterKind, then forwards to Menu_OpenDialog. */

extern void Menu_OpenDialog(void *parent, void *list, int player, s32 controller, s32 dialogParameter);
extern s32 g_playerMenuDialogTable;







s32 CMenuProfile_OpenPrimaryPlayerDialog(void *unused0, PlayerDialogMenuContext *menuContext) {
    Obj1C *selectionPlayer;

#if __SIZEOF_POINTER__ > 4
    selectionPlayer = GUEST_GET(menuContext->selectionPlayer, Obj1C *);
#else
#line 47
    selectionPlayer = menuContext->selectionPlayer;
#endif
#line 48
    selectionPlayer->alternateDialogFlag = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(selectionPlayer->characterKindView, PlayerCharacterKindView *)->characterKind = 0;
#else
#line 49
    selectionPlayer->characterKindView->characterKind = 0;
#endif
#line 50
#if __SIZEOF_POINTER__ > 4
    Menu_OpenDialog((char *)&(GUEST_PTR(selectionPlayer->dialogParentBase, GameplayCamera *))->messageList, &g_playerMenuDialogTable, GUEST_WORD(int, selectionPlayer), selectionPlayer->dialogController, selectionPlayer->dialogParameter);
#else
#line 50
    Menu_OpenDialog((char *)&((GameplayCamera *)selectionPlayer->dialogParentBase)->messageList, &g_playerMenuDialogTable, GUEST_WORD(int, selectionPlayer), selectionPlayer->dialogController, selectionPlayer->dialogParameter);
#endif
#line 51
    return 1;
}

/* Sets menuContext->selectionPlayer's alternateDialogFlag flag and clears its characterKindView's characterKind, then forwards to Menu_OpenDialog. */








s32 CMenuProfile_OpenAlternatePlayerDialog(void *unused0, PlayerDialogMenuContext *menuContext) {
    Obj1C *selectionPlayer;

#if __SIZEOF_POINTER__ > 4
    selectionPlayer = GUEST_GET(menuContext->selectionPlayer, Obj1C *);
#else
#line 66
    selectionPlayer = menuContext->selectionPlayer;
#endif
#line 67
    selectionPlayer->alternateDialogFlag = 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(selectionPlayer->characterKindView, PlayerCharacterKindView *)->characterKind = 0;
#else
#line 68
    selectionPlayer->characterKindView->characterKind = 0;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    Menu_OpenDialog((char *)&(GUEST_PTR(selectionPlayer->dialogParentBase, GameplayCamera *))->messageList, &g_playerMenuDialogTable, GUEST_WORD(int, selectionPlayer), selectionPlayer->dialogController, selectionPlayer->dialogParameter);
#else
#line 69
    Menu_OpenDialog((char *)&((GameplayCamera *)selectionPlayer->dialogParentBase)->messageList, &g_playerMenuDialogTable, GUEST_WORD(int, selectionPlayer), selectionPlayer->dialogController, selectionPlayer->dialogParameter);
#endif
#line 70
    return 1;
}

/* Steps the selection g_profileGameSpeedSelection through Menu_AdjustValue (a second step when Control_IsRightPressed or
   Control_IsAButtonPressed_Character reports the object's controller busy), then sets g_gameSettingsSpeedFactor to the chosen entry of the
   float table k_gameSpeedSelectionOffsets plus the offset in g_profileGameSpeedPreview, clamped between g_profileGameSpeedWrapLimit and (2.0f). */








extern s32 Menu_AdjustValue(struct GameSpeedMenuValue *, s32, s32, s32, s32, s32);

extern unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile);

s32 CMenuProfile_AdjustGameSpeedFactor(void *menuItem, struct GameSpeedMenuValue *obj)
{
    f32 scale;

    g_profileGameSpeedSelection = Menu_AdjustValue(obj, g_profileGameSpeedSelection, 1, 0, 15, 0);
#if __SIZEOF_POINTER__ > 4
    if (Control_IsRightPressed(GUEST_PTR(obj->controllerIndex, struct ControllerProfile *)) != 0 || Control_IsAButtonPressed(GUEST_PTR(obj->controllerIndex, struct ControllerProfile *)) != 0) {
#else
#line 93
    if (Control_IsRightPressed(GUEST_PTR(obj->controllerIndex, struct ControllerProfile *)) != 0 || Control_IsAButtonPressed(GUEST_PTR(obj->controllerIndex, void *)) != 0) {
#endif
#line 94
        Menu_AdjustValue(obj, g_profileGameSpeedSelection, 1, 0, 15, 0);
    }
    scale = k_gameSpeedSelectionOffsets[g_profileGameSpeedSelection] + g_profileGameSpeedPreview.scale;
    if (!(scale < g_profileGameSpeedWrapLimit)) {
        if (!(scale > (2.0f))) {
            if (scale < g_profileGameSpeedWrapLimit) {
                scale = g_profileGameSpeedWrapLimit;
            }
        } else {
            scale = (2.0f);
        }
    } else {
        scale = g_profileGameSpeedWrapLimit;
    }
    g_gameSettings.speedFactor = scale;
    return 0;
}

#include "COMMON/SHARED_DEBUGFIELD.H"
#include "COMMON/SHARED_GAMESLOT.H"
extern f32 g_profileGameSpeedDefault;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileGameSpeedScaledLabel[], g_profileGameSpeedDefaultLabel[];
#else
#line 115
extern char *g_profileGameSpeedScaledLabel[], *g_profileGameSpeedDefaultLabel[];
#endif
extern char g_profileGameSpeedFormat[];
extern s32 Menu_CountLineChars(void *);

s32 CMenuProfile_UpdateGameSpeedLabel(Shared_DebugWidget *widget) {
    char *text;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    Shared_Game *game = &g_gameSettings;
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
    if (game->speedFactor == g_profileGameSpeedDefault) {
#else
    if (g_gameSettings.speedFactor == g_profileGameSpeedDefault) {
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(widget->text, g_profileGameSpeedDefaultLabel);
#else
#line 129
        widget->text = g_profileGameSpeedDefaultLabel;
#endif
#line 130
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(widget->text, g_profileGameSpeedScaledLabel);
#else
#line 131
        widget->text = g_profileGameSpeedScaledLabel;
#endif
#line 132
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        text = widget->text[game->language];
#else
#if __SIZEOF_POINTER__ > 4
        text = GUEST_GET(*GUEST_GET(widget->text, N64cGuestPtr *), char *);
#else
#line 135
        text = *widget->text;
#endif
#line 136
#endif
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(widget) - 3), g_profileGameSpeedFormat, g_profileGameSpeedSelection - 5);
    }
    return 0;
}
