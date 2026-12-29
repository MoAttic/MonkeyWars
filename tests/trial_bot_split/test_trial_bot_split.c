/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The split screen of a two player Trial with a bot partner: on from the start, off by the option, and no change to people,
 * to the ally of a run or to a partner mark left from another play mode. */
#include <string.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/TRIAL_PARTNER.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"

/** Seats a person in the first seat and a second fighter of a kind beside them. */
static void seat_pair(int mode, int partner, int bot) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.controllerMode = (u8)mode;
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[1].enabled = 1;
    g_gameSettings.playerSettings[1].locked = (u8)bot;
    g_gameSettings.playerSettings[1].partner = (u8)partner;
}

/** Applies the option and reads whether the second seat has a view of its own. */
static int second_watched(void) {
    TrialsFlow_ViewPartners();
    Test_Check(g_gameSettings.playerSettings[0].watched == 0, "the person in the first seat is left alone");
    return g_gameSettings.playerSettings[1].watched;
}

static void chosen_partner(MoTechCvarRegistry *cvars) {
    static const int modes[] = {PARTNER_MODE_TWO_PLAYER, PARTNER_MODE_RUN};
    for (size_t i = 0; i < sizeof modes / sizeof *modes; i++) {
        seat_pair(modes[i], PARTNER_CHOSEN, 1);
        Test_Check(second_watched() == 1, "the split screen is on from the start");
        Test_Check(motech_cvar_set(cvars, "g_trialBotSplit", "0") == MOTECH_OK && second_watched() == 0,
                   "off leaves the screen to the person at once");
        Test_Check(motech_cvar_set(cvars, "g_trialBotSplit", "1") == MOTECH_OK && second_watched() == 1,
                   "and on brings the partner back at once");
    }
}

static void others(MoTechCvarRegistry *cvars) {
    static const char *const values[] = {"1", "0"};
    for (size_t i = 0; i < sizeof values / sizeof *values; i++) {
        Test_Check(motech_cvar_set(cvars, "g_trialBotSplit", values[i]) == MOTECH_OK, "the option sets");
        seat_pair(PARTNER_MODE_RUN, PARTNER_NONE, 0);
        Test_Check(second_watched() == 0, "a second person is left alone");
        seat_pair(PARTNER_MODE_RUN, PARTNER_ALLY, 1);
        Test_Check(second_watched() == 0, "the ally of a run has no view");
        seat_pair(0, PARTNER_CHOSEN, 1);
        g_gameSettings.playerSettings[1].watched = 1;
        Test_Check(second_watched() == 1, "a bot of another play mode keeps its view");
    }
}

int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the option table registers");
    Sys_EngineBind(engine);
    chosen_partner(motech_engine_cvars(engine));
    others(motech_engine_cvars(engine));
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    return 0;
}
