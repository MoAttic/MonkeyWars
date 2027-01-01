/* SPDX-License-Identifier: GPL-3.0-or-later */
/* HONORS through the real registry and the real actions of the game: the hub opens on PLAYER AWARDS, which shows the
 * 50 classic medals of Player 1 at every visit. Its strap slides the other awards in and out and turns every badge once. The page
 * lights what was earned since the last visit until the cursor reaches it. CAREER STATS shows 14 numbers of Player 1 in three groups
 * with the rank in the lower bay, and no badge and no count of unlocks. */
#include <math.h>
#include <string.h>

#include "game/include/PORT/ACHIEVEMENTS.H"
#include "game/include/PORT/MENU_SEAM.H"
#include "qcommon/com_format.h"
#include "test_check.h"
#include "ui/screens/award_turn.h"
#include "ui/screens/console_page.h"
#include "ui/screens/honors_career.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/scroll_arrows.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include "ui/ui_shade.h"

enum { AWARDS_MOST = 40, TICKS = 90 };
static const double TICK = 1.0 / 60.0;

/* ---- the player and the awards ---------------------------------------------------------------------------------------- */

static int s_award_count;
static bool s_medals[BADGES_MEDAL_TOTAL];
static HonorsAward s_awards[AWARDS_MOST];
static int64_t s_opened, s_now = 5000; /* the last visit and the clock */
static HonorsCareer s_career;

static const char *s_name = "ALPHA"; /* of Player 1 */
/** The record of the cartridge holds no medal here, so what the page shows comes from the badge file. */
int G_BadgesPlayer(BadgesPlayer *out) {
    *out = (BadgesPlayer){.rank = "ASSASSIN"};
    Com_Text(out->name, sizeof out->name, "%s", s_name);
    return MOTECH_OK;
}
const char *G_BadgesMedalName(int medal) {
    return medal == 0 ? "ACHIEVEMENT ON PROVING GROUNDS" : "ANOTHER MEDAL";
}
void Awards_Prepare(void) {}

