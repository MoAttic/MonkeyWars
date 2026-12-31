#include <stdint.h>

#include "COMMON/CONTROLLER_MENU_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PLAYER_GETPLAYERINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "MENU/BUILD/DIALOGS.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/HUMAN_SEAT.H"
#include "TYPES.H"

/** Format of a four digit zero padded number, written over the last four characters of a score field. */
char g_fmtDec4Pad[] = "%04d";

/* The entries of the death dialog that its setup changes. */
enum { DEATH_LINE = 1, RESPAWN_PROMPT = 2 };
/* The flags of an entry: it is drawn and can be selected, and it takes no button. */
enum { ENTRY_SHOWN = 0x01800000, ENTRY_INERT = 8 };

/* Gives the line of a death dialog the text of its view, so two views never write over each other. */
static void give_line(MenuBuildEntry *entry, const GameplayCamera *view) {
    static char text[COM_SEAT_MAX][DEATH_CAPTION_SIZE];
    static char *line[COM_SEAT_MAX];
    const s32 index = view->index;

    if (index < 0 || index >= COM_SEAT_MAX) {
        /* invariant: Pools_ResetActorPools makes at most COM_SEAT_MAX views and numbers them from 0 */
        G_Fatal("the death dialog of view %d has no line", (int)index);
    }
    text[index][0] = '\0';
    line[index] = text[index];
    entry->resource = (intptr_t)&line[index];
}

/* The setup of the death dialog: gives it a line and marks the player. The respawn prompt asks for a button, so a bot seen in
   its own view, whom no pad brings back, has none. */
void Player_ConfigurePlayerMenuFlags(MenuBuildState *menu, MessageList *unusedList) {
    (void)unusedList;
    SharedPlayer *const player = menu->selectionPlayer;
    MenuBuildEntry *const prompt = &menu->entries[RESPAWN_PROMPT];

    give_line(&menu->entries[DEATH_LINE], (const GameplayCamera *)menu->context);
    if (player != 0) {
        player->roundResetWordA = 1;
    }
    if (player == 0 || Player_IsHumanSeat(player)) {
        prompt->flags |= (u32)ENTRY_SHOWN;
    } else {
        prompt->flags = (prompt->flags & ~(u32)ENTRY_SHOWN) | (u32)ENTRY_INERT;
    }
}
