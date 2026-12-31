/* SPDX-License-Identifier: GPL-3.0-or-later */
/* HONORS through the real registry and the real actions of the game: the hub opens on PLAYER AWARDS, that page lights what was earned
 * since the last visit until the cursor reaches it, and CAREER STATS shows 14 numbers in three groups with the rank in the lower bay,
 * and no badge and no count of unlocks. */
#include <math.h>
#include <string.h>

#include "game/include/PORT/ACHIEVEMENTS.H"
#include "game/include/PORT/MENU_SEAM.H"
#include "qcommon/com_format.h"
#include "test_check.h"
#include "ui/screens/console_page.h"
#include "ui/screens/honors_career.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/scroll_arrows.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/ui_shade.h"

enum { AWARDS_MOST = 40, TICKS = 40 };
static const double TICK = 1.0 / 60.0;

/* ---- the player and the awards ---------------------------------------------------------------------------------------- */

static int s_player, s_award_count;
static bool s_medals[BADGES_MEDAL_TOTAL];
static HonorsAward s_awards[AWARDS_MOST];
static int64_t s_opened, s_now = 5000; /* the last visit and the clock */
static HonorsCareer s_career;

int G_BadgesChoices(int *player) {
    *player = s_player;
    return MOTECH_OK;
}
void G_BadgesNext(void) {
    s_player = (s_player + 1) % BADGES_PLAYERS;
}
int G_BadgesPlayer(int player, BadgesPlayer *out) {
    *out = (BadgesPlayer){.pak = "SHARED", .rank = "ASSASSIN"};
    if (player != 3) {
        Com_Text(out->name, sizeof out->name, "SEAT%d", player + 1);
    }
    memcpy(out->medal, s_medals, sizeof out->medal);
    return MOTECH_OK;
}
const char *G_BadgesMedalName(int medal) {
    return medal == 0 ? "ACHIEVEMENT ON PROVING GROUNDS" : "ANOTHER MEDAL";
}
void Awards_Prepare(void) {}

static int award_count(void) {
    return s_award_count;
}
static bool award_read(int player, int index, HonorsAward *out) {
    (void)player;
    if (index < 0 || index >= s_award_count) {
        return false;
    }
    *out = s_awards[index];
    return true;
}
/** The medals came with a Controller Pak, so they have no time. */
static HonorsWhen medal_when(int player, int medal) {
    (void)player;
    (void)medal;
    return (HonorsWhen){0};
}
static int64_t visit(int player) {
    (void)player;
    const int64_t before = s_opened;
    s_opened = s_now;
    return before;
}
static void career_read(int player, HonorsCareer *out) {
    *out = s_career;
    out->fighter = 1 + player;
}

/** What a player of a case has: the first medals, and the first awards of those there are. */
typedef struct Earned {
    int medals, awards, held;
} Earned;

static void set_player(Earned earned) {
    memset(s_medals, 0, sizeof s_medals);
    for (int i = 0; i < earned.medals; i++) {
        s_medals[i] = true;
    }
    s_award_count = earned.awards;
    for (int i = 0; i < earned.awards; i++) {
        s_awards[i] = (HonorsAward){.goal = "PLAY A MATCH ONLINE", .owner = "MONKEY WARS", .picture = "0180", .held = i < earned.held};
        s_awards[i].when = i < earned.held ? (HonorsWhen){1000 + i, "DEC 12"} : (HonorsWhen){0};
        Com_Text(s_awards[i].name, sizeof s_awards[i].name, "AWARD %d", i);
    }
}

/* ---- the scene ---------------------------------------------------------------------------------------------------------- */

static void settle(void) {
    for (int i = 0; i < TICKS; i++) {
        UI_SceneStep(TICK, nullptr);
        Test_Check(Honors_Step(TICK) == MOTECH_OK, "a step is taken");
    }
}

static int top(void) {
    return UI_ScreenTop(UI_LAYER_MENU);
}

static void press(MwuiInput input) {
    Test_Check(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK, "an input is answered");
    settle();
}

static void start(int row) {
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(HONORS_OWNER_HUB) == MOTECH_OK, "the hub opens");
    settle();
    for (int i = 0; i < row; i++) {
        press(MWUI_IN_DOWN);
    }
    if (row >= 0) {
        press(MWUI_IN_ACCEPT);
    }
}

/** The button of an id on the page, false for none. */
static bool row_of(int id) {
    static UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
    Test_Check(count > 0, "the page solves");
    for (int i = 0; i < count; i++) {
        if (rows[i].id == id) {
            return true;
        }
    }
    return false;
}

