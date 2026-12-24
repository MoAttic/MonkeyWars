#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "MENU/TEAMMENU.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"

/**
 * Confirms the team a player stands on in the team wheel. The wheel keeps the choice in the rank byte of the settings record,
 * which holds 0xFF until the player picks a team.
 * @param menu The team wheel of the player.
 * @param player The player.
 * @return 1 when the player holds accept with a team chosen, which also takes the cursor off the wheel, else 0.
 */
s32 Cteamselect_TryConfirmTeamChoice(TeamMenu *menu, SharedPlayer *player) {
    if (((u32)((ControllerProfile *)player->controller)->buttons & 0x8000u) != 0 && ((Shared_PlayerSettingsRecord *)player->record)->rank != 0xFF) {
        menu->cursor = -1;
        return 1;
    }
    return 0;
}
