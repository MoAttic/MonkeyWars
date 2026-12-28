/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Focus across rebuilds, refused snapshots and ids out of range for the menu assets, the prompt
 * caps, the results screens and the mission tree.
 */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "test_check.h"
#include "ui/button_icons.h"
#include "ui/prompt_marks.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/trial_tree.h"
#include "ui/steel_caps.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_assets.h"
#include "ui/screens/team_select.h"
#include "ui/ui_screen.h"
#include "../test_text.h"

/* The length of one built frame of the game, thirty a second. */
#define SWEEP_FRAME (1.0 / 30.0)
/* The built frame on which a sweep's screen changes: its darkening and its half second of black. */
#define SWEEP_STEPS(sweep) ((int)lround(menu_sweep_seconds(sweep) * 30.0))

enum { MAX_CALLS = 16, BOXES = 256, CELL_W = 4, CELL_H = 8 };

static UI_ScreenDef s_results, s_preview, s_wipe;
static int s_calls[MAX_CALLS];
static int s_call_count;
static ResultsView s_view;

static void called(int which) {
    Test_Check(s_call_count < MAX_CALLS, "the call log holds every registration");
    s_calls[s_call_count++] = which;
}

int UI_ScreenRegister(const UI_ScreenDef *def) {
    char why[64];
    Test_Check(UI_ScreenCheck(def, why, sizeof why) == MOTECH_OK,
               "a results screen passes the contract");
    *(def->owner == RESULTS_OWNER_RESULTS   ? &s_results
      : def->owner == RESULTS_OWNER_PREVIEW ? &s_preview
                                            : &s_wipe) = *def;
    called(def->owner);
    return MOTECH_OK;
}

void UI_ScreensTitle(void) {
    called(-1);
}
void UI_ScreensPause(void) {
    called(-2);
}
void UI_ScreensOptions(void) {
    called(-3);
}
void UI_ScreensPlayers(void) {
    called(-4);
}
void UI_ScreensSelect(void) {
    called(-5);
}
void UI_ScreensMatch(void) {
    called(-6);
}
void UI_ScreensTeams(void) {
    called(-11);
}
void UI_ScreensTrials(void) {
    called(-7);
}
void UI_ScreensPak(void) {
    called(-9);
}
void UI_ScreensExpansions(void) {
    called(-10);
}

void G_ResultsSnapshot(ResultsView *view) {
    *view = s_view;
}

/** The fake trial snapshot screen 18 reads: the first player of the faked match. */
void G_ResultsTrialSnapshot(ResultsView *view) {
    G_ResultsSnapshot(view);
    if (view->seats > 1) {
        view->seats = 1;
    }
}

static void check_register_order(void) {
    static const int order[] = {
        -1, -2, -3, -4, -5, -6, -11, -7, RESULTS_OWNER_RESULTS, RESULTS_OWNER_PREVIEW,
        RESULTS_OWNER_WIPE, -9, -10};
    UI_ScreensRegisterAll();
    Test_Check(s_call_count == (int)(sizeof order / sizeof order[0]),
               "every screen group registers once");
    Test_Check(memcmp(s_calls, order, sizeof order) == 0, "the screen groups register in order");
}

static void fill_view(int seats) {
    s_view = (ResultsView){.goal = RESULTS_GOAL_DEATHMATCH, .seats = seats, .can_save = 1};
    Test_Text(s_view.level, sizeof s_view.level, "level");
    for (int i = 0; i < RESULTS_MAX_SEATS; i++) {
        ResultsSeat *seat = &s_view.seat[i];
        memset(seat->name, 'n', sizeof seat->name - 1);
        memset(seat->title, 't', sizeof seat->title - 1);
        seat->portrait = RESULTS_PORTRAIT_LAST;
        seat->team = RESULTS_TEAM_NONE;
        seat->frags = INT_MIN;
        seat->deaths = INT_MAX;
        seat->hit_percent = INT_MIN;
        seat->objective = INT_MAX;
        seat->medals = RESULTS_MAX_MEDALS;
        seat->medal[0] = RESULTS_MEDAL_FIRST;
        seat->medal[1] = RESULTS_MEDAL_LAST;
    }
}

