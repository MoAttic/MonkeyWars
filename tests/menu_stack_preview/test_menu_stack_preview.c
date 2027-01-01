/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The title screens are trees that stack without a preview drawn over a screen above them. The real trees, the real layout
   and the real screen check run. Only the screen registry is faked: it keeps each descriptor it is given.
   1. UI_ScreensTitle registers the seven owners 0, 2, 3, 9, 24, 27 and 33 once each.
   2. Every descriptor passes UI_ScreenCheck and sits on a known layer.
   3. Every tree solves in a wide, a square and a narrow window and its first focusable row is the focus it names.
   4. No tree holds a viewport node: a screen under an overlay draws no 3D preview of its own.
   5. Every row with words finds them and every image row names a picture.
   6. The main menu shows the whoosh frame while the sweep runs and takes no focus. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui/screens/cover_screens.h"
#include "../test_menu_steps.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"
#include "ui/ui_screen.h"


enum { DEF_MAX = 16, BOX_MAX = 64 };

static UI_ScreenDef defs[DEF_MAX];
static int def_count;

int UI_ScreenRegister(const UI_ScreenDef *def) {
    assert(def_count < DEF_MAX);
    for (int i = 0; i < def_count; ++i) {
        if (defs[i].owner == def->owner) {
            return MOTECH_ERR_EXISTS;
        }
    }
    defs[def_count++] = *def;
    return MOTECH_OK;
}

static const UI_ScreenDef *find(int owner) {
    for (int i = 0; i < def_count; ++i) {
        if (defs[i].owner == owner) {
            return &defs[i];
        }
    }
    return NULL;
}

/* Walks a tree and checks its rows against the descriptor. */
static void walk(const UI_ScreenDef *def, const MwuiNode *node) {
    assert(node->kind != MWUI_VIEWPORT);
    if (node->kind == MWUI_IMAGE) {
        assert(node->text_key && node->text_key[0]);
    } else if (node->text_key) {
        assert(def->text(def->state, node->text_key) != NULL);
    }
    for (int i = 0; i < node->child_count; ++i) {
        walk(def, &node->children[i]);
    }
}

/* Solves a tree in a window of the given pixel size at a text scale. */
static int solve(const MwuiNode *root, float width, float height, float scale, MwuiBox *boxes) {
    const MwuiRect view = {0.0f, 0.0f, width, height};
    return mwui_layout(root, mwui_theme_shared(), view, scale, boxes, BOX_MAX);
}

/* The scale the scene gives a tree of this kind in a window of this size. */
static float scene_scale(const MwuiNode *root, float width, float height) {
    const MwuiTheme *theme = mwui_theme_shared();
    return root->kind == MWUI_PAGE ? 3.0f * fminf(width / 4.0f, height / 3.0f) / theme->design_h
                                   : fminf(width / theme->design_w, height / theme->design_h);
}

/* The Trial chosen from the list. */
UI_SelectState *UI_SelectStateGet(void) {
    static UI_SelectState state;
    return &state;
}

static void test_registration(void) {
    UI_ScreensTitle();
    static const int owners[] = {TITLE_OWNER_BOOT,       TITLE_OWNER_BACKDROP,   TITLE_OWNER_MAIN,
                                 TITLE_OWNER_NEW_GAME,   TITLE_OWNER_PRESS,      TITLE_OWNER_PAIR};
    assert(def_count == (int)(sizeof owners / sizeof owners[0]));
    for (size_t i = 0; i < sizeof owners / sizeof owners[0]; ++i) {
        assert(find(owners[i]) != NULL);
    }
    assert(find(TITLE_OWNER_MAIN)->layer == UI_LAYER_MENU);
    UI_ScreensCovers();
    static const int covers[] = {COVER_OWNER_MATCH, COVER_OWNER_RESULTS};
    assert(def_count == (int)(sizeof owners / sizeof owners[0] + sizeof covers / sizeof covers[0]));
    for (size_t i = 0; i < sizeof covers / sizeof covers[0]; ++i) {
        /* a cover stands above every other screen and lets it show through */
        assert(find(covers[i])->layer == UI_LAYER_COVER && find(covers[i])->backdrop == UI_BACKDROP_CLEAR);
    }
    puts("ok: six title screens and two covers register once each");
}

static void test_descriptors(void) {
    for (int i = 0; i < def_count; ++i) {
        char why[96];
        assert(UI_ScreenCheck(&defs[i], why, sizeof why) == MOTECH_OK);
    }
    puts("ok: every descriptor passes the screen check");
}

