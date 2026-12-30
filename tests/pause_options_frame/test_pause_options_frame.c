/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The pages of Options and of Controls, walked from the main menu and from the pause menu through the real registry and router
 * and laid out at several shapes of window. From the pause each stands in the steel console, whose bays keep the width of the
 * cartridge in every window, with the weapons of the player right beside their fighter. From the main menu each is the plain
 * pane with the same rows and no console. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PAUSE_STATE.H"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "test_check.h"
#include "test_menu_steps.h"
#include "ui/archive_art.h"
#include "ui/mwui_theme.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/players_state.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

extern void Player_InitializeProfiles(void);

enum { SCREENS_MOST = 128, SETTLE_TICKS = 64, ROWS_MOST = 64, WEAPON = 205, WEAPONS = 2 };

/* ---- the stand ins for the match */

int UI_Options_GetPauseLoadout(const Shared_PlayerSettingsRecord *record, int *weapons_out, int max_weapons)
{
    Test_Check(record != nullptr && max_weapons >= WEAPONS, "the rack has room for the weapons of the player");
    for (int i = 0; i < WEAPONS; ++i) weapons_out[i] = WEAPON + i;
    return WEAPONS;
}

void G_PauseSnapshot(PauseView *view) { *view = (PauseView){.skip_row = PAUSE_SKIP_HIDDEN}; }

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

static const MwuiNode *page_of(int owner)
{
    for (int i = 0; i < s_def_count; ++i) {
        if (s_defs[i].owner != owner) continue;
        int focus = 0;
        const MwuiNode *root = s_defs[i].build(s_defs[i].state, &focus);
        Test_Check(root != nullptr, "the page builds");
        return root;
    }
    Test_Check(false, "the page is registered");
    return nullptr;
}

/* ---- the layout of a page */

/** The shapes of window every page is laid out in: 4:3, 16:9, 16:10, an ultra wide, an odd and a tall one. */
static const float k_windows[][2] = {{1440, 1080}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {3344, 2074}, {1080, 1920}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0] };

typedef struct Page {
    MwuiBox box[UI_SCENE_MAX_BOXES];
    int boxes;
    float cell; /* the side of a cell of the menu grid in pixels */
} Page;

static bool near(float a, float b) { return fabsf(a - b) <= 1.0f; }

static void lay_out(const MwuiNode *root, float w, float h, Page *page)
{
    const MwuiTheme *theme = mwui_theme_shared();
    page->boxes = mwui_layout(root, theme, (MwuiRect){0.0f, 0.0f, w, h}, fminf(w / theme->design_w, h / theme->design_h),
                              page->box, UI_SCENE_MAX_BOXES);
    Test_Check(page->boxes > 0, "the page solves");
    page->cell = fminf(w / (float)MWUI_PAGE_COLUMNS, h / (float)MWUI_PAGE_ROWS);
}

/** Finds the one box with a picture. @return It, or nullptr for a page that does not show it. */
static const MwuiBox *picture(const Page *page, const char *key)
{
    const MwuiBox *found = nullptr;
    for (int i = 0; i < page->boxes; ++i) {
        const MwuiNode *node = page->box[i].node;
        if (node->kind != MWUI_IMAGE || !node->text_key || strcmp(node->text_key, key) != 0) continue;
        Test_Check(found == nullptr, "a page shows the picture once");
        found = &page->box[i];
    }
    return found;
}

/** Lists the windows of a page on the 3D, the upper one first. @return How many there are. */
static int windows_of(const Page *page, MwuiRect out[2])
{
    int count = 0;
    for (int i = 0; i < page->boxes; ++i) {
        if (page->box[i].node->kind != MWUI_VIEWPORT) continue;
        Test_Check(count < 2, "a page has two bays at the most");
        out[count++] = page->box[i].rect;
    }
    return count;
}

/** Tells whether a box is a row of its page, greyed or not. A paused match greys the rows that change the players. */
static bool is_row(const MwuiBox *box) { return box->node->id > 0 && box->node->kind != MWUI_VIEWPORT; }

/** The rows of a page, in order. */
typedef struct Rows {
    int id[ROWS_MOST];
    int count;
} Rows;