/* A rebuild hands each screen the row under the cursor, which it keeps. */
static void check_focus_kept(void) {
    fill_view(1);
    int focus = 0;
    Test_Check(s_preview.build(nullptr, &focus) != nullptr, "the preview builds");
    Test_Check(focus == RESULTS_ROW_SAVE, "the trial results open on SAVE for a player of a card");
    focus = RESULTS_ROW_CONTINUE;
    Test_Check(s_preview.build(nullptr, &focus) != nullptr, "the preview rebuilds");
    Test_Check(focus == RESULTS_ROW_CONTINUE,
               "a rebuild of the trial results keeps the cursor on CONTINUE");

    focus = RESULTS_ROW_QUIT;
    Test_Check(s_results.build(nullptr, &focus) != nullptr, "the results rebuild");
    Test_Check(focus == RESULTS_ROW_QUIT, "a rebuild of the results keeps the cursor on QUIT");
}

static void check_layout(const MwuiNode *root) {
    static const struct {
        float w, h;
    } views[] = {{1, 1}, {1337, 777}, {419, 1999}};
    static MwuiBox boxes[BOXES];
    for (size_t v = 0; v < sizeof views / sizeof views[0]; v++) {
        const MwuiRect view = {0, 0, views[v].w, views[v].h};
        const int count =
            mwui_layout(root, mwui_theme_shared(), view, views[v].h / 240.0f, boxes, BOXES);
        Test_Check(count > 0 && count <= BOXES, "the page lays out at an odd size");
        for (int i = 0; i < count; i++)
            Test_Check(isfinite(boxes[i].rect.x0) && isfinite(boxes[i].rect.y0) &&
                           isfinite(boxes[i].rect.x1) && isfinite(boxes[i].rect.y1),
                       "every box is finite");
    }
}

static void check_results_bounds(void) {
    static const int counts[] = {INT_MIN, -1, 0, RESULTS_MAX_SEATS + 1, INT_MAX};
    int focus = 0;
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; i++) {
        fill_view(counts[i]);
        Test_Check(s_results.build(nullptr, &focus) == nullptr,
                   "a seat count out of range is refused");
    }
    fill_view(RESULTS_MAX_SEATS);
    const MwuiNode *root = s_results.build(nullptr, &focus);
    Test_Check(root != nullptr, "a full table of extreme numbers builds");
    check_layout(root);
    fill_view(1);
    s_view.goal = (ResultsGoal)-1;
    Test_Check(s_results.build(nullptr, &focus) == nullptr, "an unknown goal is refused");
    fill_view(1);
    s_view.seat[0].medals = INT_MAX;
    Test_Check(s_results.build(nullptr, &focus) == nullptr,
               "a medal count out of range is refused");
    fill_view(1);
    memset(s_view.seat[0].name, 'n', sizeof s_view.seat[0].name);
    Test_Check(s_results.build(nullptr, &focus) == nullptr, "a name that does not end is refused");
    fill_view(1);
    memset(s_view.save, 's', sizeof s_view.save);
    Test_Check(s_preview.build(nullptr, &focus) == nullptr,
               "a save line that does not end is refused");
    Test_Check(s_results.build(nullptr, nullptr) == nullptr, "no focus out is refused");
    Test_Check(Results_BadgeRecord(INT_MIN) == -1 && Results_BadgeRecord(RESULTS_TEAM_COUNT) == -1,
               "no such badge");
    Test_Check(s_results.text(nullptr, nullptr) == nullptr &&
                   s_results.text(nullptr, "nope") == nullptr,
               "an unknown key has no words");

    ResultsSweep_Start();
    int frames = 0;
    while (ResultsSweep_Step(SWEEP_FRAME) && frames <= SWEEP_STEPS(MENU_SWEEP_MATCH))
        frames++;
    Test_Check(frames == SWEEP_STEPS(MENU_SWEEP_MATCH) - 1 && ResultsSweep_Seconds() == 0.0,
               "the sweep ends on its last frame");

    Test_Check(RomText(INT_MIN) == nullptr && RomText(INT_MAX) == nullptr,
               "no such cartridge string");
}

