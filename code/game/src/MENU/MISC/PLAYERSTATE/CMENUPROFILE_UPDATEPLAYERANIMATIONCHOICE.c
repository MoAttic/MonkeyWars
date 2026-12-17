#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/PLAYERSETTINGS.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

#if !(defined(VERSION_DE))
/* Handles the team option of a menu: unless Control_IsAButtonPressed_Character reports the confirm input, it steps the owner's team byte at 0x80 through Menu_StepValue between 1 and 18, applies it with Player_StartPlayerAnimation_CmenuprofileUpdateplayeranimationchoice and redraws it with Menu_SelectPreviewModel, returning zero; on confirm it applies the team, plays the sound g_profilePlayerAnimationChoices gives for the player's slot at 0x5E0 and shows the resource g_characterPreviewMenuRomResource_CmenuprofileUpdateplayeranimationchoice through Menu_AllocateMenu, returning one. */







extern unsigned int Control_IsAButtonPressed(struct ControllerProfile *profile);
extern int Menu_StepValue(MenuCMenuProfileUpdatePlayerAnimationChoice *, s32, s32, s32, s32, s32);
extern void Player_StartPlayerAnimation(SharedPlayer *, s32);
extern void Menu_SelectPreviewModel(void *, s32, s32);
extern void Menu_AllocateMenu(void *, MenuCMenuProfileUpdatePlayerAnimationChoice *, char *);

s32 CMenuProfile_UpdatePlayerAnimationChoice(void *previewWidget, MenuCMenuProfileUpdatePlayerAnimationChoice *menu, void *menuContext) {
#if __SIZEOF_POINTER__ > 4
    SharedPlayer *player = GUEST_GET(menu->player, SharedPlayer *);
#else
#line 23
    SharedPlayer *player = menu->player;
#endif
#line 24
#if __SIZEOF_POINTER__ > 4
    PlayerCharacterKindView *settings = GUEST_GET(player->views5D8.view5D8_7.settings, PlayerCharacterKindView *);
#else
#line 24
    PlayerCharacterKindView *settings = player->views5D8.view5D8_7.settings;
#endif
#line 25

#if __SIZEOF_POINTER__ > 4
    if (Control_IsAButtonPressed(GUEST_PTR(menu->input, struct ControllerProfile *)) != 0) {
#else
#line 26
    if (Control_IsAButtonPressed(GUEST_PTR(menu->input, void *)) != 0) {
#endif
#line 27
        Player_StartPlayerAnimation(player, settings->characterKind);
        SoundElement_PlayFlatSound(g_profilePlayerAnimationChoices[player->views5DC.view5E0_10.slot].mode);
        Menu_AllocateMenu(menuContext, menu, g_characterPreviewMenuRomResource);
        return 1;
    }
    settings->characterKind = Menu_StepValue(menu, settings->characterKind, 1, 0, 18, 1);
    Player_StartPlayerAnimation(player, settings->characterKind);
    Menu_SelectPreviewModel(previewWidget, 11, settings->characterKind);
    return 0;
}
#endif
