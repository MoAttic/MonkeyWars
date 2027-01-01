/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The intro of a new climb of The Netherscape. The real screen registry, menu router, screen sounds, run and save are the
 * game's. The data of the fighters and of the map is faked, and character select only counts that it was asked for. */
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/QUICKMATCH.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/menu_transition.h"
#include "ui/mwui_input.h"
#include "ui/screens.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

#include <stdio.h>
#include <string.h>

extern void Player_InitializeProfiles(void);

enum { CUES = 64, FIGHTER = 5, SETTLE_STEPS = 180 };

static uint32_t s_cues[CUES];
static int s_cue_count, s_selects, s_select_status;

/* ---- the seams ------------------------------------------------------------------------------------------------------ */

int G_MenuOpenCharacterSelect(void) {
    s_selects++;
    return s_select_status;
}

/** Every fighter owns the war hammer, the Mag 60, the Grenades and the Boomerang. */
struct Model *Scene_FindActorDefinition(void *world, s32 kind, s32 character) {
    static struct Model model;
    static const s32 slots[8] = {WEAPON_MODEL_ID_BASE, WEAPON_MODEL_ID_BASE + 3, WEAPON_MODEL_ID_BASE + 10, WEAPON_MODEL_ID_BASE + 1};
    (void)world, (void)kind, (void)character;
    memcpy(model.slots, slots, sizeof slots);
    return &model;
}
void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity) {
    (void)world;
    Com_Text(name, (size_t)capacity, "level %d", (int)level);
}
int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons) {
    (void)player, (void)weapons_out, (void)max_weapons;
    return 0;
}

/* ---- the helpers ---------------------------------------------------------------------------------------------------- */

static int record(uint32_t cue) {
    Test_Check(s_cue_count < CUES, "the test has room for every cue");
    s_cues[s_cue_count++] = cue;
    return MOTECH_OK;
}

/** Runs the menus until every animation has ended. */
static void settle(void) {
    for (int i = 0; i < SETTLE_STEPS; i++) {
        Test_Check(UI_ScreenStep(1.0 / 60.0, record) == MOTECH_OK, "the menus step");
    }
}

static int heard(MenuSound sound) {
    int count = 0;
    for (int i = 0; i < s_cue_count; i++) {
        count += s_cues[i] == (uint32_t)sound;
    }
    return count;
}

static int top(void) { return UI_ScreenTop(UI_LAYER_MENU); }

/** Takes every screen down and chooses the Trial of a map in a play mode. */
static void fresh(const char *graph, int mode) {
    UI_ScreenReset();
    UI_SceneClearAll();
    g_gameSettings.controllerMode = (u8)mode;
    UI_SelectStateGet()->trial.campaign = (TrialsCampaign){.seats = 2};
    Com_Text(UI_SelectStateGet()->trial.campaign.graph, TRIALS_KEY_BYTES, "%s", graph);
    s_cue_count = s_selects = 0;
    s_select_status = MOTECH_OK;
}

/** Opens the intro as a new climb does and lets it stand. */
static void open_intro(void) {
    fresh(TRIALS_ENDLESS_KEY, PLAY_MODE_TRIALS_GRAPH);
    Test_Check(TrialsFlow_Enter() == MOTECH_OK && top() == TRIALS_OWNER_INTRO, "a new climb opens the intro");
    settle();
}

static int choose(int owner, int id) {
    const MwuiAction action = {.kind = MWUI_ACT_ACTIVATE, .id = id};
    return G_MenuAction(owner, &action);
}

/* ---- the cases ------------------------------------------------------------------------------------------------------ */

static void a_new_climb_shows_and_sounds(void) {
    open_intro();
    Test_Check(s_selects == 0, "character select waits behind the intro");
    Test_Check(heard(MENU_SOUND_LAND) == 1, "the steel lands with cue 3705 as the page appears");
    Test_Check(heard(MENU_SOUND_WHOOSH) == 0, "the sweep waits for the press");
}

static void accept_and_back_move_on(void) {
    static const MwuiInput inputs[] = {MWUI_IN_ACCEPT, MWUI_IN_BACK};
    for (size_t i = 0; i < sizeof inputs / sizeof inputs[0]; i++) {
        open_intro();
        Test_Check(UI_ScreenInput(inputs[i], 0, 0.0f, 0.0f) == MOTECH_OK, "the press is read");
        Test_Check(s_selects == 1 && top() != TRIALS_OWNER_INTRO, "one press leads to character select");
        settle();
        Test_Check(heard(MENU_SOUND_WHOOSH) == 1, "the sweep sounds with cue 3715 as the page is left");
    }
    open_intro();
    s_select_status = MOTECH_ERR_CONTRACT;
    Test_Check(choose(TRIALS_OWNER_INTRO, TRIALS_ID_OK) == MOTECH_ERR_CONTRACT && top() == TRIALS_OWNER_INTRO,
               "the intro stays when character select refuses");
}

