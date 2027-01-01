/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A one player Trial on a stage outside the tree of the character, through the real stage start. The pack holds no preset
 * of such a stage for the character, so the match plays the one of a character whose tree holds it.
 */
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/STATERECAT91.H"
#include "../trial_two_player_points/trial_stage.h"
#include "qcommon/com_rng.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"

extern struct ResultsOptionEntry g_trialCatalogueStages[36];
extern struct Preset *g_currentStagePreset;
extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Stage_StartConfiguredMatch(void);
extern void Player_InitializeProfiles(void);

enum { STAGES = 36, PLAY_MODES = 4, COLUMNS = 20, HEADER = 22 };
/** The arena of Mystic, the characters with and without it in their tree, and what its preset holds. */
enum { MYSTIC = 15, LACKS = 1, HOLDS = 5, TAGS = 3, SECONDS = 200, OPPONENTS = 2, REWARD = 9, OPPONENT_FIGHTER = 1 };

static _Alignas(8) u8 s_tables[STAGES][HEADER + (size_t)PLAY_MODES * COLUMNS * sizeof(Preset)];

void *Scene_GetBlLevelData(void *world, s32 key) {
    (void)world;
    return key >= 0 && key < STAGES ? s_tables[key] : NULL;
}

/** Writes the one player presets: every tree is a chain of the stages, and only the one of HOLDS goes through Mystic. */
static void write_presets(void) {
    for (int column = 0; column < COLUMNS; column++) {
        const bool holds = column == HOLDS;
        for (int stage = 0; stage < STAGES; stage++) {
            Preset preset = {0};
            if (holds || stage != MYSTIC) {
                const int next = stage + 1 == MYSTIC && !holds ? stage + 2 : stage + 1;
                preset.recorded = REWARD;
                preset.header[0] = next < STAGES ? (u8)(next + 1) : 0;
                preset.score = TAGS;
                preset.time = SECONDS;
                for (int i = 0; i < OPPONENTS; i++) {
                    preset.opponents[i][0] = OPPONENT_FIGHTER;
                }
            }
            memcpy(s_tables[stage] + HEADER + (size_t)column * sizeof preset, &preset, sizeof preset);
        }
    }
}

/** Starts Mystic for one player with a character. */
static void start(int character) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Player_InitializeProfiles();
    g_gameSettings.controllerMode = 1;
    g_gameSettings.local = 1;
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[0].character = (s8)character;
    Random_SetSelectedStage(g_trialCatalogueStages[MYSTIC].first, g_trialCatalogueStages[MYSTIC].second);
    Stage_StartConfiguredMatch();
}

/** Tells the seats the match has. */
static int seats(void) {
    int taken = 0;
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        taken += g_gameSettings.playerSettings[i].enabled == 1;
    }
    return taken;
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the option table registers");
    Sys_EngineBind(engine);
    Com_RngReseed(1); /* the engine seeds at boot, and a stage start holds the streams */
    write_presets();

    start(LACKS);
    Test_Check(g_gameSettings.counters.m_FragTagLimit == TAGS, "the match counts the tags of the stage");
    Test_Check(seats() == 1 + OPPONENTS, "the opponents of the stage are seated");
    Test_Check(g_currentStagePreset->header[0] == 0 && g_currentStagePreset->recorded == 0,
               "a lent stage leads nowhere and rewards nothing");

    start(HOLDS);
    Test_Check(g_gameSettings.counters.m_FragTagLimit == TAGS, "a character with the stage plays its own");
    Test_Check(g_currentStagePreset->header[0] == MYSTIC + 2 && g_currentStagePreset->recorded == REWARD,
               "with its link and its reward");
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    puts("trial_lent_stage: ok");
    return 0;
}
