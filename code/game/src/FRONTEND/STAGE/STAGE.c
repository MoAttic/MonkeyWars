#include "PORT/STORAGE_VIEW.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "include_asm.h"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/ACTIVE.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/STAGE_PLACESTAGEOPPONENTS.H"
#include "ACHIEVE/ACHIEVE.H"
#include "FRONTEND/SCREEN.H"
#include "PORT/MUSIC_TRACKS.H"
#include "PORT/RUNNER_MATCH.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/ui_screen.h"

#include <stdio.h>

/** Owner id of the in match screen the stage start opens. */
constexpr int STAGE_GAME_SCREEN = 2;

/* Prepares a match: stops the current screen, starts screen 2, resets the eight player status
   records (clearing bytes 0x94 and 0x95 and, for human slots, the team byte 0x92) while counting
   active humans, clears the match counters, and outside mode 0 looks up the stage default for the
   first active player through Achieve_CopyPreset and resets the round state. It then runs the setup of
   the current rule set g_currentResultMode, copies each active human's name and the five profile bytes at 0x189
   of their player record into status bytes 0x7B, 0x7D, 0x79, 0x7A and 0x82, sets the game mode (team mode 2 falls back to 1 with fewer than two
   humans) and plays a random arena music track 0x38 to 0x3B through S_MusicTrack. */







extern unsigned char g_localPlayerProfiles[];
#define g_localPlayerProfiles STORAGE_VIEW(g_localPlayerProfiles, struct PlayerNameProfileRecord [])
/* The stage entry of the current match: seven opponent records from +5. */
struct Stage {
    char pad0[5];
    u8 opponents[7][4];
};
extern void *g_currentStagePreset;
extern s32 g_selectedLevelId;

extern void MarkMenuEventHandled(void);
extern void Tsmos_RequestFrontendShutdown(void);
extern s32 Graphu64_NextRandom(void);





extern void XPlus_CopyString(char *, char *);


void Stage_StartConfiguredMatch(void) {
    u8 *settings;
    u8 *config;
    struct MatchPlayerStatus *status;
    s32 humans;
    s32 i;
    s32 first;
    int status_code;
    CGameStatus *match;

    MarkMenuEventHandled();
    status_code = UI_ScreenOpen(STAGE_GAME_SCREEN);
    if (status_code != MOTECH_OK) {
        (void)fprintf(stderr, "stage start: game screen refused, status %d\n", status_code);
    }
    Tsmos_RequestFrontendShutdown();
    humans = 0;
    settings = (u8 *)&g_gameSettings;
    for (i = 0; i < 8; i++) {
        status = (struct MatchPlayerStatus *)((u8 *)&((Shared_Game *)settings)->playerSettings[i]);
        status->lives = 0;
        status->score = 0;
        if (status->computer == 0) {
            status->team = 0xFF;
        }
        if (status->computer == 0 && status->joined == 1) {
            humans++;
        }
    }
    match = &g_gameSettings.counters;
    match->enabled = 0;
    match->m_bPhoenixRoomActive = 0;
    ((g_currentStagePreset) = (0));
    if (settings[13] != 0) {
        first = 0;
        while (((struct MatchPlayerStatus *)((u8 *)&((Shared_Game *)settings)->playerSettings[first]))->joined == 0) {
            first++;
        }
        status = (struct MatchPlayerStatus *)((u8 *)&((Shared_Game *)settings)->playerSettings[first]);
        switch (settings[13]) {
        case 1:
            ((g_currentStagePreset) = (Achieve_CopyPreset(g_selectedLevelId, 0, status->kind)));
            break;
        case 2:
            ((g_currentStagePreset) = (Achieve_CopyPreset(g_selectedLevelId, 1, 0)));
            break;
        case 3:
            ((g_currentStagePreset) = (Achieve_CopyPreset(g_selectedLevelId, 3, 0)));
            break;
        case 4:
            ((g_currentStagePreset) = (Achieve_CopyPreset(g_selectedLevelId, 2, 0)));
            break;
        }
        g_gameSettings.counters.humanWon = 0;
        Stage_PlaceStageOpponents();
    }
    switch (g_currentResultMode.kind) {
    case 0:
        Random_StartCaptureTheFlagMatch();
        break;
    case 1:
        Random_StartFragTagMatch();
        break;
    case 2:
        Random_StartIndividualMatch();
        break;
    case 3:
        Random_StartTeamMatch();
        break;
    }
    for (i = 0; i < 4; i++) {
        status = (struct MatchPlayerStatus *)((u8 *)&((Shared_Game *)settings)->playerSettings[i]);
        if (status->joined == 1 && status->computer == 0) {
            XPlus_CopyString(status->name, g_localPlayerProfiles[i].name);
            if (settings[13] != 0) {
                status->team = 0;
            } else {
                status->team = 0xFF;
            }
            status->profileFirst = g_localPlayerProfiles[i].profile[0];
            status->profileSecond = g_localPlayerProfiles[i].profile[1];
            status->profileThird = g_localPlayerProfiles[i].profile[2];
            status->profileFourth = g_localPlayerProfiles[i].profile[3];
            status->profileFifth = g_localPlayerProfiles[i].profile[4];
        }
    }
    config = (u8 *)&g_gameSettings;
    if (config[1408] == 2 && humans >= 2) {
        Frontend_RequestScreenMode(1);
    } else {
        Frontend_RequestScreenMode(config[1408]);
    }
    status_code = S_MusicTrack((uint32_t)(Graphu64_NextRandom() % MUSIC_TRACK_RESULTS_COUNT + MUSIC_TRACK_RESULTS_FIRST),
                               1.0f, true);
    if (status_code != MOTECH_OK) {
        (void)fprintf(stderr, "stage start: arena music refused, status %d\n", status_code);
    }
}