static void check_tree(void) {
    static const TrialStage stages[] = {TRIAL_STAGE_HIDDEN, TRIAL_STAGE_SHUT, TRIAL_STAGE_PENDING,
                                        TRIAL_STAGE_FINISHED};
    static const int wild[] = {INT_MIN, -1, TRIALS_LEVEL_COUNT, INT_MAX};
    for (size_t s = 0; s < sizeof stages / sizeof stages[0]; s++) {
        TrialsCatalog catalog = {0};
        for (int i = 0; i < TRIALS_LEVEL_COUNT; i++) {
            catalog.stage[i] = stages[s];
            catalog.next[i] = (TrialNeighbours){wild[0], wild[1], wild[2], wild[3]};
        }
        MwuiNode pages[TRIAL_TREE_PAGES];
        TrialTree_Build(&catalog, pages);
        const bool shown = stages[s] != TRIAL_STAGE_HIDDEN, open = stages[s] >= TRIAL_STAGE_PENDING;
        Test_Check(pages[0].child_count == (shown ? 107 : 0),
                   "the links hold every one of their pictures");
        Test_Check(pages[1].child_count == (shown ? 75 : 0),
                   "the stages hold every one of their pictures");
        Test_Check(pages[2].child_count == (open ? TRIALS_LEVEL_COUNT : 0),
                   "only an open stage takes the cursor");
        for (int p = 0; p < 2; p++)
            for (int i = 0; i < pages[p].child_count; i++)
                Test_Check(pages[p].children[i].text_key != nullptr,
                           "every picture of the tree has a key");
        for (int i = 0; i < pages[2].child_count; i++) {
            const MwuiStep *step = pages[2].children[i].step;
            Test_Check(step->right == 0 && step->left == 0 && step->up == 0 && step->down == 0,
                       "a neighbour out of range is no row");
        }
    }
}

static void check_reason(void) {
    char why[4] = "xxx";
    Test_Check(UI_ScreenCheck(nullptr, why, 0) == MOTECH_ERR_INVALID && why[0] == 'x',
               "no room takes no reason");
    Test_Check(UI_ScreenCheck(nullptr, why, sizeof why) == MOTECH_ERR_INVALID && why[3] == '\0',
               "a reason is cut");
}

static void check_marks(void) {
    PromptMark mark;
    Test_Check(!prompt_mark_find(nullptr, "us", 0, 0, &mark), "no sets hold no mark");
    Test_Check(!prompt_mark_find(prompt_mark_sets, nullptr, 0, 0, &mark), "no cart has no mark");
    Test_Check(!prompt_mark_find(prompt_mark_sets, "none", 0, 10, &mark),
               "an unknown cart has no mark");
    Test_Check(!prompt_mark_find(prompt_mark_sets, "us", INT_MIN, INT_MAX, &mark),
               "an unknown string has no mark");
    Test_Check(prompt_mark_find(prompt_mark_sets, "us", 0, 10, nullptr) == 1,
               "a mark is found with no out");
}

