#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MENU/TEAMMENU.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"

/* Runs a player's team selection menu each frame unless a menu is paused (Cinema_IsSequenceActive): while the
   game is ending (g_matchEndingTeamWheelClose) an open menu is closed through TeamSelect_CloseTeamWheel; a closed menu opens through
   Cteamselect_InitTeamChoices when team selection g_gameSettings.counters.teams is on and the player has no team yet (0xFF at 0x92 of its
   controls); while it is open the player is held (0x11B4, 0x11B8) and shielded for 2, and the team slot
   under the stick (Cteamselect_GetFourWayStickSlot) becomes the hovered entry at 0x70, moving the cursor at 0x6C and
   choosing the entry's team for the player unless the entry is disabled or flagged 0x8000; the menu
   then slides open at 0.25 per frame, and once Cteamselect_TryConfirmTeamChoice confirms a choice it releases the player,
   announces the chosen team with its message and sound, and slides closed, the menu's spin at 0x14
   turning while it is shown. */











#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/CHANNEL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
extern void TeamSelect_CloseTeamWheel(TeamMenu *);
extern void Cteamselect_InitTeamChoices(TeamMenu *);
extern s32 Cteamselect_GetFourWayStickSlot(SharedPlayer *);
extern s32 Cteamselect_TryConfirmTeamChoice(TeamMenu *, SharedPlayer *);

void Cteamselect_UpdateTeamWheel(TeamMenu *menu, SharedPlayer *player, void *unused) {
    s32 slot;
    TeamMenuSlotView *entry;
    u16 team;

    if (Cinema_IsSequenceActive() != 0) {
        return;
    }
    if (g_gameSession.match.messages.list.head != 0 && menu->state != 0) {
        TeamSelect_CloseTeamWheel(menu);
        /* The open wheel held the player: a closed one lets go. */
        player->locked = 0;
        player->frozen = 0;
        return;
    }
#line 53
    if (menu->state == 0 || menu->state == 3) {
        if (g_gameSettings.counters.teams == 0 || ((Shared_PlayerSettingsRecord *)(player->record))->rank != 0xFF) {
#line 55
            goto run;
        }
        Cteamselect_InitTeamChoices(menu);
        menu->state = 1;
    }
    player->locked = 1;
    player->frozen = 1;
    player->shield = 2.0f;
    slot = Cteamselect_GetFourWayStickSlot(player);
    if (slot != menu->hover) {
        if (slot != -1) {
            entry = &menu->slots[slot];
            team = entry->team;
            if (entry->enabled == 0) {
                goto run;
            }
            if ((s16) team < 0) {
                menu->hover = -1;
                goto run;
            }
            if (slot != menu->cursor) {
                menu->cursor = slot;
            }
            ((Shared_PlayerSettingsRecord *)(player->record))->rank = team;
#line 79
        }
        menu->hover = slot;
    }
run:
    switch (menu->state) {
    case 1:
        menu->open += g_frameElapsedTime * 0.25f;
        if (1.0f <= menu->open) {
            menu->open = 1.0f;
            menu->state = 2;
        }
        break;
    case 2:
        if (Cteamselect_TryConfirmTeamChoice(menu, player) == 0) {
            break;
        }
        menu->state = 3;
        player->locked = 0;
        player->frozen = 0;
        switch (((Shared_PlayerSettingsRecord *)(player->record))->rank) {
#line 99
        case 0:
            Camera_PostScreenMessage(g_gameSession.players, ((struct GameplayCamera *)(player->view)), ((u8 *)(g_team0SelectedNotice)));
#line 106
            G_SoundFlat(742);
            break;
        case 1:
            Camera_PostScreenMessage(g_gameSession.players, ((struct GameplayCamera *)(player->view)), ((u8 *)(g_team1SelectedNotice)));
#line 116
            G_SoundFlat(740);
            break;
        case 2:
            Camera_PostScreenMessage(g_gameSession.players, ((struct GameplayCamera *)(player->view)), ((u8 *)(g_team2SelectedNotice)));
#line 126
            G_SoundFlat(744);
            break;
        case 3:
            Camera_PostScreenMessage(g_gameSession.players, ((struct GameplayCamera *)(player->view)), ((u8 *)(g_team3SelectedNotice)));
#line 136
            G_SoundFlat(748);
            break;
        default:
            break;
        }
        /* fall through */
    case 3:
        menu->open -= g_frameElapsedTime * 0.25f;
        if (menu->open <= 0.0f) {
            menu->open = 0.0f;
            menu->state = 0;
        }
        break;
    default:
        break;
    }
    if (menu->state != 0) {
        menu->spin += g_frameElapsedTime * 0.52359885f;
    }
}