static int badges_in_view(void) {
    int count = 0;
    for (int item = 0; item < BADGES_MEDAL_TOTAL + AWARDS_MOST; item++) {
        count += row_of(HONORS_ID_ITEM_FIRST + item);
    }
    return count;
}

static int focus(void) {
    return UI_SceneFocus(UI_LAYER_MENU) - HONORS_ID_ITEM_FIRST;
}

/** Counts the nodes of a tree that show some words or a picture. */
static int count_key(const MwuiNode *node, const char *key) {
    int count = node->text_key != nullptr && strcmp(node->text_key, key) == 0;
    for (int i = 0; i < node->child_count; i++) {
        count += count_key(&node->children[i], key);
    }
    return count;
}

/** The pages as they register, so a case can look at the tree of the one that is open. */
static UI_ScreenDef s_defs[3];
static int s_def_count;
int real_register(const UI_ScreenDef *def) __asm__("__real_UI_ScreenRegister");
int noted_register(const UI_ScreenDef *def) __asm__("__wrap_UI_ScreenRegister");
int noted_register(const UI_ScreenDef *def) {
    if (def->owner >= HONORS_OWNER_HUB && def->owner <= HONORS_OWNER_CAREER) {
        s_defs[s_def_count++] = *def;
    }
    return real_register(def);
}

/** Counts them on the page that is open, which a build leaves as it is. */
static int shown(const char *key) {
    int focus_id = 0;
    Test_Check(s_def_count == 3 && top() >= HONORS_OWNER_HUB && top() <= HONORS_OWNER_CAREER, "a page of HONORS is open");
    const UI_ScreenDef *def = &s_defs[top() - HONORS_OWNER_HUB];
    const MwuiNode *root = def->build(def->state, &focus_id);
    Test_Check(root != nullptr, "the page builds");
    return count_key(root, key);
}

/** Counts the sockets, padlocks and awards of a tree that are not drawn whole. */
static int count_faint(const MwuiNode *node) {
    const char *key = node->kind == MWUI_IMAGE ? node->text_key : "";
    const bool badge = strcmp(key, UI_ART_SOCKET) == 0 || strncmp(key, "award/", 6) == 0;
    int count = badge && node->alpha > 0 && node->alpha < 255;
    for (int i = 0; i < node->child_count; i++) {
        count += count_faint(&node->children[i]);
    }
    return count;
}

/** Counts them on the page that is open. */
static int faint(void) {
    int focus_id = 0;
    const UI_ScreenDef *def = &s_defs[top() - HONORS_OWNER_HUB];
    return count_faint(def->build(def->state, &focus_id));
}

/** Counts the tabs of a tree, and those of them that call the player. */
static int count_tabs(const MwuiNode *node, bool calling) {
    int count = calling ? node->lights == MWUI_LIGHTS_ALWAYS : node->lights != MWUI_LIGHTS_NONE;
    for (int i = 0; i < node->child_count; i++) {
        count += count_tabs(&node->children[i], calling);
    }
    return count;
}

/** Counts them on PLAYER AWARDS. */
static int tabs(bool calling) {
    int focus_id = 0;
    const UI_ScreenDef *def = &s_defs[HONORS_OWNER_AWARDS - HONORS_OWNER_HUB];
    const MwuiNode *root = def->build(def->state, &focus_id);
    Test_Check(root != nullptr, "the page builds");
    return count_tabs(root, calling);
}

/** Counts the lines of a tree that draw at one size with the others of its page. */
static int count_even(const MwuiNode *node) {
    int count = node->even != 0;
    for (int i = 0; i < node->child_count; i++) {
        count += count_even(&node->children[i]);
    }
    return count;
}

/** Counts them on the page that is open. */
static int even_lines(void) {
    int focus_id = 0;
    const UI_ScreenDef *def = &s_defs[top() - HONORS_OWNER_HUB];
    return count_even(def->build(def->state, &focus_id));
}

/** Counts the nodes of a tree that ask for the highlight of a row. */
static int count_highlights(const MwuiNode *node) {
    int count = node->bar != MWUI_BAR_NONE;
    for (int i = 0; i < node->child_count; i++) {
        count += count_highlights(&node->children[i]);
    }
    return count;
}

/* ---- the cases ---------------------------------------------------------------------------------------------------------- */

