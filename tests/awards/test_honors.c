/* SPDX-License-Identifier: GPL-3.0-or-later */
/* HONORS through the real registry and the real actions of the game: the hub opens on AWARDS and shows words alone, AWARDS has no
 * drawer and steps through four players, the CAREER CONSOLE opens with its left console alone and slides a drawer in whose words
 * follow what was pressed, and N64 MEDALS holds the medals of the cartridge and no hint. */
#include <math.h>
#include <string.h>

#include "game/include/PORT/ACHIEVEMENTS.H"
#include "game/include/PORT/MENU_SEAM.H"
#include "qcommon/com_format.h"
#include "test_check.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

enum { AWARDS_MOST = 40, TICKS = 40 };
static const double TICK = 1.0 / 60.0;

/* ---- the player and the awards ---------------------------------------------------------------------------------------- */

static int s_player, s_icons, s_award_count;
static bool s_medals[BADGES_MEDAL_TOTAL];
static HonorsAward s_awards[AWARDS_MOST];

int G_BadgesChoices(int *player) {
    *player = s_player;
    return MOTECH_OK;
}
void G_BadgesNext(void) {
    s_player = (s_player + 1) % BADGES_PLAYERS;
}
int G_BadgesPlayer(int player, BadgesPlayer *out) {
    *out = (BadgesPlayer){.rank = "ASSASSIN"};
    Com_Text(out->name, sizeof out->name, "SEAT%d", player + 1);
    memcpy(out->medal, s_medals, sizeof out->medal);
    return MOTECH_OK;
}
int G_BadgesStat(int player, int stat, int *value) {
    int medals = 0;
    for (int i = 0; i < BADGES_MEDAL_TOTAL; i++) {
        medals += s_medals[i];
    }
    *value = stat == BADGES_STAT_MEDALS ? medals : stat == BADGES_STAT_ICONS ? s_icons : 100 * player + stat;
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

/** What a player of a case has: the first medals, a count of icons, and the first awards of those there are. */
typedef struct Earned {
    int medals, icons, awards, held;
} Earned;

static void set_player(Earned earned) {
    const int medals = earned.medals, awards = earned.awards, held = earned.held;
    memset(s_medals, 0, sizeof s_medals);
    for (int i = 0; i < medals; i++) {
        s_medals[i] = true;
    }
    s_icons = earned.icons;
    s_award_count = awards;
    for (int i = 0; i < awards; i++) {
        s_awards[i] = (HonorsAward){.goal = "PLAY A MATCH ONLINE", .owner = "MONKEY WARS", .picture = "0180", .held = i < held,
                                    .when = i < held ? 1000 + i : 0};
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
static bool row_of(int id, UI_SceneRow *out) {
    static UI_SceneRow rows[UI_SCENE_MAX_BOXES];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, UI_SCENE_MAX_BOXES);
    Test_Check(count > 0, "the page solves");
    for (int i = 0; i < count; i++) {
        if (rows[i].id == id) {
            *out = rows[i];
            return true;
        }
    }
    return false;
}

static int badges_in_view(void) {
    UI_SceneRow row;
    int count = 0;
    for (int item = 0; item < BADGES_MEDAL_TOTAL + AWARDS_MOST; item++) {
        count += row_of(HONORS_ID_ITEM_FIRST + item, &row);
    }
    return count + row_of(HONORS_ID_ITEM_FIRST + HONORS_ITEM_ICONS, &row);
}

static int focus(void) {
    return UI_SceneFocus(UI_LAYER_MENU) - HONORS_ID_ITEM_FIRST;
}

static bool drawer_in(void) {
    UI_SceneRow row;
    return row_of(HONORS_ID_DRAWER, &row);
}

/* ---- the cases ---------------------------------------------------------------------------------------------------------- */

static void hub(void) {
    static const struct {
        int row, owner;
    } pages[] = {{0, HONORS_OWNER_AWARDS}, {1, HONORS_OWNER_CAREER}, {2, BADGES_OWNER}};
    set_player((Earned){.medals = 3, .icons = 0, .awards = 2, .held = 1});
    start(-1);
    Test_Check(top() == HONORS_OWNER_HUB && UI_SceneFocus(UI_LAYER_MENU) == HONORS_ID_AWARDS, "the cursor starts on AWARDS");
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        start(pages[i].row);
        Test_Check(top() == pages[i].owner, "a row opens its page");
        press(MWUI_IN_BACK);
        Test_Check(top() == HONORS_OWNER_HUB, "and the page leads back to the hub");
    }
    start(3);
    Test_Check(top() != HONORS_OWNER_HUB, "BACK leaves the hub");
}

static void awards_page(void) {
    HonorsModel model;
    set_player((Earned){.medals = 0, .icons = 0, .awards = 4, .held = 0});
    start(0);
    Test_Check(badges_in_view() == BADGES_MEDAL_TOTAL && focus() == HONORS_ITEM_AWARD, "a new player starts on the first goal");
    Test_Check(!Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model), "an award that is not earned has no model");
    press(MWUI_IN_ACCEPT);
    Test_Check(!drawer_in() && top() == HONORS_OWNER_AWARDS, "a press opens nothing on AWARDS");
    press(MWUI_IN_UP);
    Test_Check(focus() == HONORS_ITEM_AWARD, "up stops at the top");
    press(MWUI_IN_LEFT);
    Test_Check(focus() == 5, "left wraps to the last column");

    set_player((Earned){.medals = 3, .icons = 0, .awards = 4, .held = 2});
    start(0);
    Test_Check(focus() == HONORS_ITEM_AWARD + 1 && Honors_Model(HONORS_OWNER_AWARDS, 1920, 1080, &model) &&
                   model.item == HONORS_ITEM_AWARD + 1,
               "the page opens on the newest award and stands its model in the bay");
    press(MWUI_IN_OPTIONS);
    Test_Check(s_player == 1 && top() == HONORS_OWNER_AWARDS, "the strap shows the next player");
    press(MWUI_IN_OPTIONS);
    press(MWUI_IN_OPTIONS);
    press(MWUI_IN_OPTIONS);
    Test_Check(s_player == 0, "and comes round after four");
    const int before = focus();
    press(MWUI_IN_NEXT_PAGE);
    Test_Check(focus() == before, "a grid that fits does not turn");

    set_player((Earned){.medals = BADGES_MEDAL_TOTAL, .icons = 0, .awards = 40, .held = 40});
    start(0);
    const int first = focus();
    press(MWUI_IN_NEXT_PAGE);
    Test_Check(focus() != first, "the next page brings another badge under the cursor");
    press(MWUI_IN_PREV_PAGE);
    Test_Check(focus() == first, "and the previous page the one before");
    for (int i = 0; i < 11; i++) {
        press(MWUI_IN_NEXT_PAGE);
    }
    Test_Check(focus() == first, "eleven columns are one round");
}

