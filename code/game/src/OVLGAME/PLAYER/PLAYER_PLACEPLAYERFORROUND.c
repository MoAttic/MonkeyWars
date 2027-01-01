#include "COMMON/WORLD.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/HUMAN_SEAT.H"
#include "input/in_players.h"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "RENDER/PLAYER_SPAWN_PLACEMENT.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/STATERECAT91.H"

/* Starts a player's run: in a multiplayer session (g_gameSettings.local) picks the lap count from the chosen track through Player_GetLevelProgress_MatchGetresulttext in mode 1 or from the loaded course in mode 4 for a human player, sets the run type at 0x5EA (1, or 3 in single player), clears 0x13C8 and 0x85C around Player_ResetRespawnedPlayer, then starts its vehicle through Player_PlacePlayerAtSpawnPoint with model 0xC1D for a computer player in state 12 during stage 9 and its own model otherwise, doubled when g_playerCount is two or more. */






#include "COMMON/LONE/g_currentStagePreset.H"
#include "OVLGAME/PLAYER/PLAYER_PLACEPLAYERFORROUND.H"

extern s32 Player_GetLevelProgress(char *, s32);
extern void Player_ResetRespawnedPlayer(SharedPlayer *);
extern void Playerai_EndRound(void *);


#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/GAME_SESSION.H"
#include "PORT/TRIAL_FALLS.H"
#define g_gameControllerMode (*((u8 *)(SettingsStorage() + 0xd)))
/**
 * Gives a human the falls the stage allows.
 * @param player The player.
 */
static void give_falls(SharedPlayer *player) {
    if (Player_IsHumanSeat(player) && g_currentStagePreset != 0) {
        player->laps = g_currentStagePreset->lives;
    }
}

 /* MIXED Player_PlacePlayerForRound */
void Player_PlacePlayerForRound(SharedPlayer *player) {
    s32 scale;

    if (!G_GameModeMayEnter(player)) {
        return; /* the mode keeps it out until the next round */
    }
    scale = (g_gameSession.menu[0].count >= 2) * 2;
    if (g_gameSettings.local != 0) {
        /* Each local pad has its own profile. */
        if (g_gameControllerMode == 1 && Player_IsHumanSeat(player) &&
            (u32)player->playerIndex < IN_PLAYERS) {
            player->laps = (s32)(((u32)Player_GetLevelProgress((char *)&g_localPlayerProfiles[player->playerIndex], player->record->character) & 0xFFU) >> 1U) + 1;
#line 38
        }
        if (g_gameControllerMode == 4 && Player_IsHumanSeat(player) && g_currentStagePreset != 0) {
            player->laps = g_currentStagePreset->laps;
        }
        if (g_gameControllerMode == FALLS_MODE_RUN && Trial_CountsFalls()) {
            give_falls(player);
        }
        player->runType = 1;
    } else {
        player->runType = 3;
    }
    player->roundResetWordB = 0;
    Player_ResetRespawnedPlayer(player);
    player->roundResetWordA = 0;
    if (player->slot == 12 && !Player_IsHumanSeat(player) && g_world.level == 9) {
        Player_PlacePlayerAtSpawnPoint(player, 3101, scale, 1);
    } else {
        Player_PlacePlayerAtSpawnPoint(player, player->currentItem, scale, 1);
    }
}

/* Ends a human player's run. Outside a networked session (or as its local host) the countdown at 0x133C ticks
 * down and, on reaching zero, clears humanWon and calls Playerai_EndRound on the menu data. Then a human player with
 * countdown left respawns with the chosen model (scaled when two or more players are in) and resets; otherwise
 * the run is settled through Player_SetPlayerState, except for a local idle player whose profile has no bonus. */
void Player_UpdateRunEndPlayer(struct SharedPlayer *player)
{
    s32 modelScale = (g_gameSession.menu[0].count >= 2) * 2;

    if (!(g_gameSettings.flags & 2U) || g_gameSettings.local) {
        if (Trial_CountsFalls() && Player_IsHumanSeat(player)) {
            Trial_TakeFall(&g_gameSession.menu[0], player);
            if (player->laps == 0) {
                g_gameSettings.counters.humanWon = 0;
                Playerai_EndRound(&g_gameSession.menu[0]);
            }
        }
    }
    {
        Shared_Game *game = &g_gameSettings;

        if (Trial_CountsFalls() && Player_IsHumanSeat(player)) {
            if (player->laps <= 0) {
                if (game->local && player->actor.currentTrack.blending == 0 && !G_IsHunted(player->record)) {
#line 81
                    return;
                }
                Player_SetPlayerState(player, player, 18);
            } else {
                Player_PlacePlayerAtSpawnPoint(player, player->currentItem, modelScale, 1);
                Player_ResetRespawnedPlayer(player);
            }
        } else {
            Player_SetPlayerState(player, player, 18);
        }
        player->lapTimer = 0;
    }
}