/** The goal of an award stands in lines of one size, and a locked award says so. A map medal is a coin and an award is none. */
static void bay_of_awards(void) {
    HonorsModel model;
    set_player((Earned){.medals = 1, .awards = 2, .held = 1});
    Com_Text(s_awards[1].goal, sizeof s_awards[1].goal, "FINISH A MATCH WITH 4 PLAYERS ON ONE SCREEN");
    start(0);
    Test_Check(focus() == HONORS_ITEM_AWARD && shown("=NOT EARNED YET") == 0, "an earned award does not say it is locked");
    Test_Check(Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model) && model.coin == nullptr, "and an award is no coin");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == HONORS_ITEM_AWARD + 1 && shown("=NOT EARNED YET") == 1, "a locked award says it is not earned");
    Test_Check(shown("=FINISH A MATCH") == 1 && shown("=WITH 4 PLAYERS") == 1 && shown("=ON ONE SCREEN") == 1,
               "a long goal is cut into three lines that fit the bay");
    Test_Check(even_lines() == 3, "which draw at one size");

    set_player((Earned){.medals = 1, .awards = 1, .held = 0});
    start(0);
    press(MWUI_IN_LEFT);
    for (int i = 0; i < BADGES_MEDAL_TOTAL && focus() != 0; i++) {
        press(MWUI_IN_LEFT);
    }
    Test_Check(focus() == 0 && Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model) && model.coin != nullptr &&
                   strcmp(model.coin, "0107") == 0,
               "an earned map medal turns as a coin with its picture");
}

/** Every label and number of CAREER STATS draws at one share of its size, and a player with no match has no most played fighter. */
static void even_career(void) {
    set_player((Earned){.medals = 0, .awards = 0, .held = 0});
    s_career = (HonorsCareer){.fighter_name = "TUROK"};
    start(1);
    Test_Check(even_lines() == 2 * HONORS_CAREER_ROWS, "every row is sized with the others");
    Test_Check(shown("=FIGHTER") == 1 && shown("=MOST PLAYED") == 0 && shown("=TUROK") == 1 && shown("=0 MATCHES") == 1,
               "no match yet");
    s_career.fighter_matches = 1;
    Test_Check(shown("=FIGHTER") == 0 && shown("=MOST PLAYED") == 1, "one match makes a fighter the most played");
}

/** A badge that is not earned looks one way at every place of the page: a medal is its empty socket and an award is the padlock. Both
 * are whole, stand large in the upper bay under the cursor and say in the lower one that they are not earned. */
static void locked(void) {
    set_player((Earned){.medals = 2, .awards = 5, .held = 2});
    for (int i = 0; i < 5; i++) {
        Com_Text(s_awards[i].picture, sizeof s_awards[i].picture, "award/%d", i);
    }
    start(0);
    Test_Check(focus() == HONORS_ITEM_AWARD && shown(UI_ART_SOCKET) == 48 && shown(HONORS_LOCKED_KEY) == 3,
               "a socket for each open medal and a padlock for each open award");
    Test_Check(shown("award/1") == 1 && shown("award/2") == 0 && shown("award/4") == 0, "the picture of an award waits until it is earned");
    Test_Check(faint() == 0, "no badge of the page is faint");
    press(MWUI_IN_DOWN);
    press(MWUI_IN_DOWN);
    Test_Check(focus() == HONORS_ITEM_AWARD + 2 && shown(HONORS_LOCKED_KEY) == 4 && shown("award/2") == 0,
               "a locked award shows the padlock in the bay too");
    Test_Check(shown("=NOT EARNED YET") == 1 && shown("=AWARD 2") == 1 && faint() == 0, "with its name and its goal");
    press(MWUI_IN_LEFT);
    Test_Check(focus() == 17 && shown(UI_ART_SOCKET) == 49 && shown(HONORS_LOCKED_KEY) == 3, "an open medal shows its socket there");
    Test_Check(shown("=NOT EARNED YET") == 1 && shown("honors.dots") == 1 && faint() == 0, "and says that it is not earned");

    /* A page that scrolls runs on past both ends of the glass, with the same pictures. */
    set_player((Earned){.awards = 40});
    start(0);
    Test_Check(focus() == HONORS_ITEM_AWARD && tabs(false) == 2, "eleven columns scroll");
    for (int i = 0; i < 11; i++) {
        Test_Check(faint() == 0 && shown("award/0") == 0 && shown(UI_ART_SOCKET) + shown(HONORS_LOCKED_KEY) > badges_in_view() + 1,
                   "the columns at both sides are drawn as the others are");
        Test_Check(UI_ScreenInput(MWUI_IN_NEXT_PAGE, 0, 0.0f, 0.0f) == MOTECH_OK, "the page shifts");
        UI_SceneStep(TICK, nullptr);
        Test_Check(Honors_Step(TICK) == MOTECH_OK && faint() == 0, "and nothing turns faint on the way");
        settle();
    }
}

