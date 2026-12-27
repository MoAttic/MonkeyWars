#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/KILL_LINE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "MENU/BUILD/DIALOGS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "MENU/PLAYER_STATUS_TEXT.H"
#include "PORT/FIGHTER_SEAT.H"
#include "TYPES.H"

/* The lines of one kind the cartridge picks from. */
enum { STATUS_VARIANTS = 7 };

/* Writes the line of a death dialog: one line for a player who killed itself, else one of seven by the variant drawn at the
   death, with the name of the killer or, for a death by the arena, with none. */
void Player_FormatPlayerPartnerStatus(MenuBuildEntry *entry, MenuBuildState *menu, MessageList *unusedList) {
    const SharedPlayer *player = menu->selectionPlayer;
    char *text = *(char *const *)entry->resource;
    (void)unusedList;
    if (player == NULL) {
        text[0] = '\0';
        return;
    }
    const SharedPlayer *killer = player->lastKiller;
    if (killer == player) {
        Player_FormatKillStatus(text, DEATH_CAPTION_SIZE, playerStatusText0(), NULL);
        return;
    }
    const char *const byKiller[STATUS_VARIANTS] = {playerStatusText1(), playerStatusText2(), playerStatusText3(),
                                                   playerStatusText4(), playerStatusText5(), playerStatusText6(),
                                                   playerStatusText7()};
    const char *const byArena[STATUS_VARIANTS] = {playerStatusText8(),  playerStatusText9(),  playerStatusText10(),
                                                  playerStatusText11(), playerStatusText12(), playerStatusText13(),
                                                  playerStatusText14()};
    const u32 variant = (u32)player->deathReactionVariant % STATUS_VARIANTS;
    if (killer != NULL)
        Player_FormatKillStatus(text, DEATH_CAPTION_SIZE, byKiller[variant], Fighter_Label(killer->record));
    else
        Player_FormatKillStatus(text, DEATH_CAPTION_SIZE, byArena[variant], NULL);
}