static void test_trees(void) {
    static const float windows[][2] = {{1280.0f, 720.0f},     {900.0f, 900.0f},   {2560.0f, 720.0f},
                                       {20000.0f, 10984.0f}, {1337.0f, 777.0f},  {419.0f, 1999.0f}};
    for (int i = 0; i < def_count; ++i) {
        int focus = -1;
        const MwuiNode *root = defs[i].build(defs[i].state, &focus);
        assert(root && focus >= 0);
        walk(&defs[i], root);
        for (size_t w = 0; w < sizeof windows / sizeof windows[0]; ++w) {
            MwuiBox boxes[BOX_MAX];
            /* The three odd shapes solve at the scale of the game, the first three at one pixel a unit. */
            const float scale = w < 3 ? 1.0f : scene_scale(root, windows[w][0], windows[w][1]);
            const int count = solve(root, windows[w][0], windows[w][1], scale, boxes);
            assert(count > 0);
            if (focus == TITLE_ID_NONE) {
                assert(mwui_focus_first(boxes, count) == 0);
            } else {
                int found = 0;
                for (int b = 0; b < count; ++b) {
                    if (boxes[b].focusable && boxes[b].node->id == focus) {
                        found = 1;
                        break;
                    }
                }
                assert(found);
            }
            for (int b = 0; b < count; ++b) {
                assert(boxes[b].rect.x0 >= 0.0f && boxes[b].rect.x1 <= windows[w][0]);
                assert(boxes[b].rect.y0 >= 0.0f && boxes[b].rect.y1 <= windows[w][1]);
            }
        }
    }
    puts("ok: every tree solves in every window shape");
}

static void test_whoosh_cover(void) {
    const UI_ScreenDef *main_def = find(TITLE_OWNER_MAIN);
    int focus = -1;
    assert(menu_sweep_start(MENU_COVER_MAIN, MENU_SWEEP_MATCH));
    const MwuiNode *root = main_def->build(main_def->state, &focus);
    /* One node draws the sweep as it stands at each render, so the page is built once for the whole of it. */
    assert(root == UI_CoverTree(MENU_COVER_MAIN) && focus == TITLE_ID_NONE && root->child_count == 1);
    assert(root->children[0].kind == MWUI_FILL && root->children[0].sweep == MENU_COVER_MAIN + 1);
    while (menu_sweep_step(MENU_COVER_MAIN, MENU_STEP) == MENU_SWEEP_RUNS) {
        assert(main_def->build(main_def->state, &focus) == root);
    }
    assert(main_def->build(main_def->state, &focus) == root && focus == TITLE_ID_NONE);
    menu_sweep_reset(MENU_COVER_MAIN);
    root = main_def->build(main_def->state, &focus);
    assert(focus == TITLE_ID_MAIN_TRIALS && root->child_count > 1);
    {
        /* After the sweep the focus is row 0 and the rows run in the cartridge order. */
        static const struct {
            int id;
            const char *key;
        } order[] = {{TITLE_ID_MAIN_TRIALS, "trials"},   {TITLE_ID_MAIN_ARCADE, "arcade_mode"},
                     {TITLE_ID_MAIN_HONORS, "honors"},   {TITLE_ID_MAIN_OPTIONS, "options"},
                     {TITLE_ID_MAIN_QUIT, "quit_game"}};
        const MwuiNode *panel = &root->children[1];
        /* The rows stand alone on one pane of glass. */
        assert(panel->kind == MWUI_PANEL && panel->skin == MWUI_SKIN_NONE &&
               panel->child_count == (int)(sizeof order / sizeof order[0]));
        for (size_t i = 0; i < sizeof order / sizeof order[0]; ++i) {
            const MwuiNode *row = &panel->children[i];
            assert(row->kind == MWUI_BUTTON && row->id == order[i].id);
            assert(strcmp(row->text_key, order[i].key) == 0);
        }
    }
    puts("ok: the main menu shows the whoosh frame in the sweep");
}