static void hub(void) {
    static const int pages[] = {HONORS_OWNER_AWARDS, HONORS_OWNER_CAREER};
    set_player((Earned){.medals = 3, .awards = 2, .held = 1});
    start(-1);
    Test_Check(top() == HONORS_OWNER_HUB && UI_SceneFocus(UI_LAYER_MENU) == HONORS_ID_AWARDS, "the cursor starts on PLAYER AWARDS");
    for (int i = 0; i < 2; i++) {
        start(i);
        Test_Check(top() == pages[i], "PLAYER AWARDS is the first row and CAREER STATS the second");
        press(MWUI_IN_BACK);
        Test_Check(top() == HONORS_OWNER_HUB, "and the page leads back to the hub");
    }
    start(2);
    Test_Check(top() != HONORS_OWNER_HUB, "BACK leaves the hub");
}

/** Sends an input to the open page and tells whether the shift cue of a scrolling grid was heard. */
static bool shifts_aloud(MwuiInput input) {
    (void)UI_SceneTakeSounds();
    press(input);
    const MenuSounds sounds = UI_SceneTakeSounds();
    bool heard = false;
    for (int i = 0; i < sounds.count; i++) {
        heard = heard || sounds.sound[i] == MENU_SOUND_TURN;
    }
    return heard;
}

static void awards_page(void) {
    HonorsModel model;
    set_player((Earned){.medals = 0, .awards = 4, .held = 0});
    start(0);
    Test_Check(badges_in_view() == BADGES_MEDAL_TOTAL + 4 && focus() == HONORS_ITEM_AWARD, "a new player starts on the first goal");
    Test_Check(!Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model), "an award that is not earned has no model");
    Test_Check(shown("=PLAY A MATCH") == 1 && shown("=MONKEY WARS") == 1 && shown("=EARNED DEC 12") == 0, "its goal stands in the lower bay");
    press(MWUI_IN_UP);
    Test_Check(focus() == HONORS_ITEM_AWARD, "up stops at the top");
    press(MWUI_IN_LEFT);
    Test_Check(focus() == 5, "left leads to the medals");
    press(MWUI_IN_RIGHT);
    press(MWUI_IN_RIGHT);
    Test_Check(focus() == 0, "right wraps to the first column");

    press(MWUI_IN_OPTIONS);
    Test_Check(s_player == 1 && top() == HONORS_OWNER_AWARDS, "the strap shows the next player");
    for (int i = 2; i < BADGES_PLAYERS; i++) {
        press(MWUI_IN_OPTIONS);
    }
    Test_Check(s_player == BADGES_PLAYERS - 1, "down to the last one");
    press(MWUI_IN_OPTIONS);
    Test_Check(s_player == 0, "and comes round to the first");
    const int before = focus();
    Test_Check(!shifts_aloud(MWUI_IN_NEXT_PAGE), "a grid that fits is silent");
    Test_Check(focus() == before && tabs(false) == 0, "a grid that fits does not turn and has no tabs");

    set_player((Earned){.medals = BADGES_MEDAL_TOTAL, .awards = 40, .held = 40});
    start(0);
    const int first = focus();
    Test_Check(shifts_aloud(MWUI_IN_NEXT_PAGE), "a shift of the grid is heard");
    Test_Check(focus() != first, "the next page brings another badge under the cursor");
    press(MWUI_IN_PREV_PAGE);
    Test_Check(focus() == first, "and the previous page the one before");
    for (int i = 0; i < 11; i++) {
        press(MWUI_IN_NEXT_PAGE);
    }
    Test_Check(focus() == first && tabs(false) == 2, "eleven columns are one round, with a tab on each side");
}

/** What was earned since the last visit glows until the cursor reaches it, and one visit ends them all. */
static void new_awards(void) {
    HonorsModel model;
    set_player((Earned){.medals = 3, .awards = 4, .held = 3});
    s_opened = 1000; /* the first award is older than the visit, the next two are new */
    start(0);
    Test_Check(focus() == HONORS_ITEM_AWARD && shown(HONORS_GLOW_KEY) == 2, "two new awards glow, and the cursor starts beside them");
    Test_Check(shown("=EARNED DEC 12") == 1 && Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model) && model.item == HONORS_ITEM_AWARD,
               "an earned one tells its day and turns in the bay");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == HONORS_ITEM_AWARD + 1 && shown(HONORS_GLOW_KEY) == 1, "the light goes out as the cursor reaches it");
    press(MWUI_IN_BACK);
    press(MWUI_IN_ACCEPT);
    Test_Check(top() == HONORS_OWNER_AWARDS && shown(HONORS_GLOW_KEY) == 0, "the next visit finds nothing new");

    set_player((Earned){.medals = BADGES_MEDAL_TOTAL, .awards = 40, .held = 40});
    s_opened = 1038; /* the last award alone is new, eleven columns round */
    start(0);
    Test_Check(tabs(true) == 1, "the tab that leads to it calls");
    for (int i = 0; i < 4; i++) {
        press(MWUI_IN_PREV_PAGE);
    }
    Test_Check(shown(HONORS_GLOW_KEY) == 1 && tabs(true) == 0, "until the badge glows on the glass");
}

