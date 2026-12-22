#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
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
#include "MENU/PAK_LOAD.H"

/* Starts a player's run: in a multiplayer session (g_motionVisibilitySettings) picks the lap count from the chosen track through Player_GetLevelProgress_MatchGetresulttext in mode 1 or from the loaded course in mode 4 for a human player, sets the run type at 0x5EA (1, or 3 in single player), clears 0x13C8 and 0x85C around Player_ResetRespawnedPlayer, then starts its vehicle through Player_PlacePlayerAtSpawnPoint with model 0xC1D for a computer player in state 12 during stage 9 and its own model otherwise, doubled when g_playerCount is two or more. */






extern void *g_currentStagePreset;

extern s32 Player_GetLevelProgress(char *, s32);
extern void Player_ResetRespawnedPlayer(SharedPlayer *);
extern void Playerai_EndRound(void *);


#include "COMMON/PROFILE_FIELDS.H"
#define g_gameControllerMode (*((u8 *)(SettingsStorage() + 0xd)))
 /* MIXED Player_PlacePlayerForRound */
extern u8 g_motionVisibilitySettings; /* MIXED Player_PlacePlayerForRound */
void Player_PlacePlayerForRound(SharedPlayer *player) {
    s32 scale;

    scale = (g_playerCount >= 2) * 2;
    if (g_motionVisibilitySettings != 0) {
        if (g_gameControllerMode == 1 && player->computerControlled == 0) {
            player->laps = ((u8)Player_GetLevelProgress(&g_localPlayerProfiles[player->playerIndex], ((struct Record *)(player->record))->characterId) >> 1) + 1;
#line 38
        }
        if (g_gameControllerMode == 4 && player->computerControlled == 0 && ((Course *)(g_currentStagePreset)) != 0) {
            player->laps = ((Course *)(g_currentStagePreset))->laps;
        }
        player->runType = 1;
    } else {
        player->runType = 3;
    }
    player->roundResetWordB = 0;
    Player_ResetRespawnedPlayer(player);
    player->roundResetWordA = 0;
    if (player->slot == 12 && player->computerControlled != 0 && g_activeLinkSequenceId == 9) {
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
    s32 modelScale = (g_playerCount >= 2) * 2;

    if (!(g_playerViewRenderContext.game.flags & 2) || g_playerViewRenderContext.game.local) {
        if ((g_playerViewRenderContext.game.controllerMode == 1 || g_playerViewRenderContext.game.controllerMode == 4) && player->computerControlled == 0) {
            if (player->laps > 0) {
                player->laps--;
            }
            if (player->laps == 0) {
                g_playerViewRenderContext.game.humanWon = 0;
                Playerai_EndRound(&g_playerViewRenderContext);
            }
        }
    }
    {
        Shared_Game *game = &g_playerViewRenderContext.game;

        if ((game->controllerMode == 1 || game->controllerMode == 4) && player->computerControlled == 0) {
            if (player->laps <= 0) {
                if (game->local && player->actor.currentTrack.blending == 0 && ((AiProfile *)(player->record))->bonus == 0) {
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
