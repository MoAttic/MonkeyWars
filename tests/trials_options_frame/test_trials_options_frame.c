/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The way from the strap of the mission tree to the Options page, through each page under it and back to the tree, over the
 * real game library and its real screen registry, router and page trees. Every one of those pages stands on the glass of the
 * steel console, and the console is gone once the Options page closes. The game data of the tree is faked. */
#include <stdio.h>
#include <string.h>

#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void Player_InitializeProfiles(void);

enum { SCREENS_MOST = 128, STAGE_SEVEN = TRIALS_ID_LEVEL_FIRST + 7 };

/* ---- the stand ins for the data of the tree */

Preset *Achieve_CopyPreset(s32 trial, s32 row, s32 column)
{
    static Preset preset;
    (void)trial, (void)row, (void)column;
    preset = (Preset){0};
    return &preset;
}

void Scene_CopyLevelName(void *world, s32 level, void *name, s32 capacity)
{
    (void)world;
    Test_Check(snprintf(name, (size_t)capacity, "level %d", (int)level) < capacity, "the name of the level fits");
}

int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons)
{
    (void)player;
    Test_Check(max_weapons >= 1, "the rack has a slot");
    weapons_out[0] = 205;
    return 1;
}

int Options_Save(void) { return MOTECH_OK; }

/* ---- the definitions the slices register, kept to build the tree of the page on top */

static UI_ScreenDef s_defs[SCREENS_MOST];
static int s_def_count;

/* The two names the linker's --wrap option gives the registry and its stand in. */
int registry_register(const UI_ScreenDef *def) __asm__("__real_UI_ScreenRegister");
int kept_register(const UI_ScreenDef *def) __asm__("__wrap_UI_ScreenRegister");

int kept_register(const UI_ScreenDef *def)
{
    Test_Check(s_def_count < SCREENS_MOST, "the definitions fit");
    s_defs[s_def_count++] = *def;
    return registry_register(def);
}

static int viewports(const MwuiNode *node)
{
    int count = node->kind == MWUI_VIEWPORT;
    for (int i = 0; i < node->child_count; ++i) count += viewports(&node->children[i]);
    return count;
}

/* The bays of the page of an owner as it builds now: two on the console, none on a plain pane. */
static int bays(int owner)
{
    for (int i = 0; i < s_def_count; ++i) {
        if (s_defs[i].owner != owner) continue;
        int focus = 0;
        const MwuiNode *root = s_defs[i].build(s_defs[i].state, &focus);
        Test_Check(root != nullptr, "the page builds");
        return viewports(root);
    }
    Test_Check(false, "the page is registered");
    return -1;
}

/* ---- the way */

static int top(void) { return UI_ScreenTop(UI_LAYER_MENU); }

static void press(int owner, MwuiActionKind kind, int id)
{
    const MwuiAction action = {.kind = kind, .id = id};
    Test_Check(G_MenuAction(owner, &action) == MOTECH_OK, "the router answers the press");
}

static void strap(void)
{
    press(TRIALS_OWNER_CATALOG, MWUI_ACT_ACTIVATE, TRIALS_ID_OPTIONS);
    Test_Check(top() == TRIALS_NEXT_OPTIONS, "the strap opens the standard Options page");
    const ConsoleFrame *frame = ConsoleFrame_Get();
    const int fighters = g_gameSettings.controllerMode == 2 ? 2 : 1;
    Test_Check(frame->up && frame->fighters == fighters, "in the console, with a fighter for each player of the trial");
    for (int i = 0; i < CONSOLE_FRAME_FIGHTERS; ++i) {
        Test_Check(frame->loadout[i].badges == (i < fighters) && (i >= fighters || frame->loadout[i].badge[0] == 205),
                   "with the loadout of each");
    }
    Test_Check(bays(TRIALS_NEXT_OPTIONS) == 2, "with its two bays");
}

static void tree_again(void)
{
    Test_Check(top() == TRIALS_OWNER_CATALOG, "the mission tree is back");
    Test_Check(!ConsoleFrame_Get()->up, "and the console is gone");
}

int main(void)
{
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options the pages read");
    Sys_EngineBind(engine);
    Player_InitializeProfiles();
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.controllerMode = 1;
    g_gameSettings.playerSettings[0].enabled = 1;
    UI_ScreensRegisterAll();

    Test_Check(UI_ScreenOpen(TRIALS_OWNER_CATALOG) == MOTECH_OK, "the mission tree opens");
    strap();
    const OptPage *options = Options_PageFind(TRIALS_NEXT_OPTIONS);
    Test_Check(options != nullptr, "the Options page has rows");
    int links = 0, back_row = 0;
    for (int i = 0; i < options->count; ++i) {
        if (options->rows[i].kind == OPT_ROW_BACK) back_row = i + 1;
        if (options->rows[i].kind != OPT_ROW_LINK) continue;
        ++links;
        press(TRIALS_NEXT_OPTIONS, MWUI_ACT_ACTIVATE, i + 1);
        const int page = top();
        Test_Check(page == options->rows[i].target, "a row opens its page");
        Test_Check(ConsoleFrame_Get()->up && bays(page) == 2, "which stands in the console too");
        press(page, MWUI_ACT_BACK, 0);
        Test_Check(top() == TRIALS_NEXT_OPTIONS && ConsoleFrame_Get()->up, "back from it is the Options page in the console");
    }
    Test_Check(links > 0 && back_row > 0, "the Options page links its pages and has GO BACK");
    press(TRIALS_NEXT_OPTIONS, MWUI_ACT_BACK, 0);
    tree_again();

    strap();
    press(TRIALS_NEXT_OPTIONS, MWUI_ACT_ACTIVATE, back_row);
    tree_again();

    strap();
    G_FrontendRequestClose();
    Test_Check(top() == -1 && !ConsoleFrame_Get()->up, "closing every page takes the console off");

    Test_Check(UI_ScreenOpen(TRIALS_NEXT_OPTIONS) == MOTECH_OK && bays(TRIALS_NEXT_OPTIONS) == 0,
               "Options opened elsewhere afterwards is the plain pane");

    press(TRIALS_NEXT_OPTIONS, MWUI_ACT_BACK, 0);
    g_gameSettings.controllerMode = 2;
    g_gameSettings.playerSettings[1].enabled = 1;
    Test_Check(UI_ScreenOpen(TRIALS_OWNER_CATALOG) == MOTECH_OK, "the tree of a two player trial opens");
    strap();
    return 0;
}
