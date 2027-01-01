/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match bookkeeping gives the same records on every run: play counts and medals, ranks, unlock
 * tiers, trial rewards, boss tracks and the game over countdown. The real units of the game library
 * run over their own records. */
#include "ACHIEVE/ACHIEVE.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "PORT/PLAYER_OVERLAY.H"
#include "determinism.h"

extern void Defs_SetBitValue(u8 *bits, s32 index, s32 value);
extern void Match_UpdateMatchCounters(s32 player, s32 counter);
extern char *Match_UpdateRankText(s32 player);
extern s32 Match_ApplyLevelCompletionReward(s32 player);
extern s32 Achieve_AwardCharacterCompletionUnlock(s32 player);
extern s32 Achieve_AwardMilestoneCompletion(s32 player);
extern void Achieve_AwardAllMilestoneAchievement(s32 player, s32 *award);
extern s32 Achieve_CountEarnedAchievements(s32 player);
extern void Achieve_MarkLevelPlayed(s32 player);
extern s32 g_playerCountedShots[];
extern float g_frameElapsedTime;

enum { PROFILES = 4, SEATS = 8, ROUNDS = 60 };

static int resets;

void Match_ResetMatchControllerState(void *session) {
    (void)session;
    ++resets;
}

static void fresh(const DetConfig *config) {
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_playerCountedShots, 0, SEATS * sizeof g_playerCountedShots[0]);
    g_selectedLevelId = 0;
    g_frameElapsedTime = Det_FrameTime(config);
    resets = 0;
}

/** Sixty finished matches: counts, medals, ranks and rewards of the four profiles. */
static void records(const DetConfig *config, Digest *digest) {
    static u8 preset;

    fresh(config);
    g_gameSettings.controllerMode = 1;
    g_gameSettings.counters.humanWon = 1;
    g_gameSettings.laps = 10;
    g_currentStagePreset = (void *)&preset;
    for (int i = 0; i < SEATS; ++i) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_gameSettings.playerSettings[i].character = (s8)((config->width + i) % 10);
        g_playerCountedShots[i] = 70 + (config->height + i) % 16;
    }

    for (int round = 0; round < ROUNDS; ++round) {
        const s32 player = (round + config->width) % PROFILES;
        g_selectedLevelId = (round * 7 + config->height) % 64;
        preset = (u8)((round + config->width + config->height) % 60);
        Profile *profile = &g_localPlayerProfiles[player];
        Defs_SetBitValue(profile->achievementFlags, (round * 3 + config->width) % 50, 1);
        Match_UpdateMatchCounters(player, round % 8);
        Achieve_UpdateUnlockTiers(player);
        const char *rank = Match_UpdateRankText(player);
        Digest_Bytes(digest, rank, strlen(rank));
        Digest_S32(digest, Match_ApplyLevelCompletionReward(player));
        Digest_S32(digest, Achieve_AwardCharacterCompletionUnlock(player));
        Digest_S32(digest, Achieve_AwardMilestoneCompletion(player));
        s32 award = -1;
        Achieve_AwardAllMilestoneAchievement(player, &award);
        Digest_S32(digest, award);
        Digest_S32(digest, Achieve_CountEarnedAchievements(player));
        Achieve_MarkLevelPlayed(player);
    }
    Digest_Bytes(digest, g_localPlayerProfiles, sizeof g_localPlayerProfiles);
}

/** The game over countdown ticks down to zero at the rate and then resets the match once. */
static void countdown(const DetConfig *config, Digest *digest) {
    static GameplayCamera camera;
    static struct ControllerProfile pad;
    static SharedPlayer player;

    fresh(config);
    g_gameSettings.counters.m_GameOverTimer = 60.0f + (float)(config->width % 120);
    player.controller = &pad;
    PlayerOverlay_Open(&camera, PLAYER_OVERLAY_GAME_OVER, &player);
    int ticks = 0;
    while (resets == 0) {
        Test_Check(ticks < 200000, "the countdown ends");
        PlayerOverlay_Update(&camera);
        Digest_F32(digest, g_gameSettings.counters.m_GameOverTimer);
        ++ticks;
    }
    Test_Check(resets == 1 && g_gameSettings.counters.m_GameOverTimer == 0.0f,
               "the countdown stops at zero");
    Digest_S32(digest, ticks);
}

int main(void) {
    Det_Check("records", records, DET_SIZES);
    Det_Check("countdown", countdown, DET_CONFIGS / 2);
    (void)puts("game_determinism_rules: ok");
    return 0;
}
