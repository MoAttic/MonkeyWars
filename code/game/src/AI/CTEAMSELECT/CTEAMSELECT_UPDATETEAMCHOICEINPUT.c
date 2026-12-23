#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "MENU/TEAMMENU.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"

s32 Cteamselect_TryConfirmTeamChoice(TeamMenu *menu, SharedPlayer *player) {
    if ((((ControllerProfile *)player->controller)->buttons & 0x8000) && ((Shared_PlayerSettingsRecord *)player->record)->team != 0xFF) {
        menu->cursor = -1;
        return 1;
    }
    return 0;
}