static int award_count(void) {
    return s_award_count;
}
static bool award_read(int index, HonorsAward *out) {
    if (index < 0 || index >= s_award_count) {
        return false;
    }
    *out = s_awards[index];
    return true;
}
/** The medals came with a Controller Pak, so they have no time. */
static HonorsMedal medal_read(int medal) {
    return (HonorsMedal){.held = s_medals[medal]};
}
static int64_t visit(void) {
    const int64_t before = s_opened;
    s_opened = s_now;
    return before;
}
static void career_read(HonorsCareer *out) {
    *out = s_career;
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
        s_awards[i] = (HonorsAward){.goal = "PLAY A MATCH ONLINE", .owner = "MONKEY WARS", .held = i < earned.held};
        s_awards[i].when = i < earned.held ? (HonorsWhen){1000 + i, "DEC 12"} : (HonorsWhen){0};
        Com_Text(s_awards[i].name, sizeof s_awards[i].name, "AWARD %d", i);
        Com_Text(s_awards[i].picture, sizeof s_awards[i].picture, "award/%d", i);
        Com_Text(s_awards[i].locked, sizeof s_awards[i].locked, "award/%d/locked", i);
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

/** Opens PLAYER AWARDS and calls the awards. */
static void start_all(void) {
    start(0);
    press(MWUI_IN_OPTIONS);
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

/** Counts the sockets and awards of a tree that are not drawn whole. */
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

/** Counts the flat badges of a tree by the height they have on the grid. One that turns under the steel is narrower. */
static int count_flat(const MwuiNode *node) {
    int count = node->kind == MWUI_IMAGE && node->cells.w <= 14.0f && node->cells.h == 14.0f;
    for (int i = 0; i < node->child_count; i++) {
        count += count_flat(&node->children[i]);
    }
    return count;
}

/** Counts them on PLAYER AWARDS. */
static int flat_badges(void) {
    int focus_id = 0;
    const UI_ScreenDef *def = &s_defs[HONORS_OWNER_AWARDS - HONORS_OWNER_HUB];
    return count_flat(def->build(def->state, &focus_id));
}

/** Finds the left edge of the button of a tree. */
static float find_button(const MwuiNode *node, int id) {
    float x = node->kind == MWUI_BUTTON && node->id == id ? node->cells.x : 0.0f;
    for (int i = 0; i < node->child_count && x == 0.0f; i++) {
        x = find_button(&node->children[i], id);
    }
    return x;
}

/** Finds that of a badge of PLAYER AWARDS, 0 while it is off the glass. */
static float place_of(int item) {
    int focus_id = 0;
    const UI_ScreenDef *def = &s_defs[HONORS_OWNER_AWARDS - HONORS_OWNER_HUB];
    return find_button(def->build(def->state, &focus_id), HONORS_ID_ITEM_FIRST + item);
}

/** Counts the badges that turn, notes their angles and checks that none is named twice. */
static int coins(float *angles) {
    bool seen[HONORS_ITEMS_MOST] = {false};
    HonorsCoin coin;
    int count = 0;
    while (Honors_Coin(HONORS_OWNER_AWARDS, 1920, 1080, count, &coin)) {
        Test_Check(!seen[coin.item] && coin.angle > 0.0f && coin.angle < 360.0f, "a badge turns once");
        Test_Check(coin.picture.x1 > coin.picture.x0 && coin.picture.y1 > coin.picture.y0, "in a box of its own");
        seen[coin.item] = true;
        if (angles != nullptr) {
            angles[coin.item] = coin.angle;
        }
        count++;
    }
    Test_Check(!Honors_Coin(HONORS_OWNER_CAREER, 1920, 1080, 0, &coin) && !Honors_Coin(HONORS_OWNER_AWARDS, 0, 0, 0, &coin) &&
                   !Honors_Coin(HONORS_OWNER_AWARDS, 1920, 1080, -1, &coin),
               "on this page alone");
    return count;
}

static void step(void) {
    UI_SceneStep(TICK, nullptr);
    Test_Check(Honors_Step(TICK) == MOTECH_OK, "a step is taken");
}

/** Sends an input and takes no step. */
static void press_now(MwuiInput input) {
    Test_Check(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK, "an input is answered");
}

/** Counts the tabs of a tree, and those of them that call the player. */
static int count_tabs(const MwuiNode *node, bool calling) {
    const bool light = calling ? node->lights == MWUI_LIGHTS_ALWAYS : node->lights != MWUI_LIGHTS_NONE;
    const bool tab = node->kind == MWUI_IMAGE && node->text_key != nullptr && strncmp(node->text_key, "shade/tab/", strlen("shade/tab/")) == 0;
    int count = tab && light;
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

/** Moves the cursor from the first medal to the first award, which stands beside the last two medals. */
static void to_awards(void) {
    Test_Check(focus() == 0, "the cursor starts on the first medal");
    for (int i = 0; i < 8; i++) {
        press(MWUI_IN_DOWN);
    }
    Test_Check(focus() == 48, "the last row starts with a medal");
    press(MWUI_IN_RIGHT);
    press(MWUI_IN_RIGHT);
    Test_Check(focus() == HONORS_ITEM_AWARD, "and its third badge is the first award");
}

/** The goal of an award stands in lines of one size, and a locked award says so. A badge knows its face. */
static void bay_of_awards(void) {
    HonorsModel model;
    HonorsFace face;
    set_player((Earned){.medals = 1, .awards = 2, .held = 1});
    Com_Text(s_awards[1].goal, sizeof s_awards[1].goal, "FINISH A MATCH WITH 4 PLAYERS ON ONE SCREEN");
    start_all();
    Test_Check(Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model) && model.item == 0, "an earned medal turns in the bay");
    to_awards();
    Test_Check(shown("=NOT EARNED YET") == 0 && Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model) && model.item == HONORS_ITEM_AWARD,
               "and so does an earned award, which does not say it is locked");
    press(MWUI_IN_RIGHT);
    Test_Check(focus() == HONORS_ITEM_AWARD + 1 && shown("=NOT EARNED YET") == 1, "a locked award says it is not earned");
    Test_Check(!Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model), "and has no model");
    Test_Check(shown("=FINISH A MATCH") == 1 && shown("=WITH 4 PLAYERS") == 1 && shown("=ON ONE SCREEN") == 1,
               "a long goal is cut into three lines that fit the bay");
    Test_Check(even_lines() == 3, "which draw at one size");
    Test_Check(Honors_Face(0, &face) && face.held && strcmp(face.medal, "0107") == 0, "an earned medal shows its picture");
    Test_Check(Honors_Face(1, &face) && !face.held && strcmp(face.medal, UI_ART_SOCKET) == 0, "an open one its socket");
    Test_Check(Honors_Face(HONORS_ITEM_AWARD, &face) && face.held && face.medal == nullptr, "an award is named by the game");
    Test_Check(!Honors_Face(HONORS_ITEM_AWARD + 2, &face) && !Honors_Face(-1, &face), "and no other badge has a face");
}