static void career_page(void) {
    HonorsModel model;
    UI_SceneRow row;
    set_player((Earned){.medals = 0, .icons = 0, .awards = 3, .held = 0});
    start(1);
    Test_Check(badges_in_view() == 0 && !drawer_in() && !Honors_Model(HONORS_OWNER_CAREER, 1920, 1080, &model),
               "with nothing earned the console shows no locked place");
    set_player((Earned){.medals = 2, .icons = 7, .awards = 3, .held = 1});
    start(1);
    Test_Check(badges_in_view() == 4 && !drawer_in(), "it opens with the earned badges, one tile for the icons and no drawer");
    Test_Check(focus() == HONORS_ITEM_AWARD && row_of(HONORS_ID_ITEM_FIRST + HONORS_ITEM_ICONS, &row), "on the newest award");
    press(MWUI_IN_ACCEPT);
    Test_Check(drawer_in(), "a press on a badge slides the drawer in");
    press(MWUI_IN_UP);
    Test_Check(focus() == HONORS_ITEM_ICONS && drawer_in() && Honors_Model(HONORS_OWNER_CAREER, 1920, 1080, &model) &&
                   model.item == HONORS_ITEM_ICONS,
               "the open drawer follows the cursor to the icons");
    press(MWUI_IN_BACK);
    Test_Check(!drawer_in() && top() == HONORS_OWNER_CAREER, "back shuts the drawer first");
    press(MWUI_IN_OPTIONS);
    Test_Check(drawer_in(), "the strap input opens the career");
    press(MWUI_IN_OPTIONS);
    Test_Check(!drawer_in(), "and shuts it");
    press(MWUI_IN_BACK);
    Test_Check(top() == HONORS_OWNER_HUB, "back then leaves");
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
    static const HonorsAwards source = {award_count, award_read};
    UI_ScreensHonors();
    UI_ScreensTrials();
    Honors_SetAwards(&source);
    hub();
    awards_page();
    career_page();
    bay_pictures();
    HonorsWish wish;
    Test_Check(Honors_Action(HONORS_OWNER_HUB, &(MwuiAction){0}, &wish) == MOTECH_ERR_NOT_FOUND &&
                   Honors_Action(HONORS_OWNER_AWARDS, nullptr, &wish) == MOTECH_ERR_INVALID,
               "a page answers its own actions");
    return 0;
}