/** The tabs reach from under the steel over the glass, each held to its side, and take a press on the part that is seen. */
static void arrows(void) {
    MwuiNode nodes[SCROLL_ARROWS_NODES];
    ScrollArrows arrows = {.steel = {100, 200}, .room = SCROLL_ARROWS_ROOM, .id = {8, 9}};
    Test_Check(ScrollArrows_Build(&arrows, nodes) == SCROLL_ARROWS_NODES, "a tab, its light and its button on each side");
    const MwuiNode *left = &nodes[0], *right = &nodes[3], *press_left = &nodes[2], *press_right = &nodes[5];
    const float under_left = 100.0f - left->cells.x, under_right = right->cells.x + right->cells.w - 200.0f;
    Test_Check(under_left > 0.0f && under_left == under_right, "both stand as far under the steel");
    Test_Check(left->hold == MWUI_HOLD_LEFT && right->hold == MWUI_HOLD_RIGHT && left->cells.w == right->cells.w &&
                   left->cells.y == right->cells.y,
               "and are one tab turned around");
    Test_Check(press_left->id == 8 && press_right->id == 9 && press_left->cells.x == 100.0f &&
                   press_right->cells.x + press_right->cells.w == 200.0f && press_left->cells.x + press_left->cells.w < left->cells.x + left->cells.w,
               "a press counts on the steel of the tab and not on its shadow");
    Test_Check(nodes[1].id == 8 && nodes[1].lights == MWUI_LIGHTS_POINTED && nodes[4].lights == MWUI_LIGHTS_POINTED,
               "a tab lights up under the pointer");
    arrows.calls[SCROLL_ARROW_RIGHT] = true;
    Test_Check(ScrollArrows_Build(&arrows, nodes) == SCROLL_ARROWS_NODES && nodes[1].lights == MWUI_LIGHTS_POINTED &&
                   nodes[4].lights == MWUI_LIGHTS_ALWAYS,
               "and one that calls is lit by itself");

    Test_Check(left->cells.x + left->cells.w - 100.0f == SCROLL_ARROWS_ROOM, "a tab and its shadow take the room it asks for");

    /* The first whole picture begins 5 cells from the steel at 4:3. A slimmer window leaves less, and past none the press is gone. */
    static const float rooms[] = {SCROLL_ARROWS_ROOM - 0.1f, 5.0f, 2.0f, 0.0f, -1.0f};
    for (size_t i = 0; i < sizeof rooms / sizeof rooms[0]; i++) {
        arrows.room = rooms[i];
        Test_Check(ScrollArrows_Build(&arrows, nodes) == SCROLL_ARROWS_NODES, "narrow tabs are as many nodes");
        const float seen = left->cells.x + left->cells.w - 100.0f, pressed = press_left->cells.w;
        Test_Check(strcmp(left->text_key, UI_SHADE_TAB_NARROW_LEFT) == 0 && strcmp(nodes[4].text_key, UI_SHADE_TAB_NARROW_LIT_RIGHT) == 0,
                   "little room takes the narrow pictures");
        Test_Check(seen <= rooms[i] + 0.001f && fabsf(200.0f - right->cells.x - seen) < 0.001f, "neither reaches the first picture");
        Test_Check(fabsf(pressed - fmaxf(seen, 0.0f)) < 0.001f && press_right->cells.w == pressed && press_left->cells.x == 100.0f,
                   "and a press counts on what is seen");
    }
}

/** Reads the black over the window of the fighter, and checks that the window is the whole upper bay. */
static int black_over(const MwuiNode *node, int *windows) {
    int black = 0;
    const bool whole = node->cells.x == 18.0f && node->cells.y == 15.0f && node->cells.w == 66.0f && node->cells.h == 80.0f;
    if (node->kind == MWUI_VIEWPORT) {
        Test_Check(whole, "the window takes the whole bay");
        (*windows)++;
    }
    if (node->kind == MWUI_FILL && whole) {
        black = node->alpha;
    }
    for (int i = 0; i < node->child_count; i++) {
        black += black_over(&node->children[i], windows);
    }
    return black;
}

/** Builds CAREER STATS and reads the black in its one window. */
static int career_black(void) {
    int focus_id = 0, windows = 0;
    const UI_ScreenDef *def = &s_defs[HONORS_OWNER_CAREER - HONORS_OWNER_HUB];
    const int black = black_over(def->build(def->state, &focus_id), &windows);
    Test_Check(windows == 1, "the page has one window");
    return black;
}