/** The trophy shows how many of its icons the player has, in white under the goal. No other award shows a count. */
static void icon_count(void) {
    set_player((Earned){.medals = 21, .awards = 4, .held = 0});
    Com_Text(s_awards[0].goal, sizeof s_awards[0].goal, "EARN 50 MEDALS AND 36 ICONS");
    Com_Text(s_awards[0].count, sizeof s_awards[0].count, "12 OF 36 ICONS");
    start_all();
    Test_Check(shown("=12 OF 36 ICONS") == 0, "a medal has no count");
    to_awards();
    Test_Check(shown("=EARN 50 MEDALS") == 1 && shown("=AND 36 ICONS") == 1 && shown("=12 OF 36 ICONS") == 1, "the count stands with the goal");
    press(MWUI_IN_RIGHT);
    Test_Check(shown("=12 OF 36 ICONS") == 0, "and goes with it");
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

/** A badge that is not earned looks one way at every place of the page: a medal is its empty socket and an award is its own medal in
 * dark steel. Both are whole, stand large in the upper bay under the cursor and say in the lower one that they are not earned. */
static void locked(void) {
    set_player((Earned){.medals = 2, .awards = 5, .held = 2});
    start_all();
    to_awards();
    Test_Check(shown(UI_ART_SOCKET) == 48 && shown("award/2/locked") == 1 && shown("award/4/locked") == 1,
               "a socket for each open medal and a dark medal for each open award");
    Test_Check(shown("award/1") == 1 && shown("award/1/locked") == 0 && shown("award/2") == 0, "each award is drawn one way");
    Test_Check(faint() == 0, "no badge of the page is faint");
    press(MWUI_IN_RIGHT);
    press(MWUI_IN_RIGHT);
    Test_Check(focus() == HONORS_ITEM_AWARD + 2 && shown("award/2/locked") == 2, "a locked award shows its dark medal in the bay too");
    Test_Check(shown("=NOT EARNED YET") == 1 && shown("=AWARD 2") == 1 && faint() == 0, "with its name and its goal");
    press(MWUI_IN_UP);
    Test_Check(focus() == 46 && shown(UI_ART_SOCKET) == 49, "an open medal shows its socket there");
    Test_Check(shown("=NOT EARNED YET") == 1 && shown("honors.dots") == 1 && faint() == 0, "and says that it is not earned");

    /* A page that scrolls runs on past both ends of the glass, with the same pictures. */
    set_player((Earned){.awards = 40});
    start_all();
    Test_Check(focus() == 0 && tabs(false) == 2, "ten columns scroll");
    for (int i = 0; i < 10; i++) {
        Test_Check(faint() == 0 && shown("award/0") == 0 && flat_badges() > badges_in_view(), "the columns at both sides are drawn as the others are");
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

/** The page opens with the 50 classic medals. */
static void classic_page(void) {
    set_player((Earned){.medals = 3, .awards = 4, .held = 0});
    start(0);
    Test_Check(badges_in_view() == BADGES_MEDAL_TOTAL && focus() == 0 && !row_of(HONORS_ID_ITEM_FIRST + HONORS_ITEM_AWARD),
               "the page opens with the medals of the cartridge alone, on the first of them");
    Test_Check(shown("=ALL AWARDS") == 1 && shown("=CLASSIC") == 0, "the strap names what it brings");
    Test_Check(shown("=ALPHA") == 1 && shown("=WIN 2 MATCHES") == 1, "with the name of Player 1 and the goal of the medal");
    press(MWUI_IN_LEFT);
    Test_Check(focus() == 5, "left of the first column is the last medal");
    s_name = "";
    start(0);
    Test_Check(shown("=PLAYER1") == 1, "a player with no saved name is PLAYER1");
    s_name = "ALPHA";
}

/** Finds the left end of the glass in the window of the scene. */
static float glass_left(void) {
    float width = 0.0f, height = 0.0f;
    UI_SceneTarget(&width, &height);
    return 102.0f - 0.5f * (width / height * (float)MWUI_PAGE_ROWS - (float)MWUI_PAGE_COLUMNS);
}

/** Checks that the coins of a picture are one angle and lie on the glass alone, and gives their number. */
static int coins_alike(float *angle) {
    float angles[HONORS_ITEMS_MOST] = {0.0f};
    const int turning = coins(angles);
    const float left = glass_left(), right = 366.0f - left; /* the glass is 102 cells from the left side and 20 from the right one */
    *angle = 0.0f;
    for (int item = 0; item < BADGES_MEDAL_TOTAL + s_award_count; item++) {
        if (angles[item] == 0.0f) {
            continue;
        }
        const float x = place_of(item);
        Test_Check(*angle == 0.0f || angles[item] == *angle, "all badges turn as one");
        Test_Check(x > left - 0.01f && x + 19.0f < right + 0.01f, "no coin lies on the steel");
        *angle = angles[item];
    }
    return turning;
}

/** The strap slides the awards in. Every one of the 54 badges makes one full turn with the slide, and each is drawn once in every
 * picture: flat, or as a coin while it turns. The medals go to the left end of the glass, and the awards come to them from the right.
 * The badge in the bay goes on. The next visit opens with the medals alone again. */
static void expand(void) {
    enum { BADGES = BADGES_MEDAL_TOTAL + 4, FRAMES = 40, SLIDE = 24 };
    static const int followed[] = {0, 48, 49, HONORS_ITEM_AWARD, HONORS_ITEM_AWARD + 3};
    enum { FOLLOWED = sizeof followed / sizeof followed[0] };
    const float left_end = glass_left();
    float place[FRAMES + 1][FOLLOWED] = {{0.0f}};
    float before = 0.0f;
    HonorsModel model;
    set_player((Earned){.medals = 21, .awards = 4, .held = 2});
    start(0);
    Test_Check(coins(nullptr) == 0 && flat_badges() == BADGES_MEDAL_TOTAL, "nothing turns before the strap");
    press_now(MWUI_IN_OPTIONS);
    Test_Check(shown("=CLASSIC") == 1 && shown("=ALL AWARDS") == 0 && focus() == 0, "the strap leads back, and the cursor stays");
    for (int tick = 0; tick <= FRAMES; tick++) {
        float angle = 0.0f;
        if (tick > 0) {
            step();
        }
        const int turning = coins_alike(&angle);
        Test_Check(turning + flat_badges() == BADGES, "every badge is drawn once");
        Test_Check((turning > 0) == (tick > 0 && tick < SLIDE), "the turn starts with the slide and ends with it");
        Test_Check(turning == 0 || angle > before, "it goes one way");
        Test_Check(tick != SLIDE - 1 || (turning == BADGES && angle > 359.0f), "and all the way round");
        Test_Check(Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model) && model.item == 0, "the badge in the bay goes on");
        before = angle;
        for (int i = 0; i < FOLLOWED; i++) {
            place[tick][i] = place_of(followed[i]);
        }
    }
    for (int i = 0; i < FOLLOWED; i++) {
        static const int columns[FOLLOWED] = {0, 0, 1, 2, 5};
        Test_Check(fabsf(place[FRAMES][i] - left_end - 28.5f * (float)columns[i]) < 0.01f, "the page starts at the left end of the glass");
        for (int tick = 1; tick <= FRAMES; tick++) {
            const float moved = place[tick - 1][i] - place[tick][i];
            Test_Check(place[tick - 1][i] == 0.0f || moved >= 0.0f, "all slide to the left");
            Test_Check(tick <= SLIDE || fabsf(moved) < 0.001f, "and stand once the turn is over");
        }
    }
    Test_Check(place[0][0] - place[FRAMES][0] > 28.5f && fabsf(place[0][1] - place[0][0] - 2.0f * 28.5f) < 0.01f && place[0][3] == 0.0f,
               "the slide starts with the page of the cartridge in the middle");

    press(MWUI_IN_BACK);
    press_now(MWUI_IN_ACCEPT);
    for (int tick = 0; tick < TICKS; tick++) {
        step();
        Test_Check(coins(nullptr) == 0, "the next visit turns nothing");
    }
    Test_Check(badges_in_view() == BADGES_MEDAL_TOTAL && focus() == 0 && shown("=ALL AWARDS") == 1, "and opens with the medals alone");
}

/** The strap slides the awards away again, and every badge turns back with them. A cursor on an award goes to the nearest medal. */
static void collapse(void) {
    enum { SLIDE = 24 };
    float angle = 0.0f, before = 360.0f;
    set_player((Earned){.medals = 21, .awards = 4, .held = 2});
    start_all();
    to_awards();
    press(MWUI_IN_RIGHT);
    press(MWUI_IN_RIGHT);
    Test_Check(focus() == HONORS_ITEM_AWARD + 2, "the cursor stands on the third award");
    press_now(MWUI_IN_OPTIONS);
    Test_Check(focus() == 46, "it goes to the medal above it");
    for (int tick = 1; tick <= SLIDE + 6; tick++) {
        step();
        const int turning = coins_alike(&angle);
        Test_Check((turning > 0) == (tick < SLIDE) && (turning == 0 || angle < before), "the badges turn back for as long as it takes");
        const int drawn = turning + flat_badges();
        const bool last = tick == SLIDE && drawn == BADGES_MEDAL_TOTAL; /* the sum of the ticks may end just before the slide does */
        Test_Check(last || drawn == BADGES_MEDAL_TOTAL + (tick <= SLIDE ? 4 : 0), "the awards are drawn until they are gone");
        Test_Check(tick < SLIDE - 1 || place_of(HONORS_ITEM_AWARD) == 0.0f, "and are off the glass by then");
        before = angle;
    }
    Test_Check(badges_in_view() == BADGES_MEDAL_TOTAL && shown("=ALL AWARDS") == 1 && focus() == 46, "the medals stand alone");

    /* A second press on the way turns the slide and the turn around where they stand, and leaving the page ends every motion. */
    press_now(MWUI_IN_OPTIONS);
    for (int tick = 0; tick < 6; tick++) {
        step();
    }
    (void)coins_alike(&before);
    press_now(MWUI_IN_OPTIONS);
    (void)coins_alike(&angle);
    Test_Check(fabsf(angle - before) < 0.1f && shown("=ALL AWARDS") == 1, "the way back starts where the badges are");
    step();
    (void)coins_alike(&angle);
    Test_Check(angle < before, "and unwinds the turn");
    settle();
    Test_Check(badges_in_view() == BADGES_MEDAL_TOTAL && coins(nullptr) == 0, "to the medals alone");
    press_now(MWUI_IN_OPTIONS);
    for (int tick = 0; tick < 6; tick++) {
        step();
    }
    Test_Check(coins(nullptr) > 0, "badges turn");
    press_now(MWUI_IN_BACK);
    Test_Check(coins(nullptr) == 0, "and the doors take the page away with all of them flat");
    settle();
}

/** With no awards the strap leads nowhere and is bare. */
static void bare_strap(void) {
    static const MwuiAction strap = {.kind = MWUI_ACT_ACTIVATE, .id = HONORS_ID_STRAP};
    HonorsWish wish;
    set_player((Earned){.medals = 3});
    start(0);
    Test_Check(Honors_Action(HONORS_OWNER_AWARDS, &strap, &wish) == MOTECH_OK && shown("=ALL AWARDS") == 0 && shown("=CLASSIC") == 0 &&
                   shown(PAGE_STRAP_CAP_KEY) == 0,
               "a program with the medals alone has no strap");
}

static void awards_page(void) {
    HonorsModel model;
    set_player((Earned){.medals = 0, .awards = 4, .held = 0});
    start_all();
    Test_Check(badges_in_view() == BADGES_MEDAL_TOTAL + 4, "all 54 badges are in view");
    to_awards();
    Test_Check(!Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model), "an award that is not earned has no model");
    Test_Check(shown("=PLAY A MATCH") == 1 && shown("=MONKEY WARS") == 1 && shown("=EARNED DEC 12") == 0, "its goal stands in the lower bay");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == HONORS_ITEM_AWARD, "down stops at the foot");
    press(MWUI_IN_LEFT);
    Test_Check(focus() == 49, "left leads to the medals");
    for (int i = 0; i < 5; i++) {
        press(MWUI_IN_RIGHT);
    }
    Test_Check(focus() == 48, "right wraps to the first column past the last award");
    const int before = focus();
    Test_Check(!shifts_aloud(MWUI_IN_NEXT_PAGE), "a grid that fits is silent");
    Test_Check(focus() == before && tabs(false) == 0, "a grid that fits does not turn and has no tabs");

    set_player((Earned){.medals = BADGES_MEDAL_TOTAL, .awards = 40, .held = 40});
    start_all();
    const int first = focus();
    Test_Check(shifts_aloud(MWUI_IN_NEXT_PAGE), "a shift of the grid is heard");
    Test_Check(focus() != first, "the next page brings another badge under the cursor");
    press(MWUI_IN_PREV_PAGE);
    Test_Check(focus() == first, "and the previous page the one before");
    for (int i = 0; i < 10; i++) {
        press(MWUI_IN_NEXT_PAGE);
    }
    Test_Check(focus() == first && tabs(false) == 2, "ten columns are one round, with a tab on each side");
    press(MWUI_IN_OPTIONS);
    Test_Check(badges_in_view() == BADGES_MEDAL_TOTAL && tabs(false) == 0, "the medals alone need no tabs");
    press(MWUI_IN_OPTIONS);
    Test_Check(badges_in_view() > BADGES_MEDAL_TOTAL && tabs(false) == 2, "and all awards bring them back");

    /* A page that turns while the awards still slide puts them in their places. */
    press(MWUI_IN_OPTIONS);
    press_now(MWUI_IN_OPTIONS);
    step();
    Test_Check(coins(nullptr) > 0, "the awards are on their way");
    press_now(MWUI_IN_NEXT_PAGE);
    Test_Check(coins(nullptr) == 0 && focus() == 1, "and stand as the page turns");
    settle();
    press_now(MWUI_IN_OPTIONS);
    step();
    press_now(MWUI_IN_RIGHT);
    Test_Check(focus() == 2, "the cursor moves among the medals while they leave");
    settle();
    Test_Check(focus() == 2 && badges_in_view() == BADGES_MEDAL_TOTAL, "and stays there");
}