static void any_button_moves_on(void) {
    Test_Check(screen_accepts_any_button(TRIALS_OWNER_INTRO, TRIALS_OWNER_INTRO, true, false), "a spare button moves the intro on");
    Test_Check(!screen_accepts_any_button(TRIALS_OWNER_INTRO, TRIALS_OWNER_INTRO, true, true), "an accept is not sent twice");
    Test_Check(!screen_accepts_any_button(TRIALS_OWNER_INTRO, -1, true, false), "a back that left the intro is spent");
    Test_Check(!screen_accepts_any_button(-1, TRIALS_OWNER_INTRO, true, false), "the press that opened the intro is spent");
    Test_Check(!screen_accepts_any_button(TRIALS_OWNER_INTRO, TRIALS_OWNER_INTRO, false, false), "no button, no accept");
    Test_Check(screen_accepts_any_button(TITLE_OWNER_PRESS, TITLE_OWNER_PRESS, true, false), "Press Any Button still takes any");
    Test_Check(screen_accepts_any_button(PAUSE_SCREEN_START, PAUSE_SCREEN_START, true, false), "and so does the match entry screen");
    Test_Check(!screen_accepts_any_button(TRIALS_OWNER_CATALOG, TRIALS_OWNER_CATALOG, true, false), "the Trials map does not");
}

/** Keeps a climb in the save of the first player, as character select does. */
static void keep_a_climb(void) {
    fresh(TRIALS_ENDLESS_KEY, PLAY_MODE_TRIALS_GRAPH);
    memset(g_gameSettings.playerSettings, 0, sizeof g_gameSettings.playerSettings);
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[0].character = FIGHTER;
    Test_Check(TrialsFlow_Begin() == MOTECH_OK, "a climb is kept");
}

static void continue_skips_and_new_game_shows(void) {
    keep_a_climb();
    fresh(TRIALS_ENDLESS_KEY, PLAY_MODE_TRIALS_GRAPH);
    Test_Check(TrialsFlow_Enter() == MOTECH_OK && top() == TITLE_OWNER_NEW_GAME, "a kept climb asks first");
    Test_Check(choose(TITLE_OWNER_NEW_GAME, TITLE_ID_NEW_CONTINUE) == MOTECH_OK && top() == TRIALS_OWNER_CATALOG,
               "Continue goes to the map with no intro");
    Test_Check(s_selects == 0, "and with no character select");

    fresh(TRIALS_ENDLESS_KEY, PLAY_MODE_TRIALS_GRAPH);
    Test_Check(TrialsFlow_Enter() == MOTECH_OK && top() == TITLE_OWNER_NEW_GAME, "the kept climb asks again");
    Test_Check(choose(TITLE_OWNER_NEW_GAME, TITLE_ID_NEW_GAME) == MOTECH_OK && top() == TITLE_OWNER_PAIR && s_selects == 0,
               "New Run over a kept climb asks first");
    Test_Check(choose(TITLE_OWNER_PAIR, TITLE_ID_PAIR_KEEP) == MOTECH_OK && top() == TITLE_OWNER_NEW_GAME, "No goes back to the page");
    Test_Check(choose(TITLE_OWNER_NEW_GAME, TITLE_ID_NEW_GAME) == MOTECH_OK &&
                   choose(TITLE_OWNER_PAIR, TITLE_ID_PAIR_RESET) == MOTECH_OK && top() == TRIALS_OWNER_INTRO && s_selects == 0,
               "Yes shows the intro");
    Test_Check(TrialsFlow_HasRun(&UI_SelectStateGet()->trial.campaign), "and the kept climb stays until the new one begins");

    fresh(TRIALS_ENDLESS_KEY, PLAY_MODE_TRIALS_GRAPH);
    Test_Check(TrialsFlow_Enter() == MOTECH_OK && choose(TITLE_OWNER_NEW_GAME, TITLE_ID_NEW_BACK) == MOTECH_OK && top() == TITLE_OWNER_MAIN,
               "Go Back leads to the main menu");
}

static void trials_never_show_it(void) {
    fresh("fixture:gauntlet", PLAY_MODE_TRIALS_GRAPH);
    Test_Check(TrialsFlow_NewRun() == MOTECH_OK && s_selects == 1 && top() != TRIALS_OWNER_INTRO,
               "the run of a pack map goes to character select");
    for (int players = 1; players <= 2; players++) {
        fresh("", players);
        Test_Check(UI_ScreenOpen(TITLE_OWNER_NEW_GAME) == MOTECH_OK, "the new game page of a Trial opens");
        Test_Check(choose(TITLE_OWNER_NEW_GAME, TITLE_ID_NEW_GAME) == MOTECH_OK && s_selects == 1 && top() != TRIALS_OWNER_INTRO,
                   "New Game of the Trials of The Arena goes to character select");
    }
}

/**
 * Runs the tests.
 * @return 0 when every test passes.
 */
int main(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options a run reads");
    Sys_EngineBind(engine);
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), "g_rngSeed", "7") == MOTECH_OK, "the seed is pinned");
    Player_InitializeProfiles();
    g_localPlayerProfiles[0].player = -1; /* no card, so the save stays in memory */
    g_localPlayerProfiles[1].player = -1;
    UI_ScreensRegisterAll();
    a_new_climb_shows_and_sounds();
    accept_and_back_move_on();
    any_button_moves_on();
    continue_skips_and_new_game_shows();
    trials_never_show_it();
    UI_ScreenReset();
    TrialsFlow_Shutdown();
    motech_engine_destroy(engine);
    puts("netherscape_intro: ok");
    return 0;
}