static void step(void) {
    UI_SceneStep(TICK, nullptr);
    Test_Check(Honors_Step(TICK) == MOTECH_OK, "a step is taken");
}

/** The window of CAREER STATS is whole and clear from the first picture of the page to the last. The next player comes up from black
 * in it, and not before the fighter has loaded. */
static void career_window(void) {
    bool *waits = &UI_SelectStateGet()->career_waits;
    set_player((Earned){.medals = 5});
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(HONORS_OWNER_HUB) == MOTECH_OK, "the hub opens");
    settle();
    press(MWUI_IN_DOWN);
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK, "the page is asked for");
    for (int i = 0; i < TICKS; i++) {
        Test_Check(career_black() == 0, "nothing in the window moves on its own while the doors bring it and after");
        step();
    }
    (void)UI_SceneTakeSounds();
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK && career_black() == 255, "the next player starts in black");
    int before = 255, ticks = 0;
    for (; before > 0 && ticks < TICKS; ticks++) {
        step();
        const int now = career_black();
        Test_Check(now < before, "and clears in every step");
        before = now;
    }
    Test_Check(ticks == 8, "in 8 frames");
    const MenuSounds sounds = UI_SceneTakeSounds();
    for (int i = 0; i < sounds.count; i++) {
        Test_Check(sounds.sound[i] != MENU_SOUND_SLIDE && sounds.sound[i] != MENU_SOUND_LAND, "no door sounds, for none moves");
    }
    *waits = true;
    Test_Check(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_OK, "another player");
    for (int i = 0; i < 20; i++) {
        step();
        Test_Check(career_black() == 255, "the window is black while the fighter loads");
    }
    *waits = false;
    settle();
    Test_Check(career_black() == 0, "and clears once the fighter is there");
    press(MWUI_IN_BACK);
    Test_Check(top() == HONORS_OWNER_HUB, "back leaves");
    s_player = 0;
}

static void career_page(void) {
    static const char *const words[] = {
        "=COMBAT",   "=KILLS",         "=DEATHS",   "=K/D RATIO",          "=ENEMIES KILLED", "=ENEMIES GIBBED", "=ACCURACY",
        "=RECORD",   "=WINS",          "=WIN RATE", "=MATCHES PLAYED",     "=SNIPE KILLS",    "=MONKEYS KILLED", "=CHICKENS KILLED",
        "=SPECIALS", "=SUICIDES",      "=ASSASSIN", "=LONGEST KILLSTREAK", "=SEAT1",        "=MOST PLAYED",    "=TUROK",
        "=1.40",     "=41%",           "=80%",           "=1204",     "=142 MATCHES",        "=17",             "=834"};
    static const char *const unlocks[] = {"=UNLOCKS", "=MEDALS", "=ICONS", "=COSTUMES", UI_ART_SOCKET, "=RANK"};
    HonorsModel model;
    set_player((Earned){.medals = 5, .awards = 3, .held = 3});
    s_career = (HonorsCareer){.matches = 1042, .wins = 834, .kills = 681, .deaths = 488, .killed = 1204, .gibbed = 213, .snipes = 58, .monkeys = 37, .suicides = 22,
                              .streak = 17, .shots = 1000, .hits = 419, .fighter_matches = 142, .fighter_name = "TUROK"};
    start(1);
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        Test_Check(shown(words[i]) == 1, words[i]);
    }
    for (size_t i = 0; i < sizeof unlocks / sizeof unlocks[0]; i++) {
        Test_Check(shown(unlocks[i]) == 0, unlocks[i]);
    }
    Test_Check(badges_in_view() == 0 && !Honors_Model(HONORS_OWNER_CAREER, 1920, 1080, &model), "the page shows no badge");
    Test_Check(row_of(HONORS_ID_VIEW) && Honors_Fighter() == 1, "the fighter has a window");
    MwuiRect box;
    const MwuiRect target = {0, 0, 1920, 1080};
    const MwuiRect bay = mwui_square_box(target, &k_honors_widen, (MwuiCells){18, 15, 66, 80}, MWUI_HOLD_LEFT);
    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CAREER_VIEW, 1920, 1080, &box) == MOTECH_OK && box.x0 == bay.x0 && box.x1 == bay.x1 &&
                   box.y0 == bay.y0 && box.y1 == bay.y1,
               "which is the whole upper bay once it stands open");
    int focus_id = 0;
    const UI_ScreenDef *def = &s_defs[HONORS_OWNER_CAREER - HONORS_OWNER_HUB];
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == HONORS_ID_STRAP && count_highlights(def->build(def->state, &focus_id)) == 0,
               "the focus rests on the strap of the player, and nothing is drawn around it");
    Test_Check(shown("=SHARED") == 1, "the page names the Controller Pak");
    press(MWUI_IN_ACCEPT);
    Test_Check(s_player == 1 && Honors_Fighter() == 2 && shown("=SEAT2") == 1 && top() == HONORS_OWNER_CAREER, "a press shows the next player");
    press(MWUI_IN_NEXT_PAGE);
    Test_Check(top() == HONORS_OWNER_CAREER, "the page does not scroll");
    press(MWUI_IN_OPTIONS);
    press(MWUI_IN_OPTIONS);
    Test_Check(s_player == 3 && shown("=NO SAVED PLAYERS") == 1 && shown("=PLAYER4") == 0, "a pak with no saved player says so");
    s_player = 0;
    press(MWUI_IN_BACK);
    Test_Check(top() == HONORS_OWNER_HUB, "back leaves");
}

