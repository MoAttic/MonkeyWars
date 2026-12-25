#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/PLAYERSETTINGS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "TYPES.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "PORT/GAME_FAIL.H"

#if !(defined(VERSION_DE))
/* Handles the team option of a menu: unless Control_IsAButtonPressed_Character reports the confirm input, it steps the owner's team byte at 0x80 through Menu_StepValue between 1 and 18, applies it with Player_StartPlayerAnimation_CmenuprofileUpdateplayeranimationchoice and redraws it with Menu_SelectPreviewModel, returning zero; on confirm it applies the team, plays the sound g_profilePlayerAnimationChoices gives for the player's slot at 0x5E0 and shows the resource g_characterPreviewMenuRomResource_CmenuprofileUpdateplayeranimationchoice through Menu_AllocateMenu, returning one. */







extern unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile);
extern int Menu_StepValue(MenuBuildState *, s32, s32, s32, s32, s32);
extern void Player_StartPlayerAnimation(SharedPlayer *, s32);
extern void Menu_SelectPreviewModel(void *, s32, s32);
extern void Menu_AllocateMenu(void *, MenuBuildState *, char *);

s32 CMenuProfile_UpdatePlayerAnimationChoice(void *previewWidget, MenuBuildState *menu, void *menuContext) {
    SharedPlayer *player = menu->selectionPlayer;
    if (player == nullptr || player->record == nullptr) {
        return 0;
    }
    Shared_PlayerSettingsRecord *settings = player->record;

    /* The character indexes the model and sound tables, which end at 18. */
    if (settings->character < 0 || settings->character > 18) {
        settings->character = 0;
    }

    if (Control_IsAButtonPressed(menu->input) != 0) {
#line 27
        Player_StartPlayerAnimation(player, settings->character);
        const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};
        const uint32_t cue = (uint32_t)g_profilePlayerAnimationChoices[player->slot].mode;
        if (S_EventPlay(cue, &source, nullptr) != MOTECH_OK) {
            G_Fatal("CMenuProfile_UpdatePlayerAnimationChoice: cue %u failed", cue);
        }
        Menu_AllocateMenu(menuContext, menu, g_characterPreviewMenuRomResource);
        return 1;
    }
    settings->character = (s8)Menu_StepValue(menu, settings->character, 1, 0, 18, 1);
    Player_StartPlayerAnimation(player, settings->character);
    Menu_SelectPreviewModel(previewWidget, 11, settings->character);
    return 0;
}
#endif