/** Finds whether the words of the strap are gold. */
static bool strap_calls(const MwuiNode *node) {
    bool gold = node->text_key != nullptr && strcmp(node->text_key, "=ALL AWARDS") == 0 && node->bank == UI_FONT_STYLE_THIN_GOLD;
    for (int i = 0; i < node->child_count; i++) {
        gold = strap_calls(&node->children[i]) || gold;
    }
    return gold;
}

/** Tells it of the page that is open. */
static bool strap_gold(void) {
    int focus_id = 0;
    const UI_ScreenDef *def = &s_defs[HONORS_OWNER_AWARDS - HONORS_OWNER_HUB];
    return strap_calls(def->build(def->state, &focus_id));
}

/** What was earned since the last visit glows until the cursor reaches it, and one visit ends them all. While it waits out of view the
 * strap that leads to it is gold. */
static void new_awards(void) {
    HonorsModel model;
    set_player((Earned){.medals = 3, .awards = 4, .held = 3});
    s_opened = 1000; /* the first award is older than the visit, the next two are new */
    start(0);
    Test_Check(shown(HONORS_GLOW_KEY) == 0 && strap_gold(), "new awards out of view call from the strap");
    press(MWUI_IN_OPTIONS);
    Test_Check(shown(HONORS_GLOW_KEY) == 2 && !strap_gold(), "and glow once they are there");
    to_awards();
    Test_Check(shown("=EARNED DEC 12") == 1 && Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model) && model.item == HONORS_ITEM_AWARD,
               "an earned one tells its day and turns in the bay");
    press(MWUI_IN_RIGHT);
    Test_Check(focus() == HONORS_ITEM_AWARD + 1 && shown(HONORS_GLOW_KEY) == 1, "the light goes out as the cursor reaches it");
    press(MWUI_IN_BACK);
    press(MWUI_IN_ACCEPT);
    Test_Check(top() == HONORS_OWNER_AWARDS && shown(HONORS_GLOW_KEY) == 0, "the next visit finds nothing new");
    Test_Check(shown("=ALL AWARDS") == 1 && !strap_gold(), "so the strap is plain");

    set_player((Earned){.medals = BADGES_MEDAL_TOTAL, .awards = 40, .held = 40});
    s_opened = 1038; /* the last award alone is new, in the tenth column */
    start_all();
    Test_Check(tabs(true) == 1, "the tab that leads to it calls");
    press(MWUI_IN_NEXT_PAGE);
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