static void check_icons(void) {
    static const int wild[] = {INT_MIN, -1, INPUT_FAMILY_COUNT, PROMPT_COUNT, INT_MAX};
    for (int f = 0; f < INPUT_FAMILY_COUNT; f++)
        for (int g = 0; g < PROMPT_COUNT; g++) {
            char key[STEEL_CAP_KEY_MAX];
            MwuiNode node;
            int w = 0, h = 0;
            button_icon_size((InputFamily)f, (PromptGlyph)g, INT_MAX, &w, &h);
            Test_Check(w > 0 && w <= button_icon_width(INT_MAX) && h == button_icon_height(INT_MAX),
                       "every cap fits its cell");
            Test_Check(button_icon_node((InputFamily)f, (PromptGlyph)g, &node, key) == 0,
                       "every prompt has a cap");
        }
    for (size_t i = 0; i < sizeof wild / sizeof wild[0]; i++) {
        Test_Check(button_icon_cap_name((InputFamily)wild[i], PROMPT_CONFIRM) == nullptr,
                   "no art for no family");
        Test_Check(button_icon_label(INPUT_FAMILY_XBOX,
                                     (PromptGlyph)(wild[i] < 0 ? wild[i] : PROMPT_COUNT)) ==
                       nullptr,
                   "no label for no glyph");
        button_icon_size((InputFamily)wild[i], (PromptGlyph)wild[i], INT_MIN, nullptr, nullptr);
    }
    InputFamily family = INPUT_FAMILY_GENERIC;
    Test_Check(input_player_family(-1, &family) == MOTECH_ERR_INVALID &&
                   input_player_family(INT_MAX, &family) == MOTECH_ERR_INVALID &&
                   input_player_family(0, nullptr) == MOTECH_ERR_INVALID &&
                   family == INPUT_FAMILY_GENERIC,
               "no seat has no family");
    Test_Check(button_icon_node(INPUT_FAMILY_XBOX, PROMPT_CONFIRM, nullptr, nullptr) == -1,
               "no node is refused");
}

/* Borrowed assets come and go, with their composed caps: the sanitizer run proves nothing leaks. */
static void check_assets_reload(void) {
    static uint8_t one[4], font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, one}, {1, 1, one}};
    MoTechImage skins[MWUI_SKIN_COUNT] = {0};
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++)
        skins[i] = (MoTechImage){1, 1, one};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    static const MwuiNode children[] = {{.kind = MWUI_IMAGE, .text_key = "cap/xbox_a"},
                                        {.kind = MWUI_IMAGE, .text_key = "cap/xbox_a"}};
    const MwuiNode root = {.kind = MWUI_PANEL, MWUI_CHILDREN(children)};
    const MwuiNode missing = {.kind = MWUI_IMAGE, .text_key = "cap/no_such_cap"};
    const MwuiNode keyless = {.kind = MWUI_IMAGE};
    for (int round = 0; round < 2; round++) {
        UI_Assets *assets = nullptr;
        Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK,
                   "the assets borrow");
        Test_Check(UI_AssetsPrepare(assets, nullptr, &root) == MOTECH_OK, "a cap the pack has is ready");
        Test_Check(UI_AssetsImage(assets, "cap/xbox_a") == nullptr, "the sheet holds the cap, not the assets");
        Test_Check(UI_AssetsPrepare(assets, nullptr, &missing) == MOTECH_ERR_NOT_FOUND,
                   "a missing cap is refused");
        Test_Check(UI_AssetsPrepare(assets, nullptr, &keyless) == MOTECH_ERR_INVALID,
                   "an image needs a key");
        Test_Check(UI_AssetsSkin(assets, (MwuiSkin)-1) == nullptr &&
                       UI_AssetsSkin(assets, MWUI_SKIN_COUNT) == nullptr &&
                       UI_AssetsBackdrop(assets, (UI_AssetsArt)-1) == nullptr &&
                       UI_AssetsBackdrop(assets, UI_ART_COUNT) == nullptr &&
                       UI_AssetsImage(assets, nullptr) == nullptr,
                   "an id out of range has no image");
        UI_AssetsFree(assets);
    }
    UI_AssetsFree(nullptr);
}

int main(void) {
    ui_test_pack_load();
    check_register_order();
    check_focus_kept();
    check_results_bounds();
    check_tree();
    check_reason();
    check_marks();
    check_icons();
    check_assets_reload();
    return EXIT_SUCCESS;
}
