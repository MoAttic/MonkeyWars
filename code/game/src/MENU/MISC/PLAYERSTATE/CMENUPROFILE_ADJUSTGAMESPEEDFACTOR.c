#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include <stdint.h>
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

/* Clears the characterKind of menuContext->selectionPlayer's record, then forwards to Menu_OpenDialog. */

extern void Menu_OpenDialog(void *parent, void *list, intptr_t player, intptr_t controller, intptr_t dialogParameter);
extern s32 g_playerMenuDialogTable;







s32 CMenuProfile_OpenPrimaryPlayerDialog(void *unused0, PlayerDialogMenuContext *menuContext) {
    SharedPlayer *selectionPlayer;

    selectionPlayer = ((SharedPlayer *)(menuContext->selectionPlayer));
#line 48
    ((Shared_PlayerSettingsRecord *)(selectionPlayer->record))->character = 0;
#line 50
    Menu_OpenDialog((char *)&(((GameplayCamera *)(selectionPlayer->view)))->messageList, &g_playerMenuDialogTable, ((intptr_t)(selectionPlayer)), selectionPlayer->controller, selectionPlayer->playerIndex);
#line 51
    return 1;
}

/* Clears the characterKind of menuContext->selectionPlayer's record, then forwards to Menu_OpenDialog. */








s32 CMenuProfile_OpenAlternatePlayerDialog(void *unused0, PlayerDialogMenuContext *menuContext) {
    SharedPlayer *selectionPlayer;

    selectionPlayer = ((SharedPlayer *)(menuContext->selectionPlayer));
#line 67
    ((Shared_PlayerSettingsRecord *)(selectionPlayer->record))->character = 0;
#line 69
    Menu_OpenDialog((char *)&(((GameplayCamera *)(selectionPlayer->view)))->messageList, &g_playerMenuDialogTable, ((intptr_t)(selectionPlayer)), selectionPlayer->controller, selectionPlayer->playerIndex);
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
    if (Control_IsRightPressed(((struct ControllerProfile *)(obj->input))) != 0 || Control_IsAButtonPressed(((struct ControllerProfile *)(obj->input))) != 0) {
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
extern void *g_profileGameSpeedScaledLabel[], *g_profileGameSpeedDefaultLabel[];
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
        ((widget->text) = (g_profileGameSpeedDefaultLabel));
#line 130
    } else {
        ((widget->text) = (g_profileGameSpeedScaledLabel));
#line 132
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        text = widget->text[game->language];
#else
        text = ((char *)(*((void **)(widget->text))));
#line 136
#endif
        Defs_FormatIntegerValue(text + (Menu_CountLineChars(widget) - 3), g_profileGameSpeedFormat, g_profileGameSpeedSelection - 5);
    }
    return 0;
}
