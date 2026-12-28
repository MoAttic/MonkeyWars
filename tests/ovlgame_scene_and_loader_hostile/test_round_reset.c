/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A round reset of a player whose indexes are outside the scoreboard and the local profiles, in
 * every mode, with no stage preset. The real unit runs. */
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "PORT/TRIAL_FALLS.H"
#include "test_check.h"

#include <limits.h>
#include <string.h>

extern void Player_ResetPlayerForRound(void *actor, s32 character);

Shared_Game g_gameSettings;
GameSession g_gameSession;
struct Profile g_localPlayerProfiles[4];
struct Preset *g_currentStagePreset;
short g_playerStateDialogGroups[8];
int g_playerHitCounts[COM_SEAT_MAX];
int g_playerCountedShots[COM_SEAT_MAX];
float g_respawnPlayerInitialFade, g_respawnPlayerInitialBob;
unsigned int g_gameLoopFrameCount = 984;

static unsigned char settings_bytes[64];
static int progress_reads;

unsigned char *SettingsStorage(void) {
    return settings_bytes;
}
int Control_IsSnapshotActive(void) {
    return 0;
}
void *Pools_RecycleModel(void *pool) {
    (void)pool;
    return NULL;
}
void TeamSelect_ResetWeaponWheel(void *wheel) {
    (void)wheel;
}
void TeamSelect_ResetTeamWheel(void *wheel) {
    (void)wheel;
}
int Player_GetLevelProgress(void *profile, s32 character) {
    (void)character;
    Test_Check((char *)profile >= (char *)g_localPlayerProfiles &&
                   (char *)profile < (char *)(g_localPlayerProfiles + 4),
               "only a local profile is read");
    progress_reads++;
    return 0x1FF;
}
uint32_t G_SoundFlat(uint32_t cue) {
    (void)cue;
    return 0;
}
int IsModeThirteen(void) {
    return 1;
}
void Playerai_ClearDamageTimers(SharedPlayer *player) {
    (void)player;
}
void Control_SetProfileMode(void *profile, int mode) {
    (void)profile;
    (void)mode;
}
void Playerai_InitializePlayerHealth(SharedPlayer *player) {
    (void)player;
}
void Playerai_InitializeMovementAndAim(void *player) {
    (void)player;
}
void Player_ResetPlayerWeapons(SharedPlayer *player) {
    (void)player;
}
void Nav_ResetPlayerState(void *state) {
    (void)state;
}
void Barrel_StopActorLoopingSound(LevelActor *actor, s32 *state) {
    (void)actor;
    (void)state;
}
void Animpool_ReleaseSceneEffect(LevelActor *effect) {
    (void)effect;
}

int main(void) {
    static const s32 indexes[] = {0, 3, 4, 7, 8, COM_SEAT_MAX - 1, COM_SEAT_MAX, -1, 1337, INT_MAX, INT_MIN};
    static const int modes[] = {0, 1, 4, 255};
    SharedPlayer *player = malloc(sizeof *player);
    Shared_PlayerSettingsRecord *record = malloc(sizeof *record);
    Test_Check(player != NULL && record != NULL, "a player is allocated");
    for (int local = 0; local < 2; local++) {
        for (size_t m = 0; m < sizeof modes / sizeof modes[0]; m++) {
            for (size_t i = 0; i < sizeof indexes / sizeof indexes[0]; i++) {
                g_gameSettings.local = local;
                settings_bytes[0xD] = (unsigned char)modes[m];
                memset(player, 0, sizeof *player);
                memset(record, 0xFF, sizeof *record);
                memset(g_playerHitCounts, 0xFF, sizeof g_playerHitCounts);
                memset(g_playerCountedShots, 0xFF, sizeof g_playerCountedShots);
                player->record = (void *)record;
                player->playerIndex = indexes[i];
                player->runType = (s16)indexes[i];
                player->laps = -5;
                progress_reads = 0;
                Player_ResetPlayerForRound(player, INT_MAX);
                const int seat = indexes[i] >= 0 && indexes[i] < COM_SEAT_MAX;
                const int profiled = local && modes[m] == 1 && indexes[i] >= 0 && indexes[i] < 4;
                Test_Check(progress_reads == profiled, "progress is read for a local profile only");
                Test_Check(player->laps == (profiled ? 128 : -5),
                           "a missing stage preset changes no lives");
                for (int s = 0; s < COM_SEAT_MAX; s++) {
                    const int expected = seat && s == indexes[i] ? 0 : -1;
                    Test_Check(g_playerHitCounts[s] == expected &&
                                   g_playerCountedShots[s] == expected,
                               "only the seat of the player is cleared");
                    Test_Check(record->killsSpecial[s] == 0 && record->deathsSpecial[s] == 0 &&
                                   record->killsNormal[s] == 0 && record->deathsNormal[s] == 0,
                               "the kills and deaths by every opponent are cleared");
                }
                Test_Check(record->weapons[0] == 0xFF && record->enabled == 0xFF &&
                               record->locked == 0xFF && record->total == 0 && record->counted == 0,
                           "the settings beside them stay");
                Test_Check(player->runType == (local ? 1 : 3) && player->animationId == -1 &&
                               record->assigned == 0 && record->fragTagEnabled == 0,
                           "the round starts clean");
            }
        }
    }

    /* A boss room of a Trials run gives its human the falls of the room. A room with a goal counts none. */
    static Preset room = {.lives = 3};
    g_currentStagePreset = &room;
    g_gameSettings.local = 1;
    settings_bytes[0xD] = g_gameSettings.controllerMode = FALLS_MODE_RUN;
    for (int goal = 0; goal < 2; goal++) {
        memset(player, 0, sizeof *player);
        memset(record, 0, sizeof *record);
        player->record = (void *)record;
        player->laps = -5;
        g_gameSettings.counters.mode = goal * 6;
        g_gameSettings.counters.m_bFragTagOn = 0;
        Player_ResetPlayerForRound(player, INT_MAX);
        Test_Check(player->laps == (goal ? -5 : 3), "three falls lose a boss room, and none a room with a goal");
    }
    g_currentStagePreset = NULL;
    free(record);
    free(player);
    (void)puts("round_reset: ok");
    return 0;
}