/* Each title word is the cartridge's own string or the port's arcade and honors rows, in capitals, and the invented copy is gone. */
static void test_cartridge_words(void) {
    static const struct {
        const char *key;
        const char *words;
    } rom[] = {{"arcade_mode", "ARCADE MODE"},{"honors", "HONORS"},            {"options", "OPTIONS"},
               {"quit_game", "QUIT GAME"},     {"new_game", "NEW GAME"},
               {"continue", "CONTINUE"},       {"back", "GO BACK"},             {"reset", "YES"},
               {"keep", "NO"}};
    static const char *const invented[] = {"Arcade Mode", "Player Stats", "Quit Game", "Pak Notes", "Copy Notes",
                                           "Delete Notes", "Player Profiles", "Game Profiles", "Keep", "Back"};
    const UI_ScreenDef *main_def = find(TITLE_OWNER_MAIN);
    for (size_t i = 0; i < sizeof rom / sizeof rom[0]; ++i) {
        const char *words = main_def->text(main_def->state, rom[i].key);
        assert(words && strcmp(words, rom[i].words) == 0);
    }
    for (size_t i = 0; i < sizeof invented / sizeof invented[0]; ++i) {
        for (size_t k = 0; k < sizeof rom / sizeof rom[0]; ++k) {
            assert(strcmp(main_def->text(main_def->state, rom[k].key), invented[i]) != 0);
        }
    }
    puts("ok: title words are cartridge strings");
}

/* The start page keeps its two ways to play together and GO BACK apart, and both pages speak of a run where the Trial keeps one. */
static void test_start_page(void) {
    static const struct {
        const char *graph, *fresh, *on, *question;
    } trials[] = {{"", "NEW GAME", "CONTINUE", "RESET THE PLAYED LEVELS?"}, {"netherscape", "NEW RUN", "CONTINUE RUN", "REPLACE THE KEPT RUN?"}};
    const UI_ScreenDef *start = find(TITLE_OWNER_NEW_GAME), *pair = find(TITLE_OWNER_PAIR);
    for (size_t i = 0; i < sizeof trials / sizeof trials[0]; ++i) {
        int focus = 0;
        TrialsCampaign *campaign = &UI_SelectStateGet()->trial.campaign;
        assert(strlen(trials[i].graph) < sizeof campaign->graph);
        memcpy(campaign->graph, trials[i].graph, strlen(trials[i].graph) + 1);
        const MwuiNode *panel = &start->build(start->state, &focus)->children[1];
        const MwuiNode *row = panel->children;
        assert(panel->child_count == 4 && focus == TITLE_ID_NEW_CONTINUE);
        assert(row[0].id == TITLE_ID_NEW_GAME && row[1].id == TITLE_ID_NEW_CONTINUE && row[2].kind == MWUI_SPACER && row[3].id == TITLE_ID_NEW_BACK);
        assert(strcmp(start->text(start->state, row[0].text_key), trials[i].fresh) == 0);
        assert(strcmp(start->text(start->state, row[1].text_key), trials[i].on) == 0);
        const MwuiNode *ask = &pair->build(pair->state, &focus)->children[1];
        assert(focus == TITLE_ID_PAIR_KEEP && strcmp(pair->text(pair->state, ask->children[0].text_key), trials[i].question) == 0);
    }
    UI_SelectStateGet()->trial.campaign.graph[0] = '\0';
    puts("ok: the start page parts GO BACK and names a run");
}

/* The press prompt breathes without a jump, whatever rate the pictures come at and wherever they stand in a tick. */
static void test_prompt_rates(void) {
    static const int rates[] = {37, 984};
    enum { TICK_RATE = 60, SECONDS = 3 };
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        const int rate = rates[i];
        const float most = (100.0f / 255.0f) * (float)(6.283185307179586 / TITLE_PROMPT_PERIOD_SECONDS) / (float)rate + 1e-4f;
        int ticks = 0;
        TitlePrompt_Reset();
        float last = TitlePrompt_Alpha();
        float low = last, high = last;
        for (int frame = 1; frame <= SECONDS * rate; ++frame) {
            while (ticks < frame * TICK_RATE / rate) {
                TitlePrompt_Step(1.0 / TICK_RATE);
                ++ticks;
            }
            menu_lag_set((1.0 - (double)(frame * TICK_RATE % rate) / rate) / TICK_RATE);
            const float alpha = TitlePrompt_Alpha();
            assert(fabsf(alpha - last) <= most);
            last = alpha;
            low = fminf(low, alpha);
            high = fmaxf(high, alpha);
        }
        assert(low >= 0.196f - 1e-3f && low < 0.21f && high <= 0.981f && high > 0.97f);
    }
    menu_lag_set(0.0);
    TitlePrompt_Reset();
    puts("ok: the press prompt fades evenly at 37 Hz and 984 Hz");
}

int main(void) {
    test_prompt_rates();
    test_registration();
    test_cartridge_words();
    test_start_page();
    test_descriptors();
    test_trees();
    test_whoosh_cover();
    return 0;
}
