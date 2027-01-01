/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A won trial is recorded in the profile of its player as the cartridge records it, the player goes back to the card it came
 * from, and leaving the results ends the match and opens the trial map. The real game records. The card, the teardown of the
 * match, the sound and the screen stack are stand ins that note their calls. */
#include <string.h>

#include "../test_menu_steps.h"
#include "ACHIEVE/ACHIEVE_OPENRESULTSFRONTEND.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "input/in_pakfmt.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/results_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include <math.h>


extern void Player_InitializeProfiles(void);
extern void G_ResultsFrameTick(double seconds);

enum { MAP = 10, CHARACTER_SELECT = 7, MAIN_MENU = 3, SEATS = 4 };

static int s_saves, s_save_slot, s_save_profile, s_save_status, s_releases, s_selects, s_top, s_closed;
static Profile s_saved;
static Preset s_preset;

int Pak_PlayerSave(int slot, int profile, const uint8_t record[IN_PAKFMT_PROFILE_BYTES])
{
    s_saves++;
    s_save_slot = slot;
    s_save_profile = profile;
    memcpy(&s_saved, record, sizeof s_saved);
    return s_save_status;
}

void G_PauseReleaseMatch(void)
{
    s_releases++;
}

int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice)
{
    (void)cue;
    (void)source;
    (void)voice;
    return MOTECH_OK;
}

int UI_ScreenTop(int layer)
{
    return layer == UI_LAYER_MENU ? s_top : -1;
}

int UI_ScreenOpen(int owner)
{
    s_top = owner;
    return MOTECH_OK;
}

int UI_ScreenClose(int owner)
{
    s_closed = owner;
    if (owner == s_top) {
        s_top = -1;
    }
    return MOTECH_OK;
}

int UI_ScreenCut(int owner, UI_CutHow how)
{
    (void)owner;
    (void)how;
    return MOTECH_OK;
}

int UI_ScreenRefresh(int owner)
{
    (void)owner;
    return MOTECH_OK;
}

void UI_SceneRaise(int layer, int events)
{
    (void)layer;
    (void)events;
}

/** The sweep out of the match results ends at once. No trial of this test is left that way. */
int G_PauseSweep(MenuSweep sweep, PauseArrival *arrival)
{
    (void)sweep;
    return arrival();
}

/** Ends the trial and steps the sweep over it until the results page opens. */
static void open_results(void)
{
    Achieve_OpenResultsFrontend();
    Test_Check(s_top != RESULTS_OWNER_PREVIEW, "no page opens under the sweep");
    for (int frame = 0; frame < SWEEP_STEPS(MENU_SWEEP_MATCH); frame++)
        G_ResultsFrameTick(MENU_STEP);
}

int G_MenuOpenCharacterSelect(void)
{
    s_selects++;
    return UI_ScreenOpen(CHARACTER_SELECT);
}

static bool bit(const u8 *bits, int index)
{
    return ((unsigned)bits[index / 8] >> (unsigned)(index % 8) & 1U) != 0;
}

/** A won trial with a player of a card in the first seat: card slot 2, profile 1. */
static void won(int mode, int level)
{
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&s_preset, 0, sizeof s_preset);
    Player_InitializeProfiles();
    g_gameSettings.controllerMode = (u8)mode;
    g_gameSettings.counters.humanWon = 1;
    g_gameSettings.playerSettings[0].enabled = 1;
    g_selectedLevelId = level;
    g_currentStagePreset = &s_preset;
    g_localPlayerProfiles[0].player = 2;
    g_localPlayerProfiles[0].owner = 1;
    s_saves = 0;
    s_save_status = MOTECH_OK;
}

