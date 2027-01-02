/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options pages walked with the pad through the real screen stack, router and options actions: Cheats opens on GO BACK,
 * its cursor moves and turns rows, Credits opens and closes, and a turned tab keeps the cursor on the tabs. Only the
 * settings behind the cheats, the outputs and the credits text are stand ins. */
#include <stdio.h>
#include <string.h>

#include "../test_menu_steps.h"
#include "PORT/MENU_SEAM.H"
#include "motech/audio.h"
#include "motech/config.h"
#include "motech/console.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "test_check.h"
#include "ui/screens/options_rows.h"
#include "../test_no_mods.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "qcommon/com_format.h"

enum { PAGE_OPTIONS = 20001, PAGE_VIDEO = 20002, PAGE_GAME = 20005, PAGE_CHEATS = 20032, SETTLE_TICKS = 200 };

static MoTechCvarRegistry *s_cvars;
static int s_cheats[4];

static int cheat_is_on(int index) { return s_cheats[index]; }
static void cheat_set(int index, int on) { s_cheats[index] = on; }
/** Every cheat is locked until UNLOCK ALL CHEATS opens them, as for a player with no achievement. */
static int cheat_is_locked(int index) {
    (void)index;
    return !strcmp(motech_cvar_find(s_cvars, "g_enableAllCheats")->string, "0");
}
static void outputs(OptOutputs *out) {
    out->monitor_count = 1;
    Test_Check(Com_Format(out->monitor[0], sizeof out->monitor[0], "Panel"), "the text fits");
}
static const char *credits_line(int index) {
    static const char *const lines[] = {"TEAM", "ONE", nullptr};
    return lines[index < 2 ? index : 2];
}
/** Stands in for the reset of the binds and the input tuning. */
static bool controls_reset(void) { return true; }

/* The walks open no sound page, so no audio is open. */
static MoTechAudioOptions *no_audio(void) { return nullptr; }

/**
 * Gives the row id of a caption.
 * @param owner Page owner id.
 * @param caption The caption.
 * @return The id, 0 when the page has no such row.
 */
static int id_of(int owner, const char *caption) {
    const OptPage *page = Options_PageFind(owner);
    for (int i = 0; page && i < page->count; ++i)
        if (Options_RowCaption(&page->rows[i]) && !strcmp(Options_RowCaption(&page->rows[i]), caption))
            return i + 1;
    return 0;
}

/** Runs the screen change that is under way to its end. */
static void settle(void) {
    int events = 0;
    for (int i = 0; i < SETTLE_TICKS; ++i)
        UI_SceneStep(MENU_STEP, &events);
    Test_Check(UI_SceneSettled(UI_LAYER_MENU), "the screen change ends");
}

/**
 * Presses one menu input.
 * @param input The input.
 */
static void press(MwuiInput input) { Test_Check(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK, "the menu takes the input"); }

/**
 * Checks the page on top and the row the cursor stands on.
 * @param owner Page owner id.
 * @param id Row id.
 * @param what Description of the check.
 */
static void at(int owner, int id, const char *what) {
    if (UI_ScreenTop(UI_LAYER_MENU) != owner || UI_SceneFocus(UI_LAYER_MENU) != id)
        (void)fprintf(stderr, "page %d row %d, wanted page %d row %d\n", UI_ScreenTop(UI_LAYER_MENU),
                UI_SceneFocus(UI_LAYER_MENU), owner, id);
    Test_Check(id > 0 && UI_ScreenTop(UI_LAYER_MENU) == owner && UI_SceneFocus(UI_LAYER_MENU) == id, what);
}

