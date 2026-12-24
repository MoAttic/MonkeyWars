#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "COMMON/PLAYER_GETPLAYERINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "TYPES.H"

/** Format of a four digit zero padded number, written over the last four characters of a score field. */
char g_fmtDec4Pad[] = "%04d";

/* Does nothing. Nothing in the cartridge image calls it or stores its address as a word. */
void Player_MenuFlagsNoOp(void) {
}

/* The setup of the four death dialogs: marks the player and shows the respawn prompt, the last of the three entries.
   The cartridge also writes the flags of entries 7, 11 and 13 to 15, which no death dialog has. */
void Player_ConfigurePlayerMenuFlags(MenuBuildState *menu, MessageList *unusedList) {
    enum { RESPAWN_PROMPT_ENTRY = 2 };
    if (menu->selectionPlayer != 0) {
        menu->selectionPlayer->roundResetWordA = 1;
    }
    menu->entries[RESPAWN_PROMPT_ENTRY].flags |= 0x01800000u;
}