int main(void)
{
    const Profile *player = &g_localPlayerProfiles[0];

    won(1, 6);
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && bit(player->levelFlags[0], 6) && !bit(player->levelFlags[1], 6),
               "a won trial is finished in the one player bank");
    Test_Check(bit(player->slotLevels[player->slot], 6), "its reward is taken");
    Test_Check(s_saves == 1 && s_save_slot == 2 && s_save_profile == 1 && bit(s_saved.levelFlags[0], 6),
               "the player goes back to the slot and profile it came from with the trial finished");
    const TrialOutcome *gave = Achieve_TrialOutcome();
    Test_Check(!gave->failed && !gave->repeated && gave->player == 0 && gave->badge == -1 && gave->unlocked == -1,
               "the results learn what the trial gave");
    s_preset.recorded = 1;
    const unsigned first = gave->serial;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && gave->repeated && gave->reward == -1 && gave->serial != first,
               "a trial won again says its reward was taken before and gives none");
    Test_Check(strcmp(Achieve_SaveText(), "PLAYER SAVED") == 0, "the results say the player is saved");

    s_save_status = MOTECH_ERR_CONTRACT;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_ERR_CONTRACT &&
                   strcmp(Achieve_SaveText(), "THE PLAYER COULD NOT BE SAVED") == 0,
               "a refused card is reported and shown");

    won(1, 6);
    g_gameSettings.counters.humanWon = 0;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && !bit(player->levelFlags[0], 6) && s_saves == 0 &&
                   Achieve_SaveText()[0] == '\0',
               "a lost trial records and saves nothing");
    Test_Check(Achieve_TrialOutcome()->failed && Achieve_TrialOutcome()->reward == -1, "and its results say it failed");
    won(0, 6);
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && s_saves == 0, "a match that is no trial saves nothing by itself");
    Test_Check(Achieve_SavePlayers() == MOTECH_OK && s_saves == 1 && s_save_slot == 2 && s_save_profile == 1 &&
                   strcmp(Achieve_SaveText(), "PLAYER SAVED") == 0,
               "the save after a match writes the player back to its card");
    g_localPlayerProfiles[0].fresh = 1;
    Test_Check(Achieve_SavePlayers() == MOTECH_OK && s_saves == 1, "a player made for the visit has no card");
    g_localPlayerProfiles[0].fresh = 0;
    g_gameSettings.playerSettings[0].locked = 1;
    Test_Check(Achieve_SavePlayers() == MOTECH_OK && s_saves == 1, "a bot has no card");
    won(1, 6);
    g_localPlayerProfiles[0].fresh = 1;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && bit(player->levelFlags[0], 6) && s_saves == 0,
               "a player with no card keeps the trial for the visit and touches no card");

    won(1, 4);
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && bit(player->achievementFlags, 45) && bit(s_saved.achievementFlags, 45),
               "the Bastille trial gives its badge and saves it");
    Test_Check(Achieve_TrialOutcome()->badge == 45, "the results show the new badge");

    won(1, 35);
    g_localPlayerProfiles[0].levelFlags[0][0] = 0xFF;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && player->levelFlags[0][0] == 0 && player->levelFlags[0][4] == 0 &&
                   bit(player->kindFlags, 0) && bit(&player->achievementFlags[7], 17),
               "the last trial finishes the character, opens the next one and starts the ladder over");

    won(2, 9);
    g_gameSettings.playerSettings[1].enabled = 1;
    g_gameSettings.playerSettings[2].enabled = 1;
    g_gameSettings.playerSettings[2].locked = 1;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK, "a two player trial is recorded");
    for (int seat = 0; seat < SEATS; ++seat)
        Test_Check(bit(g_localPlayerProfiles[seat].levelFlags[1], 9) == (seat < 2) &&
                       bit(&g_localPlayerProfiles[seat].trackFlags, 1) == (seat < 2),
                   "both humans finish the two player trial and its boss, the bot and the empty seat do not");
    Test_Check(s_saves == 1 && bit(s_saved.levelFlags[1], 9), "only the player of a card is saved");

    won(2, 9);
    g_gameSettings.counters.humanWon = 0;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && Achieve_TrialOutcome()->failed && s_saves == 1 &&
                   !bit(player->levelFlags[1], 9) && strcmp(Achieve_SaveText(), "PLAYER SAVED") == 0,
               "a lost trial of two players finishes nothing and saves their numbers");
    for (int mode = 3; mode <= 4; mode++) {
        won(mode, 6);
        (void)Achieve_RecordTrialResult();
        const int kept = s_saves;
        won(mode, 6);
        g_gameSettings.counters.humanWon = 0;
        Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && s_saves == 0, "a lost Time Trial or Frag Fest saves nothing");
        Test_Check(mode == 3 || kept == 1, "and a won Frag Fest saves by itself");
    }

    /* The results open on the recorded trial. CONTINUE opens the map, QUIT and back the main menu, and each ends the match. */
    static const struct {
        MwuiAction action;
        int next;
    } leave[] = {{{.kind = MWUI_ACT_ACTIVATE, .id = RESULTS_ROW_CONTINUE}, MAP},
                 {{.kind = MWUI_ACT_ACTIVATE, .id = RESULTS_ROW_QUIT}, MAIN_MENU},
                 {{.kind = MWUI_ACT_BACK}, MAIN_MENU}};
    for (size_t i = 0; i < sizeof leave / sizeof leave[0]; ++i) {
        won(1, 6);
        s_top = -1;
        s_releases = 0;
        open_results();
        Test_Check(s_top == RESULTS_OWNER_PREVIEW && s_saves == 1 && s_releases == 0, "the results open on a saved trial");
        Test_Check(G_MenuResultsAction(RESULTS_OWNER_PREVIEW, &leave[i].action) == MOTECH_OK && s_closed == RESULTS_OWNER_PREVIEW &&
                       s_top == leave[i].next && s_releases == 1 && s_saves == 1,
                   "leaving the results ends the match and opens the place of the button");
    }
    won(1, 35);
    s_top = -1;
    open_results();
    Test_Check(G_MenuResultsAction(RESULTS_OWNER_PREVIEW, &leave[0].action) == MOTECH_OK && s_top == CHARACTER_SELECT && s_selects == 1,
               "the last trial leads to character select");
    static const int strangers[] = {RESULTS_ROW_REMATCH, RESULTS_ROW_NEXT, RESULTS_ROW_ARENAS};
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++) {
        won(1, 6);
        s_top = -1;
        s_releases = 0;
        open_results();
        const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = strangers[i]};
        Test_Check(G_MenuResultsAction(RESULTS_OWNER_PREVIEW, &action) == MOTECH_ERR_NOT_FOUND && s_releases == 0,
                   "a trial has no button of a match");
    }
    return 0;
}