/** Opens Cheats from Options and walks it with every cheat locked, then open. */
static void check_cheats(void) {
    Test_Check(UI_ScreenOpen(PAGE_OPTIONS) == MOTECH_OK, "options opens");
    settle();
    while (UI_SceneFocus(UI_LAYER_MENU) != id_of(PAGE_OPTIONS, "CHEATS"))
        press(MWUI_IN_DOWN);
    press(MWUI_IN_ACCEPT);
    settle();
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "GO BACK"), "cheats opens on GO BACK");
    press(MWUI_IN_DOWN);
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "GO BACK"), "down from the last row stays");
    press(MWUI_IN_UP);
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "CREDITS"), "up reaches CREDITS");
    press(MWUI_IN_UP);
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "UNLOCK ALL TRIALS"), "up reaches UNLOCK ALL TRIALS");
    press(MWUI_IN_UP);
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "UNLOCK ALL WEAPONS"), "up reaches UNLOCK ALL WEAPONS");
    press(MWUI_IN_UP);
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "UNLOCK ALL CHARACTERS"), "up reaches UNLOCK ALL CHARACTERS");
    press(MWUI_IN_UP);
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "UNLOCK ALL CHEATS"), "up reaches UNLOCK ALL CHEATS");
    press(MWUI_IN_UP);
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "UNLOCK ALL CHEATS"), "a locked cheat takes no cursor");

    press(MWUI_IN_ACCEPT);
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "UNLOCK ALL CHEATS"), "a turned toggle keeps the cursor");
    Test_Check(!cheat_is_locked(0), "accept turns UNLOCK ALL CHEATS on");
    static const char *const cheats[] = {"EXTRA MODES", "UNLIMITED AMMO", "ALL WEAPONS", "ALL CHARACTERS"};
    static const int indices[] = {3, 2, 1, 0};
    for (int i = 0; i < 4; ++i) {
        press(MWUI_IN_UP);
        at(PAGE_CHEATS, id_of(PAGE_CHEATS, cheats[i]), "up reaches each open cheat");
        press(i % 2 != 0 ?MWUI_IN_RIGHT : MWUI_IN_ACCEPT);
        at(PAGE_CHEATS, id_of(PAGE_CHEATS, cheats[i]), "a turned cheat keeps the cursor");
        Test_Check(s_cheats[indices[i]] == 1, "accept and right turn the cheat on");
    }
    press(MWUI_IN_DOWN);
    at(PAGE_CHEATS, id_of(PAGE_CHEATS, "ALL WEAPONS"), "down leaves ALL CHARACTERS");
}

/** Opens Credits from Cheats. */
static void check_credits(void) {
    while (UI_SceneFocus(UI_LAYER_MENU) != id_of(PAGE_CHEATS, "CREDITS"))
        press(MWUI_IN_DOWN);
    press(MWUI_IN_ACCEPT);
    settle();
    at(OPT_PAGE_CREDITS, id_of(OPT_PAGE_CREDITS, "GO BACK"), "credits opens on GO BACK");
    UI_ScreenReset();
}

/**
 * Turns the tabs of a page all the way round and checks that the cursor stays on them.
 * @param owner Page owner id.
 */
static void check_tabs(int owner) {
    const OptPage *page = Options_PageFind(owner);
    Options_TabReset(page);
    Test_Check(UI_ScreenOpen(owner) == MOTECH_OK, "the tabbed page opens");
    settle();
    at(owner, OPT_TAB_ID, "a tabbed page opens on the tabs");
    press(MWUI_IN_UP);
    at(owner, OPT_TAB_ID, "up from the tabs stays");
    for (int i = 0; i < page->tab_count; ++i) {
        press(MWUI_IN_RIGHT);
        at(owner, OPT_TAB_ID, "right turns the tab and keeps the cursor on it");
    }
    press(MWUI_IN_LEFT);
    at(owner, OPT_TAB_ID, "left turns the tab and keeps the cursor on it");
    press(MWUI_IN_ACCEPT);
    at(owner, OPT_TAB_ID, "accept turns the tab and keeps the cursor on it");
    UI_ScreenReset();
}

