/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tabs of the Cheats page walked with the pad through the real screen stack, router and options actions: one for the game
 * and one for each mod, each with its own Unlock All rows. Only the mods and the settings behind the cheats are stand ins. */
#include <stdio.h>
#include <string.h>

#include "../test_menu_steps.h"
#include "motech/config.h"
#include "motech/console.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "test_check.h"
#include "ui/screens/options_rows.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

enum { PAGE_CHEATS = 20032, SETTLE_TICKS = 200, MODS = 3 };

static const char *const k_titles[MODS] = {"First Pack", "A Pack With A Very Long Title", "Third"};
/* The first mod has both switches, the second allows none for its weapons, the third is open as a whole. */
static Pack_Switch s_switch[MODS][PACK_LIST_COUNT] = {
    {[PACK_LIST_CHARACTERS] = PACK_SWITCH_ON, [PACK_LIST_WEAPONS] = PACK_SWITCH_ON},
    {[PACK_LIST_CHARACTERS] = PACK_SWITCH_ON},
    {[PACK_LIST_WEAPONS] = PACK_SWITCH_OPEN},
};
static int s_mods = MODS;

static int mod_count(void) { return s_mods; }
static const char *mod_title(int mod) { return k_titles[mod]; }
static Pack_Switch mod_state(int mod, Pack_List list) { return s_switch[mod][list]; }
static int mod_set(int mod, Pack_List list, bool on) {
    s_switch[mod][list] = on ? PACK_SWITCH_ON : PACK_SWITCH_OFF;
    return MOTECH_OK;
}

static int no_cheat(int index) {
    (void)index;
    return 0;
}
static void no_cheat_set(int index, int on) {
    (void)index;
    (void)on;
}
static void no_outputs(OptOutputs *out) { (void)out; }
static const char *no_credits(int index) {
    (void)index;
    return nullptr;
}
static MoTechAudioOptions *no_audio(void) { return nullptr; }
static bool controls_reset(void) { return true; }

static void settle(void) {
    int events = 0;
    for (int i = 0; i < SETTLE_TICKS; ++i)
        UI_SceneStep(MENU_STEP, &events);
    Test_Check(UI_SceneSettled(UI_LAYER_MENU), "the screen change ends");
}

static void press(MwuiInput input) { Test_Check(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK, "the menu takes the input"); }

/** Finds a node of the page as it is built now, by its words. */
static const MwuiNode *shown(const char *words) {
    int focus = 0;
    const MwuiNode *root = Options_PageBuild(Options_PageFind(PAGE_CHEATS), &focus);
    Test_Check(root != nullptr, "the page builds");
    for (int i = 0; i < root->child_count; ++i)
        if (root->children[i].text_key && !strcmp(root->children[i].text_key, words))
            return &root->children[i];
    return nullptr;
}

/** Puts the cursor on a row that shows. */
static void walk_to(const char *words) {
    const MwuiNode *node = shown(words);
    Test_Check(node && !node->disabled, words);
    const int id = node->id;
    for (int i = 0; i < OPT_MAX_ROWS; ++i)
        press(MWUI_IN_DOWN);
    for (int i = 0; i < OPT_MAX_ROWS && UI_SceneFocus(UI_LAYER_MENU) != id; ++i)
        press(MWUI_IN_UP);
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == id, words);
}

/** Checks the value a mod row reads. */
static void reads(const char *words, const char *value) {
    char text[OPT_VALUE_BYTES];
    const MwuiNode *node = shown(words);
    Test_Check(node != nullptr, words);
    const OptRow *row = &Options_PageFind(PAGE_CHEATS)->rows[node->id - 1];
    Test_Check(Options_RowValue(row, text, sizeof text) == MOTECH_OK && !strcmp(text, value), value);
}

static void check_tabs(void) {
    static const char *const names[] = {"TUROK RAGE WARS", "FIRST PACK", "A PACK WITH A VER...", "THIRD"};
    const OptPage *page = Options_PageFind(PAGE_CHEATS);
    Test_Check(Options_TabCount(page) == 1 + MODS, "a tab for the game and one for each mod");
    for (int i = 0; i <= MODS; ++i)
        Test_Check(!strcmp(Options_TabName(page, i), names[i]), names[i]);
    Test_Check(!Options_TabName(page, 1 + MODS) && !Options_TabName(page, -1), "and no other");
    Test_Check(UI_ScreenOpen(PAGE_CHEATS) == MOTECH_OK, "cheats opens");
    settle();
    Test_Check(shown("GO BACK") && UI_SceneFocus(UI_LAYER_MENU) == shown("GO BACK")->id,
               "a tabbed page that opens on its last row keeps doing so");
    Test_Check(shown("TUROK RAGE WARS") && shown("ALL WEAPONS") && shown("UNLOCK ALL TRIALS") && shown("CREDITS"),
               "it opens on the game");
}

