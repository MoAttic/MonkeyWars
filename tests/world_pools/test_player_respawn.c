/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Player_ResetRespawnedPlayer reads two small tables by fields of the player: the local profile of its index and the
 * dialog group of its run type. An index or type past a table reads neither. A new life also starts with no slow time
 * left, so the next cast lasts its own time only. The real unit runs. */
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "input/in_players.h"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "test_check.h"

extern void Player_ResetRespawnedPlayer(SharedPlayer *player);

Shared_Game g_gameSettings;
struct Profile g_localPlayerProfiles[IN_PLAYERS];
short g_playerStateDialogGroups[8] = {0, 299, 299, 299, 299, 299, 299, 299};
float g_respawnPlayerInitialFade, g_respawnPlayerInitialBob;
unsigned int g_gameLoopFrameCount = 100;

static int sounds;

uint32_t G_SoundFlat(uint32_t cue)
{
    Test_Check(cue == 299, "the dialog of the run type plays");
    sounds++;
    return 0;
}

int IsModeThirteen(void) { return 1; }
void Playerai_ClearDamageTimers(SharedPlayer *player) { (void)player; }
void PackArms_LetGo(const SharedPlayer *player) { (void)player; }
void Control_SetProfileMode(void *profile, int mode) { (void)profile; (void)mode; }
void Playerai_InitializePlayerHealth(SharedPlayer *player) { (void)player; }
void Playerai_InitializeMovementAndAim(void *player) { (void)player; }
void Player_ResetPlayerWeapons(SharedPlayer *player) { (void)player; }
void Nav_ResetPlayerState(void *state) { (void)state; }
void Barrel_StopActorLoopingSound(LevelActor *actor, s32 *state) { (void)actor; (void)state; }
void Animpool_ReleaseSceneEffect(LevelActor *effect) { (void)effect; }
int Runner_BotPilot(void) { return 0; }

static SharedPlayer player;

int main(void)
{
    g_localPlayerProfiles[3].progress = 100;
    player.playerIndex = 3;
    player.runType = 7;
    Player_ResetRespawnedPlayer(&player);
    Test_Check(player.health == 25700 && sounds == 1, "a local profile raises the health of its player");

    player.playerIndex = 4;
    player.runType = 8;
    Player_ResetRespawnedPlayer(&player);
    Test_Check(player.health == 25600 && sounds == 1, "an index and a type past their tables read neither");

    player.playerIndex = -1;
    player.runType = -1;
    Player_ResetRespawnedPlayer(&player);
    Test_Check(player.health == 25600 && sounds == 1, "nor do negative ones");

    player.timeScaleCountdown = 150.0f;
    Player_ResetRespawnedPlayer(&player);
    Test_Check(player.timeScaleCountdown == 0.0f, "a new life keeps no slow time of the last one");
    puts("player_respawn: ok");
    return 0;
}