static Rows rows_of(const Page *page)
{
    Rows rows = {0};
    for (int i = 0; i < page->boxes; ++i) {
        if (!is_row(&page->box[i])) continue;
        Test_Check(rows.count < ROWS_MOST, "the rows fit");
        rows.id[rows.count++] = page->box[i].node->id;
    }
    Test_Check(rows.count > 0, "the page has rows");
    return rows;
}

/** Checks a page of the pause: the narrow bay of the fighter, the rack with the weapons against it and the rows past both. */
static Rows check_paused(int owner)
{
    static Page page;
    const MwuiNode *root = page_of(owner);
    Test_Check(root->kind == MWUI_PAGE, "a page of the pause stands in the console");
    for (int i = 0; i < WINDOWS; ++i) {
        lay_out(root, k_windows[i][0], k_windows[i][1], &page);
        MwuiRect bay[2];
        Test_Check(windows_of(&page, bay) == 2, "it shows the fighter and the match");
        Test_Check(near(bay[0].x1 - bay[0].x0, 34.0f * page.cell), "the bay of the fighter is narrow in every window");
        Test_Check(near(bay[1].x1 - bay[1].x0, 66.0f * page.cell), "and so is that of the match");
        const MwuiBox *rack = picture(&page, UI_ART_RACK_LEFT_UPPER);
        Test_Check(rack && near(rack->rect.x0, bay[0].x1) && near(rack->rect.x1 - rack->rect.x0, 33.0f * page.cell),
                   "the rack stands right beside the fighter");
        for (int w = 0; w < WEAPONS; ++w) {
            char key[8];
            Test_Check(snprintf(key, sizeof key, "%04d", WEAPON + w) == 4, "the picture of a weapon has its key");
            const MwuiBox *weapon = picture(&page, key);
            Test_Check(weapon && weapon->rect.x0 >= rack->rect.x0 && weapon->rect.x1 <= rack->rect.x1 &&
                           weapon->rect.y0 >= rack->rect.y0 && weapon->rect.y1 <= rack->rect.y1,
                       "every weapon of the player lies in the rack");
        }
        for (int b = 0; b < page.boxes; ++b) {
            const MwuiRect at = page.box[b].rect;
            Test_Check(!is_row(&page.box[b]) || (at.x0 > rack->rect.x1 && at.x1 <= k_windows[i][0] && at.x1 > at.x0),
                       "every row stands clear of the weapons and in the window");
        }
    }
    return rows_of(&page);
}

/** Checks a page of the main menu: the plain pane in the middle of the window, with no bay and no rack. */
static Rows check_plain(int owner)
{
    static Page page;
    const MwuiNode *root = page_of(owner);
    const OptPage *options = Options_PageFind(owner);
    const float width = options ? options->min_w : MWUI_SUBPAGE_W; /* a page under Controls has the width of every sub page */
    Test_Check(root->kind == MWUI_PANEL && root->min_w == width, "a page of the main menu is the plain pane of its width");
    for (int i = 0; i < WINDOWS; ++i) {
        lay_out(root, k_windows[i][0], k_windows[i][1], &page);
        MwuiRect bay[2];
        Test_Check(windows_of(&page, bay) == 0 && !picture(&page, UI_ART_RACK_LEFT_UPPER) && !picture(&page, UI_ART_CONSOLE_LEFT),
                   "it wears no console");
    }
    return rows_of(&page);
}

/* ---- the way */

static int top(void) { return UI_ScreenTop(UI_LAYER_MENU); }

static int silent(uint32_t cue)
{
    (void)cue;
    return MOTECH_OK;
}

/** Steps the menus and the sweep between the pause bay and a page until both stand still. */
static void settle(void)
{
    for (int i = 0; i < SETTLE_TICKS; ++i) {
        Test_Check(UI_ScreenStep(MENU_STEP, silent) == MOTECH_OK, "the menus step");
        G_PauseStartTick(MENU_STEP);
    }
}

static void press(MwuiActionKind kind, int id, int wanted)
{
    const MwuiAction action = {.kind = kind, .id = id};
    Test_Check(G_MenuAction(top(), &action) == MOTECH_OK, "the router answers the press");
    settle();
    Test_Check(top() == wanted, "the press leads to its page");
}