/** Walks to the reset of every setting: the question opens on CANCEL, which keeps them, and YES writes them. */
static void check_n64_reset(void) {
    enum { QUIRKS = 5 }; /* the rows above the reset */
    Options_TabReset(Options_PageFind(PAGE_GAME));
    Test_Check(UI_ScreenOpen(PAGE_GAME) == MOTECH_OK, "game opens");
    settle();
    at(PAGE_GAME, OPT_TAB_ID, "game opens on the tabs");
    press(MWUI_IN_RIGHT);
    press(MWUI_IN_RIGHT);
    press(MWUI_IN_DOWN);
    at(PAGE_GAME, id_of(PAGE_GAME, "ORIGINAL FRAG TAG BUG"), "the N64 Options tab starts with the quirks");
    for (int i = 0; i < QUIRKS; ++i)
        press(MWUI_IN_DOWN);
    at(PAGE_GAME, id_of(PAGE_GAME, "RESET TO N64 EXPERIENCE"), "the reset stands under them");
    press(MWUI_IN_DOWN);
    at(PAGE_GAME, id_of(PAGE_GAME, "GO BACK"), "right above GO BACK");
    press(MWUI_IN_UP);
    press(MWUI_IN_ACCEPT);
    settle();
    at(OPT_PAGE_N64_RESET, id_of(OPT_PAGE_N64_RESET, "CANCEL"), "the question opens on CANCEL");
    press(MWUI_IN_ACCEPT);
    settle();
    at(PAGE_GAME, OPT_TAB_ID, "CANCEL goes back to the tabs");
    Test_Check(!strcmp(motech_cvar_find(s_cvars, "r_fog")->string, "2"), "and keeps the settings");
    press(MWUI_IN_DOWN);
    at(PAGE_GAME, id_of(PAGE_GAME, "ORIGINAL FRAG TAG BUG"), "of the N64 Options tab");
    for (int i = 0; i < QUIRKS; ++i)
        press(MWUI_IN_DOWN);
    press(MWUI_IN_ACCEPT);
    settle();
    press(MWUI_IN_UP);
    at(OPT_PAGE_N64_RESET, id_of(OPT_PAGE_N64_RESET, "YES, RESET TO N64"), "up reaches YES");
    press(MWUI_IN_ACCEPT);
    settle();
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == PAGE_GAME, "YES closes the question");
    Test_Check(!strcmp(motech_cvar_find(s_cvars, "r_fog")->string, "1") &&
                   !strcmp(motech_cvar_find(s_cvars, "g_flyoverRun")->string, "1") &&
                   !strcmp(motech_cvar_find(s_cvars, "g_botRapidSwap")->string, "1"),
               "and writes the settings of the console");
    UI_ScreenReset();
}

/** Takes the saved config and keeps no file. */
static int keep_nothing(void *user, const char *path, const char *text, size_t size) {
    (void)user;
    (void)path;
    (void)text;
    (void)size;
    return MOTECH_OK;
}

int main(void) {
    s_cvars = motech_cvar_registry_create();
    Test_Check(Sys_CvarsRegister(s_cvars) == MOTECH_OK, "the cvar table registers");
    MoTechConsole *console = motech_console_create(s_cvars);
    MoTechConfig *config = console ? motech_config_create(console, s_cvars, nullptr) : nullptr;
    Test_Check(config != nullptr, "a config over the registry");
    motech_config_set_writer(config, keep_nothing, nullptr);
    const OptBinding binding = {.cvars = s_cvars,
                                .config = config,
                                .cheat_is_on = cheat_is_on,
                                .cheat_set = cheat_set,
                                .cheat_is_locked = cheat_is_locked,
                                .mods = TEST_NO_MODS,
                                .outputs = outputs,
                                .credits_line = credits_line,
                                .audio = no_audio,
                                .controls_reset = controls_reset};
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the rows bind");
    UI_ScreensOptions();
    check_cheats();
    check_credits();
    check_tabs(PAGE_VIDEO);
    check_tabs(PAGE_GAME);
    check_n64_reset();
    Test_Check(!strcmp(motech_cvar_find(s_cvars, "r_brightness")->string, "50"), "turning tabs leaves the brightness alone");
    motech_config_destroy(config);
    motech_console_destroy(console);
    motech_cvar_registry_destroy(s_cvars);
    return 0;
}