/** The glass of a 4:3 window and that of a 16:9 one both hold two columns, whose rows are sized together and do not overlap. */
static void career_columns(void) {
    static const float widths[] = {174.0f, 272.0f};
    const HonorsCareerView view = {.name = "NEW", .rank = "NOVICE"};
    for (size_t w = 0; w < sizeof widths / sizeof widths[0]; w++) {
        const MwuiNode rows = HonorsCareer_Rows(&view, 0, widths[w]);
        const float middle = 0.5f * widths[w];
        int left = 0, right = 0;
        for (int i = 0; i < rows.child_count; i++) {
            const MwuiNode *node = &rows.children[i];
            left += node->even != 0 && node->cells.x + node->cells.w < middle;
            right += node->even != 0 && node->cells.x > middle;
        }
        Test_Check(count_even(&rows) == 2 * HONORS_CAREER_ROWS && left == 14 && right == 14,
                   "seven rows stand whole on each side of the middle, sized with all others");
    }
}

/** The label and the number of each row of CAREER STATS, in the order of the rows. */
static void row_nodes(const MwuiNode *rows, const MwuiNode *out[2 * HONORS_CAREER_ROWS]) {
    int count = 0;
    for (int i = 0; i < rows->child_count && count < 2 * HONORS_CAREER_ROWS; i++) {
        if (rows->children[i].even != 0) {
            out[count++] = &rows->children[i];
        }
    }
    Test_Check(count == 2 * HONORS_CAREER_ROWS, "every row has a label and a number");
}

/** A 4:3 glass stacks each number under its label at the letter sizes of a wide one, and shortens the longest label there alone. */
static void stacked_career(void) {
    const HonorsCareerView view = {.name = "NEW", .rank = "NOVICE"};
    const MwuiNode *nodes[2 * HONORS_CAREER_ROWS];
    float label_letters = 0.0f, number_letters = 0.0f;
    MwuiNode rows = HonorsCareer_Rows(&view, 0, 272.0f);
    row_nodes(&rows, nodes);
    Test_Check(count_key(&rows, "=LONGEST KILLSTREAK") == 1 && count_key(&rows, "=BEST STREAK") == 0, "a wide glass has room");
    Test_Check(nodes[0]->cells.y == nodes[1]->cells.y && nodes[1]->cells.x >= nodes[0]->cells.x + nodes[0]->cells.w,
               "for a number beside its label");
    label_letters = nodes[0]->letters;
    number_letters = nodes[1]->letters;

    rows = HonorsCareer_Rows(&view, 0, 174.0f);
    row_nodes(&rows, nodes);
    Test_Check(count_key(&rows, "=BEST STREAK") == 1 && count_key(&rows, "=LONGEST KILLSTREAK") == 0, "a narrow glass does not");
    const float pitch = nodes[2]->cells.y - nodes[0]->cells.y; /* from the first line to the second */
    for (int i = 0; i < 2 * HONORS_CAREER_ROWS; i += 2) {
        const MwuiNode *label = nodes[i], *number = nodes[i + 1];
        Test_Check(label->letters == label_letters && number->letters == number_letters, "the letters are those of a wide glass");
        Test_Check(number->cells.x == label->cells.x && number->cells.w == label->cells.w && number->align == label->align,
                   "each number stands under its label");
        const float apart = number->cells.y - label->cells.y;
        Test_Check(apart > 0.5f * label->cells.h && apart < 0.5f * pitch &&
                       fabsf(apart - (nodes[1]->cells.y - nodes[0]->cells.y)) < 0.001f,
                   "nearer to it than to the next row, and as far in every row");
    }
}