/** Each switch of a mod turns alone, on the page that stays open. */
static void check_first_mod(void) {
    walk_to("TUROK RAGE WARS");
    press(MWUI_IN_RIGHT);
    Test_Check(shown("FIRST PACK") && !shown("TUROK RAGE WARS"), "right shows the first mod");
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == OPT_TAB_ID, "the cursor stays on the tabs");
    Test_Check(!shown("ALL WEAPONS") && !shown("UNLOCK ALL TRIALS") && !shown("UNLOCK ALL CHEATS") && !shown("CREDITS"),
               "the rows of the game are gone");
    reads("UNLOCK ALL CHARACTERS", "ON");
    reads("UNLOCK ALL WEAPONS", "ON");
    walk_to("UNLOCK ALL CHARACTERS");
    press(MWUI_IN_ACCEPT);
    reads("UNLOCK ALL CHARACTERS", "OFF");
    reads("UNLOCK ALL WEAPONS", "ON");
    walk_to("UNLOCK ALL WEAPONS");
    press(MWUI_IN_LEFT);
    reads("UNLOCK ALL WEAPONS", "OFF");
    walk_to("UNLOCK ALL CHARACTERS");
    press(MWUI_IN_RIGHT);
    reads("UNLOCK ALL CHARACTERS", "ON");
    reads("UNLOCK ALL WEAPONS", "OFF");
    Test_Check(s_switch[1][PACK_LIST_CHARACTERS] == PACK_SWITCH_ON, "the second mod keeps its own");
}

/** A mod that allows no Unlock All for its weapons has no such row, and one that is open as a whole has a grey one. */
static void check_other_mods(void) {
    const OptPage *page = Options_PageFind(PAGE_CHEATS);
    walk_to("FIRST PACK");
    press(MWUI_IN_RIGHT);
    Test_Check(shown("UNLOCK ALL CHARACTERS") && !shown("UNLOCK ALL WEAPONS"), "a switch that the mod refuses has no row");
    const OptRow *weapons = nullptr;
    for (int i = 0; i < page->count; ++i)
        if (page->rows[i].kind == OPT_ROW_MOD_UNLOCK && page->rows[i].target == PACK_LIST_WEAPONS)
            weapons = &page->rows[i];
    Test_Check(weapons && Options_RowAdjust(weapons, 1) == MOTECH_ERR_UNSUPPORTED &&
                   Options_RowSetLevel(weapons, 1.0f) == MOTECH_ERR_UNSUPPORTED &&
                   s_switch[1][PACK_LIST_WEAPONS] == PACK_SWITCH_NONE,
               "and cannot be turned past the page");
    walk_to("UNLOCK ALL CHARACTERS");
    press(MWUI_IN_ACCEPT);
    Test_Check(s_switch[1][PACK_LIST_CHARACTERS] == PACK_SWITCH_OFF && s_switch[0][PACK_LIST_CHARACTERS] == PACK_SWITCH_ON,
               "its characters turn alone");
    walk_to("A PACK WITH A VER...");
    press(MWUI_IN_RIGHT);
    const MwuiNode *open = shown("UNLOCK ALL WEAPONS");
    Test_Check(open && open->disabled && !shown("UNLOCK ALL CHARACTERS"), "an open list is greyed");
    reads("UNLOCK ALL WEAPONS", "ON");
    Test_Check(Options_RowAdjust(weapons, 1) == MOTECH_ERR_UNSUPPORTED && s_switch[2][PACK_LIST_WEAPONS] == PACK_SWITCH_OPEN,
               "and does not turn");
    walk_to("THIRD");
    press(MWUI_IN_RIGHT);
    Test_Check(shown("TUROK RAGE WARS") != nullptr, "right goes around to the game");
    Test_Check(Options_RowAdjust(weapons, 1) == MOTECH_ERR_UNSUPPORTED, "where no mod row turns");
}

/** The switches of the game are its own settings. */
static void check_game(const MoTechCvarRegistry *cvars) {
    static const char *const names[] = {"g_unlockAllCharacters", "g_unlockAllWeapons", "g_unlockAllTrials"};
    walk_to("UNLOCK ALL WEAPONS");
    press(MWUI_IN_ACCEPT);
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        Test_Check(motech_cvar_find(cvars, names[i])->integer == (i == 1), names[i]);
    Test_Check(s_switch[0][PACK_LIST_WEAPONS] == PACK_SWITCH_OFF, "no mod follows the game");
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
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    MoTechConsole *console = motech_console_create(cvars);
    MoTechConfig *config = console ? motech_config_create(console, cvars, nullptr) : nullptr;
    Test_Check(config != nullptr, "a config over the registry");
    motech_config_set_writer(config, keep_nothing, nullptr);
    const OptBinding binding = {.cvars = cvars,
                                .config = config,
                                .cheat_is_on = no_cheat,
                                .cheat_set = no_cheat_set,
                                .cheat_is_locked = no_cheat,
                                .mods = {mod_count, mod_title, mod_state, mod_set},
                                .outputs = no_outputs,
                                .credits_line = no_credits,
                                .audio = no_audio,
                                .controls_reset = controls_reset};
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the rows bind");
    UI_ScreensOptions();
    check_tabs();
    check_first_mod();
    check_other_mods();
    check_game(cvars);
    s_mods = 0;
    Test_Check(Options_TabCount(Options_PageFind(PAGE_CHEATS)) == 0 && !shown("TUROK RAGE WARS") && shown("ALL WEAPONS"),
               "with no mod the page has no tabs and shows the game");
    UI_ScreenReset();
    motech_config_destroy(config);
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    return 0;
}