/** The pages of the walk, Options first. */
enum { PAGES_MOST = 16 };
typedef struct Walk {
    int owner[PAGES_MOST];
    Rows rows[PAGES_MOST];
    int count;
} Walk;

static void look(Walk *walk, bool paused)
{
    Test_Check(walk->count < PAGES_MOST, "the pages fit");
    walk->owner[walk->count] = top();
    walk->rows[walk->count++] = paused ? check_paused(top()) : check_plain(top());
}

/** Walks Options, every page it links that is laid out by rows and every page under Controls, and comes back to Options. */
static Walk walk_options(bool paused)
{
    static const int controls[][2] = {{PLAYERS_ID_SELECT, PLAYERS_SCREEN_SELECT},
                                      {PLAYERS_ID_BINDINGS, PLAYERS_SCREEN_BINDINGS},
                                      {PLAYERS_ID_KEYBOARD, PLAYERS_SCREEN_KEYBOARD},
                                      {PLAYERS_ID_GAMEPAD, PLAYERS_SCREEN_GAMEPAD}};
    Walk walk = {0};
    look(&walk, paused);
    const OptPage *options = Options_PageFind(PAUSE_PAGE_OPTIONS);
    Test_Check(options != nullptr, "the Options page has rows");
    bool controlled = false;
    for (int i = 0; i < options->count; ++i) {
        const int target = options->rows[i].target;
        const bool shared = Options_PageFind(target) != nullptr || target == PLAYERS_SCREEN_HUB;
        if (options->rows[i].kind != OPT_ROW_LINK || !shared) continue;
        press(MWUI_ACT_ACTIVATE, i + 1, target);
        look(&walk, paused);
        for (size_t c = 0; target == PLAYERS_SCREEN_HUB && c < sizeof controls / sizeof controls[0]; ++c) {
            press(MWUI_ACT_ACTIVATE, controls[c][0], controls[c][1]);
            look(&walk, paused);
            press(MWUI_ACT_BACK, 0, PLAYERS_SCREEN_HUB);
            controlled = true;
        }
        press(MWUI_ACT_BACK, 0, PAUSE_PAGE_OPTIONS);
    }
    Test_Check(controlled && walk.count > 6, "the walk went through Controls and the other pages");
    return walk;
}

int main(void)
{
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the options the pages read");
    Sys_EngineBind(engine);
    Player_InitializeProfiles();
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.playerSettings[0].enabled = 1;
    G_PauseStateReset();
    UI_ScreensRegisterAll();

    Test_Check(UI_ScreenOpen(PAUSE_PAGE_OPTIONS) == MOTECH_OK, "the main menu opens Options");
    settle();
    const Walk menu = walk_options(false);
    press(MWUI_ACT_BACK, 0, -1);

    Test_Check(G_PauseOpen(&g_gameSettings.playerSettings[0]) == MOTECH_OK && G_MatchPaused(), "the match pauses");
    settle();
    press(MWUI_ACT_ACTIVATE, PAUSE_ROW_OPTIONS, PAUSE_PAGE_OPTIONS);
    const Walk paused = walk_options(true);
    Test_Check(paused.count == menu.count, "the pause leads to the pages of the main menu");
    for (int i = 0; i < menu.count; ++i) {
        const Rows *a = &menu.rows[i], *b = &paused.rows[i];
        Test_Check(menu.owner[i] == paused.owner[i] && a->count == b->count &&
                       memcmp(a->id, b->id, (size_t)a->count * sizeof a->id[0]) == 0,
                   "with the same rows on each");
    }
    press(MWUI_ACT_BACK, 0, PAUSE_SCREEN_ROOT);
    press(MWUI_ACT_BACK, 0, -1);

    Test_Check(!G_MatchPaused() && UI_ScreenOpen(PAUSE_PAGE_OPTIONS) == MOTECH_OK, "the main menu opens Options after the match");
    settle();
    (void)walk_options(false);
    (void)printf("pause options frame: %d pages in %d windows from each menu\n", menu.count, (int)WINDOWS);
    return 0;
}