/** A new player sees zeros and no division by none. */
static void new_career(void) {
    s_career = (HonorsCareer){.fighter_name = "TUROK"};
    const HonorsCareerView view = {.name = "NEW", .rank = "NOVICE", .career = s_career};
    const MwuiNode rows = HonorsCareer_Rows(&view, 0, 280);
    Test_Check(count_key(&rows, "=0.00") == 1 && count_key(&rows, "=0%") == 2 && count_key(&rows, "=0") == HONORS_CAREER_ROWS - 3,
               "every number is 0");
    Test_Check(HonorsCareer_Percent(1, 3) == 33 && HonorsCareer_Percent(5, 0) == 0 && HonorsCareer_Percent(9, 3) == 100 &&
                   HonorsCareer_Percent(UINT32_MAX, UINT32_MAX) == 100,
               "a share stays in 0 to 100");
}

/** WINS and WIN RATE are one count: a player with a match and no win reads 0 and 0%. */
static void zero_wins(void) {
    const HonorsCareerView lost = {.name = "PLAYER2", .rank = "NOVICE", .career = {.matches = 1, .fighter_name = "TUROK"}};
    MwuiNode rows = HonorsCareer_Rows(&lost, 0, 280);
    Test_Check(count_key(&rows, "=0%") == 2 && count_key(&rows, "=100%") == 0 && count_key(&rows, "=1") == 1,
               "no win is a win rate of 0");
    const HonorsCareerView won = {.name = "PLAYER1", .rank = "NOVICE", .career = {.matches = 1, .wins = 1, .fighter_name = "TUROK"}};
    rows = HonorsCareer_Rows(&won, 0, 280);
    Test_Check(count_key(&rows, "=100%") == 1 && count_key(&rows, "=1") == 2, "a win rate of 100 stands beside its win");
    Test_Check(HonorsCareer_Percent(0, 1) == 0, "no win of a match is no share");
}

/** K/D RATIO is that of the KILLS and DEATHS shown beside it, and a player who never died has the kills themselves. */
static void kill_ratio(void) {
    static const struct {
        uint32_t kills, deaths;
        const char *shown[3];
    } cases[] = {{7, 2, {"=7", "=2", "=3.50"}}, {2, 3, {"=2", "=3", "=0.67"}}, {9, 0, {"=9", "=0", "=9.00"}}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const HonorsCareerView view = {
            .name = "PLAYER1", .rank = "NOVICE", .career = {.kills = cases[i].kills, .deaths = cases[i].deaths, .fighter_name = "TUROK"}};
        const MwuiNode rows = HonorsCareer_Rows(&view, 0, 280);
        for (size_t at = 0; at < sizeof cases[i].shown / sizeof cases[i].shown[0]; at++) {
            Test_Check(count_key(&rows, cases[i].shown[at]) >= 1, cases[i].shown[at]);
        }
    }
}

/** A bay moves the picture of the camera: the point where the model stands lands in the middle of the bay at every window shape. */
static void bay_pictures(void) {
    static const MwuiWiden widen = {.left = 0};
    static const float shapes[][2] = {{640, 480}, {1920, 1080}, {3440, 1440}};
    static const HonorsPoint bay = {51, 148};
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
        const float w = shapes[i][0], h = shapes[i][1], cell = mwui_square_cell(w, h, &widen);
        const MwuiRect at = Honors_BayPicture(w, h, &widen, HONORS_STAND_MEDAL, bay, 0.62f);
        const float x = at.x0 + (at.x1 - at.x0) * (HONORS_STAND_MEDAL.x + 6.0f) / 296.0f;
        const float y = at.y0 + (at.y1 - at.y0) * HONORS_STAND_MEDAL.y / 222.0f;
        Test_Check(fabsf(x - bay.x * cell) < 2.0f && fabsf(y - bay.y * cell) < 2.0f, "the model stands in its bay");
        Test_Check(fabsf((at.x1 - at.x0) / (at.y1 - at.y0) - 4.0f / 3.0f) < 0.01f, "and keeps its shape");
    }
}

int main(void) {
    static const HonorsSource source = {.count = award_count, .read = award_read, .medal = medal_when, .visit = visit, .career = career_read};
    UI_ScreensHonors();
    Honors_SetSource(&source);
    hub();
    awards_page();
    new_awards();
    bay_of_awards();
    locked();
    even_career();
    career_columns();
    stacked_career();
    arrows();
    career_page();
    career_window();
    new_career();
    zero_wins();
    kill_ratio();
    bay_pictures();
    HonorsWish wish;
    Test_Check(Honors_Action(HONORS_OWNER_HUB, &(MwuiAction){0}, &wish) == MOTECH_ERR_NOT_FOUND &&
                   Honors_Action(HONORS_OWNER_AWARDS, nullptr, &wish) == MOTECH_ERR_INVALID,
               "a page answers its own actions");
    return 0;
}