/** Reads the alpha of the black over the window of the fighter, 0 for whole and -1 for none, and checks that the window is the whole
 * upper bay. */
static int black_over(const MwuiNode *node, int *windows) {
    int black = -1;
    const bool whole = node->cells.x == 18.0f && node->cells.y == 15.0f && node->cells.w == 66.0f && node->cells.h == 80.0f;
    if (node->kind == MWUI_VIEWPORT) {
        Test_Check(whole, "the window takes the whole bay");
        (*windows)++;
    }
    if (node->kind == MWUI_FILL && whole) {
        black = node->alpha;
    }
    for (int i = 0; i < node->child_count; i++) {
        const int inner = black_over(&node->children[i], windows);
        black = inner >= 0 ? inner : black;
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

/** The window of CAREER STATS is whole and clear from the first picture of the page to the last, and black while its fighter loads. */
static void career_window(void) {
    bool *waits = &UI_SelectStateGet()->career_waits;
    set_player((Earned){.medals = 5});
    UI_ScreenReset();
    UI_SceneClearAll();
    Test_Check(UI_ScreenOpen(HONORS_OWNER_HUB) == MOTECH_OK, "the hub opens");
    settle();
    press(MWUI_IN_DOWN);
    press_now(MWUI_IN_ACCEPT);
    for (int i = 0; i < TICKS; i++) {
        Test_Check(career_black() == -1, "nothing in the window moves on its own while the doors bring it and after");
        step();
    }
    *waits = true;
    for (int i = 0; i < 20; i++) {
        step();
        Test_Check(career_black() == 0, "the window is black while the fighter loads");
    }
    *waits = false;
    step();
    Test_Check(career_black() == -1, "and clears once the fighter is there");
    press(MWUI_IN_BACK);
    Test_Check(top() == HONORS_OWNER_HUB, "back leaves");
}

static void career_page(void) {
    static const char *const words[] = {
        "=COMBAT",   "=KILLS",         "=DEATHS",   "=K/D RATIO",          "=ENEMIES KILLED", "=ENEMIES GIBBED", "=ACCURACY",
        "=RECORD",   "=WINS",          "=WIN RATE", "=MATCHES PLAYED",     "=SNIPE KILLS",    "=MONKEYS KILLED", "=CHICKENS KILLED",
        "=SPECIALS", "=SUICIDES",      "=ASSASSIN", "=LONGEST KILLSTREAK", "=ALPHA",        "=MOST PLAYED",    "=TUROK",
        "=1.40",     "=41%",           "=80%",           "=1204",     "=142 MATCHES",        "=17",             "=834"};
    static const char *const unlocks[] = {"=UNLOCKS", "=MEDALS", "=ICONS", "=COSTUMES", UI_ART_SOCKET, "=RANK", "=ALL AWARDS", PAGE_STRAP_CAP_KEY};
    HonorsModel model;
    set_player((Earned){.medals = 5, .awards = 3, .held = 3});
    s_career = (HonorsCareer){.matches = 1042, .wins = 834, .kills = 681, .deaths = 488, .killed = 1204, .gibbed = 213, .snipes = 58, .monkeys = 37, .suicides = 22,
                              .streak = 17, .shots = 1000, .hits = 419, .fighter = 7, .fighter_matches = 142, .fighter_name = "TUROK"};
    start(1);
    for (size_t i = 0; i < sizeof words / sizeof words[0]; i++) {
        Test_Check(shown(words[i]) == 1, words[i]);
    }
    for (size_t i = 0; i < sizeof unlocks / sizeof unlocks[0]; i++) {
        Test_Check(shown(unlocks[i]) == 0, unlocks[i]);
    }
    Test_Check(badges_in_view() == 0 && !Honors_Model(HONORS_OWNER_CAREER, 1920, 1080, &model), "the page shows no badge");
    Test_Check(row_of(HONORS_ID_VIEW) && Honors_Fighter() == 7, "the fighter has a window");
    MwuiRect box;
    const MwuiRect target = {0, 0, 1920, 1080};
    const MwuiRect bay = mwui_square_box(target, &k_honors_widen, (MwuiCells){18, 15, 66, 80}, MWUI_HOLD_LEFT);
    Test_Check(UI_SelectViewportRect(UI_SELECT_ID_CAREER_VIEW, 1920, 1080, &box) == MOTECH_OK && box.x0 == bay.x0 && box.x1 == bay.x1 &&
                   box.y0 == bay.y0 && box.y1 == bay.y1,
               "which is the whole upper bay once it stands open");
    int focus_id = 0;
    const UI_ScreenDef *def = &s_defs[HONORS_OWNER_CAREER - HONORS_OWNER_HUB];
    Test_Check(UI_SceneFocus(UI_LAYER_MENU) == HONORS_ID_STRAP && count_highlights(def->build(def->state, &focus_id)) == 0,
               "the focus rests on nothing that is drawn");
    static const MwuiInput idle[] = {MWUI_IN_ACCEPT, MWUI_IN_OPTIONS, MWUI_IN_NEXT_PAGE};
    for (size_t i = 0; i < sizeof idle / sizeof idle[0]; i++) {
        press(idle[i]);
        Test_Check(top() == HONORS_OWNER_CAREER && shown("=ALPHA") == 1 && Honors_Fighter() == 7,
                   "the page shows Player 1 alone, and no button changes that");
    }
    s_name = "";
    Test_Check(shown("=PLAYER1") == 1, "a player with no saved name is PLAYER1");
    s_name = "ALPHA";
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

/** A page moves the picture of the camera: the point where the model stands lands in its place at every window shape. */
static void bay_pictures(void) {
    static const MwuiWiden widen = {.left = 0};
    static const float shapes[][2] = {{640, 480}, {1920, 1080}, {3440, 1440}};
    static const HonorsPoint bay = {51, 148};
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; i++) {
        const float w = shapes[i][0], h = shapes[i][1], cell = mwui_square_cell(w, h, &widen);
        const MwuiRect at = Honors_Picture(w, h, &widen, HONORS_STAND_MEDAL, bay, 0.62f, MWUI_HOLD_LEFT);
        const float x = at.x0 + (at.x1 - at.x0) * (HONORS_STAND_MEDAL.x + 6.0f) / 296.0f;
        const float y = at.y0 + (at.y1 - at.y0) * HONORS_STAND_MEDAL.y / 222.0f;
        Test_Check(fabsf(x - bay.x * cell) < 2.0f && fabsf(y - bay.y * cell) < 2.0f, "the model stands in its bay");
        Test_Check(fabsf((at.x1 - at.x0) / (at.y1 - at.y0) - 4.0f / 3.0f) < 0.01f, "and keeps its shape");
    }
}

int main(void) {
    static const HonorsSource source = {.count = award_count, .read = award_read, .medal = medal_read, .visit = visit, .career = career_read};
    UI_ScreensHonors();
    Honors_SetSource(&source);
    hub();
    classic_page();
    expand();
    collapse();
    bare_strap();
    awards_page();
    new_awards();
    bay_of_awards();
    icon_count();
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