/* Places the computer opponents of the stage entry g_currentStagePreset: first frees the player settings
   records still marked joined and locked, then for each of the entry's seven opponent records with a
   nonzero kind places it through Random_AddStageOpponent and, by kind, sets the returned slot's controlMode
   and the match counters: kind 12 sets 2 with enabled, timer 100 and cooldown -1; 13 sets 1 with
   enabled; 16 sets 2; 14 sets 1 with enabled for the first such opponent and 0 afterwards; 15 sets 1
   with enabled and clears m_nTalsetLives; any other kind sets 0 and, once a kind 15 opponent was placed,
   marks the slot active. */
extern s32 Random_AddStageOpponent(u8 *);
void Stage_PlaceStageOpponents(void) {
    CGameStatus *match;
    Shared_PlayerSettingsRecord *player;
    s32 boss;
    s32 escorted;
    s32 i;
    s32 slot;
    s32 on;
    Shared_Game *game;

    boss = 0;
    escorted = 0;
    match = &g_gameSettings.counters;
    for (i = 0; i < 8; i++) {
        player = &g_gameSettings.playerSettings[i];
        if (player->enabled == 1 && player->locked == player->enabled) {
            player->enabled = 0;
            player->locked = 0;
        }
    }
    for (i = 0; i < 7; i++) {
        on = 1;
        game = &g_gameSettings;
        if (((struct Stage *)(g_currentStagePreset))->opponents[i][0] == 0) {
            continue;
        }
        switch (((struct Stage *)(g_currentStagePreset))->opponents[i][0]) {
        case 12:
            match->enabled = on;
            slot = Random_AddStageOpponent(((struct Stage *)(g_currentStagePreset))->opponents[i]);
            (game->playerSettings + slot)->controlMode = 2;
            match->m_nBastilleShield = 100;
            match->m_nBastilleTimer = -1;
            break;
        case 13:
            match->enabled = on;
            slot = Random_AddStageOpponent(((struct Stage *)(g_currentStagePreset))->opponents[i]);
            (game->playerSettings + slot)->controlMode = on;
            break;
        case 16:
            slot = Random_AddStageOpponent(((struct Stage *)(g_currentStagePreset))->opponents[i]);
            (game->playerSettings + slot)->controlMode = 2;
            break;
        case 14:
            slot = Random_AddStageOpponent(((struct Stage *)(g_currentStagePreset))->opponents[i]);
            if (boss == 0) {
                boss = 1;
                match->enabled = on;
                (game->playerSettings + slot)->controlMode = on;
            } else {
                (game->playerSettings + slot)->controlMode = 0;
            }
            break;
        case 15:
            escorted = 1;
            match->enabled = on;
            match->m_nTalsetLives = 0;
            slot = Random_AddStageOpponent(((struct Stage *)(g_currentStagePreset))->opponents[i]);
            (game->playerSettings + slot)->controlMode = on;
            break;
        default:
            slot = Random_AddStageOpponent(((struct Stage *)(g_currentStagePreset))->opponents[i]);
            game->playerSettings[slot].controlMode = 0;
            if (escorted) {
                game->playerSettings[slot].active = on;
            }
            break;
        }
        Runner_NoteStageOpponent(((struct Stage *)(g_currentStagePreset))->opponents[i][0],
                                        game->playerSettings[slot].controlMode, match->m_nBastilleShield);
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
