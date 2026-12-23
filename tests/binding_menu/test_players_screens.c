/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The player, bindings, input device and assignment screens: every definition registers and passes the registry
 * check, every tree builds, every text and value key has words, every focusable id is unique and the focus starts on a row.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_control_labels.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "ui/binding_menu.h"
#include "ui/screens/players_state.h"

/**
 * Counts the focusable nodes of a tree and checks the words of every node.
 * @param def The screen definition that gives the words.
 * @param node The node to walk.
 * @param seen Bitmap of the ids met, one bit per id below 128.
 * @param focusable Receives the count of focusable nodes added.
 * @return True when every key has words and no focusable id repeats.
 */
static bool walk(const UI_ScreenDef *def, const MwuiNode *node, unsigned long long seen[2], int *focusable)
{
    if (node->text_key && !def->text(def->state, node->text_key))
        return false;
    if (node->value_key && !def->text(def->state, node->value_key))
        return false;
    if (node->kind == MWUI_BUTTON || node->kind == MWUI_SLIDER || node->kind == MWUI_CHOICE || node->kind == MWUI_TABS) {
        if (node->id <= 0 || node->id >= 128 || (seen[node->id / 64] >> (node->id % 64) & 1))
            return false;
        seen[node->id / 64] |= 1ull << (node->id % 64);
        ++*focusable;
    }
    for (int i = 0; i < node->child_count; ++i)
        if (!walk(def, &node->children[i], seen, focusable))
            return false;
    return true;
}

/**
 * Registers the screens, then checks each one.
 */
static void screens_register_and_build(void)
{
    UI_ScreensPlayers();
    static const int owners[] = {5, 20003, 20004, 20013, 20017, 20022, 20023, 20031};
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i) {
        const UI_ScreenDef *def = Players_ScreenDef(owners[i]);
        TEST_CHECK(def != nullptr);
        if (!def)
            continue;
        char why[96];
        TEST_CHECK(UI_ScreenCheck(def, why, sizeof why) == MOTECH_OK);
        int focus = 0;
        const MwuiNode *root = def->build(def->state, &focus);
        TEST_CHECK(root != nullptr && root->child_count > 0 && focus > 0);
        /* The page opens on a row or its status line, never an invented header: the reset page keeps its warning. */
        TEST_CHECK(root && (root->children[0].kind != MWUI_LABEL ||
                            (root->children[0].text_key && strstr(root->children[0].text_key, "title") == nullptr)));
        unsigned long long seen[2] = {0, 0};
        int focusable = 0;
        TEST_CHECK(root && walk(def, root, seen, &focusable) && focusable > 0);
        TEST_CHECK(focus > 0 && focus < 128 && (seen[focus / 64] >> (focus % 64) & 1));
    }
    TEST_CHECK(Players_ScreenDef(20001) == nullptr);
}

/**
 * The Bindings page names one row per target of the page, greys the rest and wraps its pages.
 */
static void bindings_rows_follow_the_page(void)
{
    TEST_CHECK(Players_RowTarget(PLAYERS_SCREEN_BINDINGS, 0) >= 0);
    TEST_CHECK(Players_RowTarget(PLAYERS_SCREEN_BINDINGS, IN_BINDING_PAGE_ROWS) == -1);
    const int first = Players_Category();
    for (int i = 0; i < 3; ++i)
        Players_CategoryTurn(1);
    TEST_CHECK(Players_Category() == first);
    Players_CategoryTurn(-1);
    TEST_CHECK(Players_Category() != first);
    Players_CategoryTurn(1);
    TEST_CHECK(Players_RowTarget(PLAYERS_SCREEN_MENU_BINDINGS, IN_MENU_COUNT - 1) == IN_MENU_COUNT - 1);
    TEST_CHECK(Players_RowTarget(PLAYERS_SCREEN_MENU_BINDINGS, IN_MENU_COUNT) == -1);
    TEST_CHECK(Players_PlayerSet(3) && Players_Player() == 3 && !Players_PlayerSet(4) && Players_Player() == 3);
    Players_PlayerNext();
    TEST_CHECK(Players_Player() == 0);
}

/**
 * A capture started from a row ends on cancel and a Player Options row turns its cvar.
 */
static void capture_and_options(void)
{
    TEST_CHECK(Players_CaptureRow(PLAYERS_SCREEN_BINDINGS, 0) && Players_Capturing());
    TEST_CHECK(!Players_CaptureRow(PLAYERS_SCREEN_BINDINGS, 1));
    Players_CaptureCancel();
    TEST_CHECK(!Players_Capturing());
    TEST_CHECK(!Players_CaptureRow(PLAYERS_SCREEN_BINDINGS, IN_BINDING_PAGE_ROWS));
    const int before = UI_BindingTuneGet(0, Players_OptionTune(1));
    TEST_CHECK(!Players_OptionIsSlider(1) && Players_OptionAdjust(1, 1) && UI_BindingTuneGet(0, Players_OptionTune(1)) != before);
    TEST_CHECK(Players_OptionIsSlider(0) && Players_OptionAdjust(0, -1));
    TEST_CHECK(!Players_OptionAdjust(PLAYERS_OPTION_ROWS, 1) && Players_OptionTune(PLAYERS_OPTION_ROWS) == -1);
}

/**
 * Runs the screen tests on a plugin built over a memory file system.
 * @return Zero when every check held.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT && motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK);
    (void)InTest_Frame();
    screens_register_and_build();
    bindings_rows_follow_the_page();
    capture_and_options();
    IN_Shutdown();
    InTest_Destroy();
    printf("players screens passed\n");
    return 0;
}
