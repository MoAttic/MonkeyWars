/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match setup of the cases and the stand ins for the screen stack, the card, the sound and the
 * calls that leave the results. */
#include <string.h>

#include "ui/screens/cover_screens.h"
#include "../test_text.h"
#include "audio/s_events.h"
#include "input/in_pakfmt.h"
#include "motech/status.h"
#include "results_fixture.h"
#include "ui/screens/pause_ids.h"

extern void Player_InitializeProfiles(void);

FixtureLog g_log;
Preset *g_preset;
s32 g_preset_row, g_preset_column;

/** The two results screens and the three covers. */
enum { SCREENS = 5 };
static UI_ScreenDef s_screens[SCREENS];
static int s_screen_count;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    Test_Check(s_screen_count < SCREENS, "the results register two screens, and the covers three");
    s_screens[s_screen_count++] = *def;
    return MOTECH_OK;
}

int UI_ScreenTop(int layer) {
    return layer == UI_LAYER_MENU ? g_log.top : NO_SCREEN;
}

int UI_ScreenOpen(int owner) {
    g_log.top = owner;
    g_log.opened++;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner) {
    if (owner == g_log.top) {
        g_log.top = NO_SCREEN;
    }
    return MOTECH_OK;
}

int UI_ScreenCut(int owner, UI_CutHow how) {
    (void)how;
    g_log.top = owner;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner) {
    g_log.refreshes += owner == COVER_OWNER_RESULTS;
    return MOTECH_OK;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)voice;
    Test_Check(cue != 0 && source != nullptr && !source->spatial, "a menu cue is flat");
    g_log.cues++;
    return MOTECH_OK;
}

int Pak_PlayerSave(int slot, int profile, const uint8_t record[IN_PAKFMT_PROFILE_BYTES]) {
    (void)slot;
    (void)profile;
    (void)record;
    g_log.saves++;
    return MOTECH_OK;
}

void G_PauseReleaseMatch(void) {
    g_log.releases++;
}

/** The sweep ends at once: what it leads to runs. */
int G_PauseSweep(MenuSweep sweep, PauseArrival *arrival) {
    Test_Check(sweep == MENU_SWEEP_MATCH, "CONTINUE takes the sweep of a match");
    g_log.sweeps++;
    return arrival();
}

void UI_SceneRaise(int layer, int events) {
    (void)layer;
    (void)events;
}

void Frontend_StartNextMatch(void);
void Frontend_StartNextMatch(void) {
    g_log.continues++;
}

void Frontend_ReplayMatch(void);
void Frontend_ReplayMatch(void) {
    g_log.rematches++;
}

int Setup_Return(int type, int level);
int Setup_Return(int type, int level) {
    Test_Check(type == g_currentResultMode.kind && level == g_selectedLevelId, "the setup takes up the match that was played");
    return MOTECH_OK;
}

bool Rotation_Runs(void);
bool Rotation_Runs(void) {
    return g_log.cup == 99;
}

bool Rotation_Leads(void);
bool Rotation_Leads(void) {
    return Rotation_Runs();
}

void Rotation_End(void);
void Rotation_End(void) {
    g_log.cup = -1;
}

int Menu_IsQuickmatchMatch(void) {
    return g_log.quick;
}

int Menu_ResolveMatchExitScreen(int screen) {
    g_log.exit_from = screen;
    return screen;
}

int G_MenuOpenCharacterSelect(void) {
    g_log.character_pick++;
    return MOTECH_OK;
}

s32 Frontend_GetMatchEndReason(void) {
    return g_log.reason;
}

Preset *Achieve_CopyPreset(s32 key, s32 row, s32 column);
Preset *Achieve_CopyPreset(s32 key, s32 row, s32 column) {
    (void)key;
    g_preset_row = row;
    g_preset_column = column;
    return g_preset;
}

void Fixture_Match(ResultsGoal goal, int poison) {
    g_log = (FixtureLog){.top = NO_SCREEN, .cup = 99, .reason = MATCH_END_TIME_UP};
    g_preset = nullptr;
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    Player_InitializeProfiles();

    memset(&g_gameSettings, poison, sizeof g_gameSettings);
    memset(&g_gameSettings.counters, 0, sizeof g_gameSettings.counters);
    g_gameSettings.controllerMode = 0;
    g_gameSettings.laps = 10;
    g_gameSettings.players = 20;
    for (int slot = 0; slot < SLOTS; slot++) {
        g_gameSettings.playerSettings[slot].enabled = 0;
        g_gameSettings.playerSettings[slot].look = 0;
        memset(g_gameSettings.playerSettings[slot].packWeapons, 0, sizeof g_gameSettings.playerSettings[slot].packWeapons);
        g_playerCountedShots[slot] = 0;
        g_playerHitCounts[slot] = 0;
    }
    memset(&g_currentResultMode, poison, sizeof g_currentResultMode);
    g_currentResultMode.kind = goal;
    memset(g_world.resources.levelNameBuffer, poison, sizeof g_world.resources.levelNameBuffer);
    Test_Text((char *)g_world.resources.levelNameBuffer, sizeof g_world.resources.levelNameBuffer,
              "Bomb Shelter");
    g_selectedLevelId = ARENA;
}

/**
 * Sets every field of a record that the results read.
 * @param slot The settings slot.
 * @param frags The frags.
 * @return The record.
 */
static Shared_PlayerSettingsRecord *seat(int slot, int frags) {
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
    record->enabled = 1;
    record->character = 0;
    record->controlMode = 0;
    record->rank = NO_TEAM;
    record->score = (s16)frags;
    record->total = 0;
    record->unknown02 = 0;
    record->resultScore = 0;
    record->resultAlternate = 0;
    record->rewardStatistic = 0;
    g_playerCountedShots[slot] = SHOTS;
    return record;
}

Shared_PlayerSettingsRecord *Fixture_Human(int slot, const char *name, int frags) {
    Shared_PlayerSettingsRecord *record = seat(slot, frags);
    record->locked = 0;
    const size_t length = strlen(name);
    Test_Check(length <= sizeof g_localPlayerProfiles[slot].name,
               "a profile name holds eight letters");
    memset(g_localPlayerProfiles[slot].name, 0, sizeof g_localPlayerProfiles[slot].name);
    memcpy(g_localPlayerProfiles[slot].name, name, length);
    return record;
}

Shared_PlayerSettingsRecord *Fixture_Bot(int slot, const char *name, int frags) {
    Shared_PlayerSettingsRecord *record = seat(slot, frags);
    record->locked = 1;
    record->rank = BOT_TEAM;
    record->team = 1;
    Test_Text((char *)record->name, sizeof record->name, "%s", name);
    return record;
}

void Fixture_Order(const char *const *names) {
    ResultsView view;
    memset(&view, 0xA5, sizeof view);
    G_ResultsSnapshot(&view);
    int count = 0;
    for (; names[count]; count++) {
        Test_Check(count < view.seats && strcmp(view.seat[count].name, names[count]) == 0,
                   names[count]);
    }
    Test_Check(view.seats == count, "the table holds every player once");
}

const UI_ScreenDef *Fixture_Screen(int owner) {
    if (s_screen_count == 0) {
        UI_ScreensResults();
        UI_ScreensCovers();
    }
    for (int i = 0; i < s_screen_count; i++) {
        if (s_screens[i].owner == owner) {
            return &s_screens[i];
        }
    }
    Test_Check(false, "the screen is registered");
    return nullptr;
}
