/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The HONORS hub, PLAYER AWARDS and CAREER STATS as UI_Scene trees. See honors_screens.h.
 *
 * PLAYER AWARDS is the page of the cartridge with more badges on it: the same steel, the same six columns and nine rows, smaller
 * badges and more glass between them. CAREER STATS wears the same steel. Every box is in cells of the menu grid.
 */
#include "ui/screens/honors_screens.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/archive_art.h"
#include "ui/bay_motion.h"
#include "ui/screens/console_page.h"
#include "ui/screens/honors_career.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/scroll_arrows.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

static_assert(AWARD_SLOTS_MEDALS == BADGES_MEDAL_TOTAL, "PLAYER AWARDS has a place for every medal of the cartridge");

/** The most items of the grid. */
constexpr int ITEMS_MOST = AWARD_SLOTS_MEDALS + AWARD_SLOTS_AWARDS;
/** The medals of the maps, which come before those of the feats. */
constexpr int MAP_MEDALS = 36;

/** The page on show. One page is open at a time, so there is one state. */
static struct Page {
    int player;
    BadgesPlayer shown;
    int awards;
    BadgeGrid grid;
    bool glows[ITEMS_MOST]; /* what was earned since the last visit, until the cursor reaches it */
    HonorsCareerView career;
    BayMotion bay; /* the window on the fighter opens as the page comes */
    bool lands;    /* the bay sounds as it stands, after a change of the player */
} s_page;

static HonorsSource s_source;

/**
 * Says where the awards and the counters come from.
 * @param source The calls, or nullptr for the medals alone.
 */
void Honors_SetSource(const HonorsSource *source) {
    s_source = source != nullptr ? *source : (HonorsSource){0};
}

/* ---- the hub, owner 20053 ------------------------------------------------------------------------------------------- */

/** The words of the pages the cartridge has none for. */
static const struct {
    const char *key, *words;
} k_words[] = {
    {"honors.awards", "PLAYER AWARDS"},
    {"honors.career", "CAREER STATS"},
    {"honors.back", "BACK"},
};

/* The hub has the glass, the rows and the letters of the main menu it opens from. */
#define HUB_ROW(row, key) {.kind = MWUI_BUTTON, .id = (row), .text_key = (key), .min_h = 22.1f, .letters = 1.18f}
#define HUB_SPACER {.kind = MWUI_SPACER, .weight = 1.0f}

/**
 * Builds the hub. It opens with the cursor on PLAYER AWARDS and keeps the row it was left by.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root.
 */
static const MwuiNode *build_hub(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        HUB_ROW(HONORS_ID_AWARDS, "honors.awards"),
        HUB_ROW(HONORS_ID_CAREER, "honors.career"),
        {.kind = MWUI_SPACER, .min_h = 22.1f},
        HUB_ROW(HONORS_ID_BACK, "honors.back"),
    };
    static const MwuiNode column[] = {
        HUB_SPACER,
        {.kind = MWUI_PANEL, .min_w = 173.3f, .pad_y = 9.2f, MWUI_CHILDREN(rows)},
        HUB_SPACER,
    };
    static const MwuiNode root = {.kind = MWUI_VBOX, MWUI_CHILDREN(column)};
    (void)state;
    if (*focus_id == 0) {
        *focus_id = HONORS_ID_AWARDS;
    }
    return &root;
}

/* ---- what the pages show -------------------------------------------------------------------------------------------- */

/**
 * Reads an award.
 * @param item The item.
 * @param out Receives it.
 * @return False for an item that is no award.
 */
static bool read_award(int item, HonorsAward *out) {
    const int index = item - HONORS_ITEM_AWARD;
    return index >= 0 && index < s_page.awards && s_source.read(s_page.player, index, out);
}

/**
 * Tells whether an item is a medal of the cartridge.
 * @param item The item, or BADGE_GRID_NONE.
 * @return True for one.
 */
static bool is_medal(int item) {
    return item >= 0 && item < BADGES_MEDAL_TOTAL;
}

/**
 * Tells whether an item is earned.
 * @param item The item, or BADGE_GRID_NONE.
 * @return True when it is.
 */
static bool item_held(int item) {
    HonorsAward award;
    if (is_medal(item)) {
        return s_page.shown.medal[item];
    }
    return read_award(item, &award) && award.held;
}

/**
 * Tells when an item was earned.
 * @param item The item.
 * @return The time, with nothing in it for an item that is not earned or has no time.
 */
static HonorsWhen item_when(int item) {
    HonorsAward award;
    if (is_medal(item)) {
        const bool known = s_page.shown.medal[item] && s_source.medal != nullptr;
        return known ? s_source.medal(s_page.player, item) : (HonorsWhen){0};
    }
    return read_award(item, &award) && award.held ? award.when : (HonorsWhen){0};
}

/**
 * Reads the player on show and the awards there are.
 * @return MOTECH_OK or the refusal of the game.
 */
static int read_player(void) {
    int status = G_BadgesChoices(&s_page.player);
    if (status == MOTECH_OK) {
        status = G_BadgesPlayer(s_page.player, &s_page.shown);
    }
    if (s_page.shown.name[0] == '\0') { /* a seat nobody has named */
        Com_Text(s_page.shown.name, sizeof s_page.shown.name, "PLAYER%d", s_page.player + 1);
    }
    const int awards = s_source.count != nullptr ? s_source.count() : 0;
    s_page.awards = awards < AWARD_SLOTS_AWARDS ? awards : AWARD_SLOTS_AWARDS;
    return status;
}

/**
 * Reads the career of the player on show.
 * @return MOTECH_OK or the refusal of the game.
 */
static int read_career(void) {
    HonorsCareerView *view = &s_page.career;
    const struct {
        int stat, *value;
    } counts[] = {{BADGES_STAT_KILLS, &view->kills}, {BADGES_STAT_DEATHS, &view->deaths}};
    int status = MOTECH_OK;
    *view = (HonorsCareerView){.name = s_page.shown.name, .rank = s_page.shown.rank};
    for (size_t i = 0; status == MOTECH_OK && i < sizeof counts / sizeof counts[0]; i++) {
        status = G_BadgesStat(s_page.player, counts[i].stat, counts[i].value);
    }
    if (s_source.career != nullptr) {
        s_source.career(s_page.player, &view->career);
    }
    return status;
}

/* ---- the steel of both pages ---------------------------------------------------------------------------------------- */

/** The glass, and the button of the strap, which draws nothing. It leaves the cursor where it stands. */
static const MwuiNode k_glass[] = {
    PAGE_WIDE_GLASS(90, 18, 187, 183),
    PAGE_WIDE_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 18, 0, 183, 18, 201),
    PAGE_WIDE_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 255, 18, 0, 183, 18, 201),
    {.kind = MWUI_BUTTON, .id = HONORS_ID_STRAP, .bare = 1, .strap = 1, .press = MWUI_PRESS_KEEPS, .hold = MWUI_HOLD_LEFT,
     .cells = {15, 103, 62, 15}},
};
static const MwuiNode k_steel[] = {
    PAGE_PICTURE(UI_ART_CONSOLE_LEFT, 2, 2, 100, 217),
    PAGE_CONSOLE_BAR,
};
static const MwuiNode k_upper_bay[] = {PAGE_BAY_GLASS(18, 15, 66, 80)};
static const MwuiNode k_lower_bay[] = {PAGE_BAY_GLASS(18, 128, 66, 79)};
/** The words of the strap and its keycap. */
static const MwuiNode k_strap[] = {
    PAGE_STRAP_WORDS("honors.players"),
    PAGE_STRAP_KEYCAP,
};

/** The pages the steel takes. */
constexpr int STEEL_PAGES = 3;

/** The glass, which lies under all else. The button in it comes before every badge, so it is the row a lost focus goes back to. */
static const MwuiNode k_glass_page = {.kind = MWUI_PAGE, MWUI_CHILDREN(k_glass)};

/**
 * Builds the steel, the lower bay and the words of the strap.
 * @param pages Receives STEEL_PAGES pages.
 * @return STEEL_PAGES.
 */
static int build_steel(MwuiNode pages[STEEL_PAGES]) {
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_steel)};
    pages[1] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_lower_bay)};
    pages[2] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_strap)};
    return STEEL_PAGES;
}

/** The glass between the console and the bar, in cells of a page of the menu grid. */
typedef struct Glass {
    float left, right;
} Glass;

/**
 * Finds the glass in the window. Its boxes keep to the middle of the page, so the doors of the page hide them while they move.
 * @return The glass, that of the menu grid before there is a target.
 */
static Glass glass_now(void) {
    float width = 0.0f, height = 0.0f;
    UI_SceneTarget(&width, &height);
    const bool sized = width > 0.0f && height > 0.0f;
    const float columns = sized ? mwui_square_columns(width, height, &k_honors_widen) : (float)MWUI_PAGE_COLUMNS;
    const float aside = 0.5f * (columns - (float)MWUI_PAGE_COLUMNS);
    return (Glass){k_honors_widen.left - aside, columns - k_honors_widen.right - aside};
}

/* ---- PLAYER AWARDS, owner 20054 ------------------------------------------------------------------------------------- */

/** The ids of the grid. */
static const BadgeGridIds k_ids = {.first = HONORS_ID_ITEM_FIRST,
                                   .left = HONORS_ID_LEFT,
                                   .right = HONORS_ID_RIGHT,
                                   .up = HONORS_ID_UP,
                                   .down = HONORS_ID_DOWN};
/** The badges are a fifth smaller than on the cartridge and the columns stand further apart. */
static const BadgeGridLook k_look = {.y = 19.0f, .pitch_x = 28.5f, .pitch_y = 20.0f, .side = 19.0f, .rows = BADGE_GRID_ROWS};
static constexpr float BADGE_SIDE = 14.0f, GLOW_SIDE = 26.0f;
/** The alphas of an empty socket, of an award that is not earned, and of a badge that is. */
static constexpr float SOCKET_ALPHA = 110.0f, LOCKED_ALPHA = 60.0f, WHOLE_ALPHA = 255.0f;

/** The words a page builds with literal keys, each in its own place. */
enum { LINE_CAPTION, LINE_OWNER, LINE_DAY, LINE_NAME, LINE_GOAL };
/** The most lines of a goal. */
constexpr int LINES_GOAL = 3;
constexpr int LINE_COUNT = LINE_GOAL + LINES_GOAL;
static char s_lines[LINE_COUNT][HONORS_GOAL_BYTES + 1];

/**
 * Builds a line of words in the lower or the upper bay.
 * @param line The place that keeps the words.
 * @param words The words.
 * @param y The top of the line.
 * @return The label.
 */
static MwuiNode bay_line(int line, const char *words, float y) {
    static constexpr float LINE_H = 10.0f, LETTERS = 0.9f;
    Com_Text(s_lines[line], sizeof s_lines[line], "%c%s", MWUI_LITERAL_PREFIX, words);
    MwuiNode node = PAGE_WORDS(s_lines[line], UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 20, y, 62, LINE_H);
    node.letters = LETTERS;
    node.fits = 1;
    return node;
}

/**
 * Builds a picture in the middle of a box.
 * @param key The image key.
 * @param at The box.
 * @param side The side of the picture.
 * @param alpha Its alpha.
 * @return The node.
 */
static MwuiNode badge_picture(const char *key, MwuiCells at, float side, float alpha) {
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = (int)(fmaxf(alpha, 1.0f)),
                      .cells = {at.x + 0.5f * (at.w - side), at.y + 0.5f * (at.h - side), side, side}};
}

/** The pictures of the medals, in the order of the achievements. */
static const char *const k_medals[BADGES_MEDAL_TOTAL] = {
    "0107", "0108", "0109", "0110", "0102", "0112", "0113", "0114", "0115", "0116", "0117", "0118", "0119",
    "0120", "0121", "0122", "0123", "0124", "0125", "0126", "0127", "0128", "0129", "0130", "0131", "0132",
    "0133", "0134", "0135", "0136", "0137", "0138", "0139", "0140", "0141", "0142", "0143", "0144", "0111",
    "0146", "0147", "0148", "0106", "0104", "0105", "0103", "0150", "0151", "0149", "0145",
};

/** The pictures of the awards on show. A node keeps the key of its picture until the next build. */
static char s_pictures[BADGE_GRID_NODES][HONORS_KEY_BYTES];
static int s_picture_count;

/**
 * Finds the picture of an item.
 * @param item The item.
 * @return The image key, valid until the next build, or nullptr for an item with no picture.
 */
static const char *item_picture(int item) {
    HonorsAward award;
    if (is_medal(item)) {
        return k_medals[item];
    }
    if (s_picture_count == BADGE_GRID_NODES || !read_award(item, &award)) {
        return nullptr;
    }
    char *key = s_pictures[s_picture_count++];
    Com_Text(key, HONORS_KEY_BYTES, "%s", award.picture);
    return key;
}

/**
 * Tells whether an item glows.
 * @param item The item.
 * @return True for one that is new and that the cursor has not reached.
 */
static bool item_glows(int item) {
    return item >= 0 && item < ITEMS_MOST && s_page.glows[item];
}

/**
 * Draws a badge: an earned one in colour, a medal that is not earned as its empty socket, and any other award that is not earned as a
 * faint mark. A new one has a light behind it.
 * @param user Unused.
 * @param item The item.
 * @param at The box around the badge.
 * @param out Receives the nodes.
 * @return How many nodes there are.
 */
static int draw_award(void *user, int item, MwuiCells at, MwuiNode *out) {
    const bool held = item_held(item);
    int count = 0;
    (void)user;
    if (is_medal(item) && !held) {
        out[0] = badge_picture(UI_ART_SOCKET, at, BADGE_SIDE, SOCKET_ALPHA);
        return 1;
    }
    const char *key = item_picture(item);
    if (key == nullptr) {
        return 0;
    }
    if (item_glows(item)) {
        out[count++] = badge_picture(HONORS_GLOW_KEY, at, GLOW_SIDE, WHOLE_ALPHA);
    }
    out[count++] = badge_picture(key, at, BADGE_SIDE, held ? WHOLE_ALPHA : LOCKED_ALPHA);
    return count;
}

/**
 * Finds the arrows that lead to a new award out of view.
 * @param left Receives whether the left one does.
 * @param right Receives whether the right one does.
 */
static void find_new(bool *left, bool *right) {
    *left = false;
    *right = false;
    for (int item = 0; item < HONORS_ITEM_AWARD + s_page.awards; item++) {
        const int way = item_glows(item) ? BadgeGrid_WayTo(&s_page.grid, item) : 0;
        *left = *left || way < 0;
        *right = *right || way > 0;
    }
}

/**
 * Builds the tabs of a grid that scrolls. One that leads to a new award calls the player.
 * @param nodes Receives the nodes.
 * @return How many there are.
 */
static int build_arrows(MwuiNode nodes[SCROLL_ARROWS_NODES]) {
    if (!BadgeGrid_Scrolls(&s_page.grid)) {
        return 0;
    }
    ScrollArrows arrows = {.steel = {SCROLL_ARROWS_CONSOLE_LEFT, SCROLL_ARROWS_BAR}, .room = SCROLL_ARROWS_ROOM,
                           .id = {HONORS_ID_PREV_PAGE, HONORS_ID_NEXT_PAGE}};
    find_new(&arrows.calls[SCROLL_ARROW_LEFT], &arrows.calls[SCROLL_ARROW_RIGHT]);
    return ScrollArrows_Build(&arrows, nodes);
}

/**
 * Builds the line under a grid that scrolls: how much of it is in view and where.
 * @param nodes Receives up to three nodes.
 * @param glass The glass.
 * @return How many there are.
 */
static int build_track(MwuiNode nodes[3], Glass glass) {
    static constexpr float TRACK_Y = 199.0f, TRACK_H = 1.0f, TRACK_SHARE = 0.33f, SHOWN_LEAST = 0.01f;
    const BadgeGrid *grid = &s_page.grid;
    if (!BadgeGrid_Scrolls(grid)) {
        return 0;
    }
    const float wide = glass.right - glass.left, width = TRACK_SHARE * wide, x = glass.left + 0.5f * (wide - width);
    const float columns = (float)grid->columns, per = width / columns, whole = per * (float)grid->shown;
    const float at = fmodf(fmodf(GridSlide_At(&grid->slide), columns) + columns, columns) * per;
    const float first = fminf(whole, width - at); /* the part past the right end goes on at the left one */
    nodes[0] = (MwuiNode){.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .cells = {x, TRACK_Y, width, TRACK_H}};
    nodes[1] = (MwuiNode){.kind = MWUI_FILL, .gold = 1, .cells = {x + at, TRACK_Y, first, TRACK_H}};
    if (whole - first < SHOWN_LEAST) {
        return 2;
    }
    nodes[2] = (MwuiNode){.kind = MWUI_FILL, .gold = 1, .cells = {x, TRACK_Y, whole - first, TRACK_H}};
    return 3;
}

/**
 * Reads the name of an item, which stands under the grid. A medal that is not earned stays without words, as on the cartridge.
 * @param item The item.
 * @return The name, valid until the next call.
 */
static const char *item_name(int item) {
    static HonorsAward award;
    if (is_medal(item)) {
        const char *name = s_page.shown.medal[item] ? G_BadgesMedalName(item) : nullptr;
        return name != nullptr ? name : "";
    }
    return read_award(item, &award) ? award.name : "";
}

/**
 * Cuts words into lines of a width at their spaces.
 * @param words The words.
 * @param width The most characters of a line. A longer word stands alone and is not cut.
 * @param lines Receives the lines.
 * @return False when the words need more than LINES_GOAL lines, the last of which then takes the rest.
 */
static bool cut_goal(const char *words, size_t width, char lines[LINES_GOAL][HONORS_GOAL_BYTES], int *count) {
    bool fitted = true;
    *count = 0;
    while (*words != '\0' && *count < LINES_GOAL) {
        size_t length = strlen(words);
        if (length > width) {
            size_t cut = width;
            while (cut > 0 && words[cut] != ' ') {
                cut--;
            }
            const char *space = cut > 0 ? words + cut : strchr(words, ' ');
            const size_t first = space != nullptr ? (size_t)(space - words) : length;
            if (*count + 1 < LINES_GOAL) {
                length = first;
            } else {
                fitted = first == length;
            }
        }
        Com_Text(lines[(*count)++], HONORS_GOAL_BYTES, "%.*s", (int)length, words);
        words += length;
        words += strspn(words, " ");
    }
    return fitted;
}

/**
 * Cuts a goal into lines as even as they can be: at the narrowest width, from that of the bay up, that needs no more than LINES_GOAL.
 * @param words The words.
 * @param lines Receives the lines.
 * @return How many lines there are.
 */
static int wrap_goal(const char *words, char lines[LINES_GOAL][HONORS_GOAL_BYTES]) {
    static constexpr size_t BAY_CHARACTERS = 14;
    int count = 0;
    for (size_t width = BAY_CHARACTERS; !cut_goal(words, width, lines, &count); width++) {
    }
    return count;
}

/** The middle of the upper bay under the name of the player, where the badge turns, and the side of a badge that is not earned. */
static constexpr HonorsPoint BADGE_STAND = {51.0f, 62.0f};
static constexpr float LOCKED_SIDE = 36.0f;

/**
 * Builds the upper bay: the name of the player and the faint picture of an award that is not earned. The game turns an earned one there.
 * @return The page.
 */
static MwuiNode build_badge_bay(void) {
    static MwuiNode nodes[4];
    const int item = BadgeGrid_Under(&s_page.grid);
    const bool faint = item >= HONORS_ITEM_AWARD && !item_held(item);
    const char *key = faint ? item_picture(item) : nullptr;
    int count = 0;
    nodes[count++] = k_upper_bay[0];
    nodes[count++] = k_upper_bay[1];
    if (key != nullptr) {
        const MwuiCells at = {BADGE_STAND.x, BADGE_STAND.y, 0.0f, 0.0f};
        nodes[count++] = badge_picture(key, at, LOCKED_SIDE, 2.0f * LOCKED_ALPHA);
    }
    Com_Text(s_lines[LINE_NAME], sizeof s_lines[LINE_NAME], "%c%s", MWUI_LITERAL_PREFIX, s_page.shown.name);
    nodes[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = s_lines[LINE_NAME], .bare = 1, .align = MWUI_ALIGN_CENTRE,
                                .cells = {20, 18, 62, 12}};
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = nodes, .child_count = count};
}

/**
 * Builds the lower bay: the goal of the badge under the cursor, its game and the day it was earned. An award that is not earned says
 * so in place of the day. A medal that is not earned keeps the four dots of the cartridge.
 * @return The page.
 */
static MwuiNode build_goal_bay(void) {
    static constexpr float GOAL_Y = 136.0f, GOAL_PITCH = 11.0f, OWNER_Y = 173.0f, DAY_Y = 189.0f;
    static MwuiNode nodes[LINES_GOAL + 2];
    const int item = BadgeGrid_Under(&s_page.grid);
    const HonorsWhen when = item_when(item);
    HonorsAward award;
    const char *goal = nullptr, *owner = "RAGE WARS";
    int count = 0;
    bool locked = false;
    if (read_award(item, &award)) {
        goal = award.goal;
        owner = award.owner;
        locked = !award.held;
    } else if (item_held(item)) {
        goal = item < MAP_MEDALS ? "WIN 2 MATCHES HERE" : G_BadgesMedalName(item); /* the name of a feat says what it is for */
    }
    if (goal == nullptr) {
        nodes[0] = (MwuiNode)PAGE_WORDS("honors.dots", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 18, 159, 66, 11);
        return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = nodes, .child_count = 1};
    }
    char lines[LINES_GOAL][HONORS_GOAL_BYTES];
    const int wrapped = wrap_goal(goal, lines);
    for (int i = 0; i < wrapped; i++) {
        nodes[count] = bay_line(LINE_GOAL + i, lines[i], GOAL_Y + GOAL_PITCH * (float)i);
        nodes[count++].even = 1; /* the lines of a goal are one size */
    }
    nodes[count++] = bay_line(LINE_OWNER, owner, OWNER_Y);
    if (locked) {
        nodes[count++] = bay_line(LINE_DAY, "NOT EARNED YET", DAY_Y);
    } else if (when.day[0] != '\0') {
        char earned[HONORS_NAME_BYTES];
        Com_Text(earned, sizeof earned, "EARNED %s", when.day);
        nodes[count++] = bay_line(LINE_DAY, earned, DAY_Y);
    }
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = nodes, .child_count = count};
}

/**
 * Builds PLAYER AWARDS.
 * @param state Unused.
 * @param focus_id Receives the badge under the cursor.
 * @return The root, or nullptr for a player the game does not hold.
 */
static const MwuiNode *build_awards(void *state, int *focus_id) {
    static MwuiNode arrows[SCROLL_ARROWS_NODES], track[3], caption, pages[STEEL_PAGES + 7], root;
    (void)state;
    if (read_player() != MOTECH_OK) {
        return nullptr;
    }
    const Glass glass = glass_now();
    const float wide = glass.right - glass.left;

    s_picture_count = 0;
    AwardSlots_Fill(&s_page.grid, s_page.shown.medal, s_page.awards);
    BadgeGrid_Fit(&s_page.grid, BadgeGrid_Room(&k_look, wide));
    int count = 0;
    pages[count++] = k_glass_page;
    /* The steel stands over the grid and the tabs, and hides the columns that run on past the glass. */
    pages[count++] = BadgeGrid_Build(&s_page.grid, &k_look, &k_ids, glass.left, wide, draw_award, nullptr);
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = arrows, .child_count = build_arrows(arrows)};
    count += build_steel(&pages[count]);
    pages[count++] = build_badge_bay();
    pages[count++] = build_goal_bay();
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = track, .child_count = build_track(track, glass)};
    const int item = BadgeGrid_Under(&s_page.grid);
    Com_Text(s_lines[LINE_CAPTION], sizeof s_lines[LINE_CAPTION], "%c%s", MWUI_LITERAL_PREFIX, item_name(item));
    caption = (MwuiNode)PAGE_WORDS(s_lines[LINE_CAPTION], UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE, glass.left, 204,
                                   glass.right - glass.left, 9);
    caption.fits = 1;
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = &caption, .child_count = 1};
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_honors_widen, .chrome = PAGE_CHROME_BADGES, .sideways = 1, .children = pages,
                      .child_count = count};
    *focus_id = item != BADGE_GRID_NONE ? HONORS_ID_ITEM_FIRST + item : HONORS_ID_STRAP;
    return &root;
}

/* ---- CAREER STATS, owner 20055 -------------------------------------------------------------------------------------- */

/**
 * Tells how far the window on the fighter is open.
 * @return 0 to 1.
 */
static float bay_open(void) {
    return (float)(bay_motion_width(&s_page.bay) - BAY_WIDTH_CLASSIC) / (float)(BAY_WIDTH_WIDE - BAY_WIDTH_CLASSIC);
}

/**
 * Builds CAREER STATS.
 * @param state Unused.
 * @param focus_id Receives the strap, the one thing to press.
 * @return The root, or nullptr for a player the game does not hold.
 */
static const MwuiNode *build_career(void *state, int *focus_id) {
    static MwuiNode title, pages[STEEL_PAGES + 5], root;
    (void)state;
    if (read_player() != MOTECH_OK || read_career() != MOTECH_OK) {
        return nullptr;
    }
    const Glass glass = glass_now();
    const float width = glass.right - glass.left;
    int count = 0;
    pages[count++] = k_glass_page;
    count += build_steel(&pages[count]);
    pages[count++] = HonorsCareer_Bay(bay_open(), &UI_SelectStateGet()->career_bay);
    pages[count++] = HonorsCareer_Words(&s_page.career);
    pages[count++] = HonorsCareer_Rows(&s_page.career, glass.left, width);
    title = (MwuiNode){.kind = MWUI_LABEL, .text_key = "honors.career", .bare = 1, .align = MWUI_ALIGN_CENTRE,
                       .cells = {glass.left, 3.5f, width, 12}};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = &title, .child_count = 1};
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_honors_widen, .chrome = PAGE_CHROME_CAREER, .children = pages,
                      .child_count = count};
    *focus_id = HONORS_ID_STRAP;
    return &root;
}

/**
 * Names the fighter in the window.
 * @return The number of the fighter.
 */
int Honors_Fighter(void) {
    return s_page.career.career.fighter;
}

/* ---- the actions ---------------------------------------------------------------------------------------------------- */

/** Puts out the light of the badge under the cursor. */
static void reach_badge(void) {
    const int item = BadgeGrid_Under(&s_page.grid);
    if (item != BADGE_GRID_NONE) {
        s_page.glows[item] = false;
    }
}

/**
 * Shifts the grid by a column. Shifts that follow each other quickly are heard once.
 * @param columns -1 for the previous page and 1 for the next one.
 */
static void turn_page(int columns) {
    const bool heard = s_page.grid.slide.at >= GRID_SLIDE_QUIET_SECONDS;
    if (BadgeGrid_Page(&s_page.grid, columns) && heard) {
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_MOVE_SOUND);
    }
}

/**
 * Follows the focus: a direction moves the cursor, and a badge under the pointer takes it.
 * @param id The row the focus went to.
 */
static void follow_focus(int id) {
    BadgeGrid *grid = &s_page.grid;
    switch (id) {
    case HONORS_ID_LEFT:
    case HONORS_ID_RIGHT:
        (void)BadgeGrid_Move(grid, id == HONORS_ID_RIGHT ? 1 : -1, 0); /* a grid of one badge has nowhere to go */
        break;
    case HONORS_ID_UP:
    case HONORS_ID_DOWN:
        (void)BadgeGrid_Move(grid, 0, id == HONORS_ID_DOWN ? 1 : -1); /* the cursor stops at the edges of the page */
        break;
    default:
        (void)BadgeGrid_Select(grid, id - HONORS_ID_ITEM_FIRST); /* any other row leaves the cursor where it is */
        break;
    }
}

/**
 * Presses a row of PLAYER AWARDS.
 * @param id The row.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a row the page has not.
 */
static int press_badge(int id) {
    if (id == HONORS_ID_PREV_PAGE || id == HONORS_ID_NEXT_PAGE) {
        turn_page(id == HONORS_ID_NEXT_PAGE ? 1 : -1);
        return MOTECH_OK;
    }
    if (id < HONORS_ID_ITEM_FIRST) {
        return MOTECH_ERR_NOT_FOUND;
    }
    (void)BadgeGrid_Select(&s_page.grid, id - HONORS_ID_ITEM_FIRST); /* a badge that just slid out leaves the cursor */
    return MOTECH_OK;
}

/**
 * Handles what PLAYER AWARDS does with its grid.
 * @param action The action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND or the status of the page.
 */
static int act_on_grid(const MwuiAction *action) {
    int status = MOTECH_OK;
    switch (action->kind) {
    case MWUI_ACT_PAGE:
        turn_page(action->delta);
        break;
    case MWUI_ACT_ADJUST: /* a wheel up and a swipe to the right show the page before */
        turn_page(action->delta > 0 ? -1 : 1);
        break;
    case MWUI_ACT_FOCUS:
        follow_focus(action->id);
        break;
    case MWUI_ACT_ACTIVATE:
        status = press_badge(action->id);
        break;
    case MWUI_ACT_NONE:
    case MWUI_ACT_BACK:
    case MWUI_ACT_LEVEL:
    default:
        return MOTECH_OK;
    }
    reach_badge();
    return status == MOTECH_OK ? UI_ScreenRefresh(HONORS_OWNER_AWARDS) : status;
}

/**
 * Handles an action of PLAYER AWARDS or CAREER STATS.
 * @param owner The page.
 * @param action The action.
 * @param wish Receives what is left to the program.
 * @return MOTECH_OK, MOTECH_ERR_INVALID, MOTECH_ERR_NOT_FOUND or the status of the page.
 */
int Honors_Action(int owner, const MwuiAction *action, HonorsWish *wish) {
    if (action == nullptr || wish == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    *wish = HONORS_WISH_NONE;
    if (owner != HONORS_OWNER_AWARDS && owner != HONORS_OWNER_CAREER) {
        return MOTECH_ERR_NOT_FOUND;
    }
    if (action->kind == MWUI_ACT_BACK) {
        *wish = HONORS_WISH_LEAVE;
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == HONORS_ID_STRAP) {
        *wish = HONORS_WISH_NEXT_PLAYER;
        return MOTECH_OK;
    }
    if (owner == HONORS_OWNER_AWARDS) {
        return act_on_grid(action);
    }
    return action->kind == MWUI_ACT_ACTIVATE ? MOTECH_ERR_NOT_FOUND : MOTECH_OK;
}

/**
 * Lights what was earned since the last visit and starts a new one.
 */
static void light_new(void) {
    const int64_t before = s_source.visit != nullptr ? s_source.visit(s_page.player) : 0;
    for (int item = 0; item < HONORS_ITEM_AWARD + s_page.awards; item++) {
        s_page.glows[item] = item_when(item).at > before; /* one with no time is never new */
    }
}

/**
 * Finds the badge the cursor starts on: the first award that does not glow, so that what is new waits for the player.
 * @return The item, the first medal when there is no such award.
 */
static int opening_item(void) {
    for (int item = HONORS_ITEM_AWARD; item < HONORS_ITEM_AWARD + s_page.awards; item++) {
        if (!s_page.glows[item]) {
            return item;
        }
    }
    return 0;
}

/**
 * Puts a page at its start.
 * @param owner The page.
 */
void Honors_Enter(int owner) {
    s_page = (struct Page){0};
    if (read_player() != MOTECH_OK) {
        return; /* the build of the page refuses that player and is named there */
    }
    if (owner == HONORS_OWNER_CAREER) {
        bay_motion_aim(&s_page.bay, HONORS_OWNER_CAREER, BAY_WIDTH_WIDE, BAY_DOOR_SLIDE);
        (void)read_career(); /* the build reads it again and refuses then */
        return;
    }
    AwardSlots_Fill(&s_page.grid, s_page.shown.medal, s_page.awards);
    s_page.grid.shown = s_page.grid.columns; /* the first build says how many the glass holds */
    s_page.grid.slide.at = GRID_SLIDE_SECONDS;
    light_new();
    if (!BadgeGrid_Select(&s_page.grid, opening_item())) {
        (void)BadgeGrid_Select(&s_page.grid, HONORS_ITEM_AWARD); /* an award stands in the place of the first medal */
    }
    reach_badge();
}

/**
 * Shows the player now chosen on a page that is open.
 * @param owner The page.
 */
void Honors_Turn(int owner) {
    Honors_Enter(owner);
    s_page.lands = owner == HONORS_OWNER_CAREER;
}

/**
 * Moves the window on the fighter.
 * @param seconds The time.
 * @return True while the picture changes.
 */
static bool step_bay(double seconds) {
    const bool moved = bay_motion_step(&s_page.bay, seconds);
    if (moved && s_page.lands && !bay_motion_moves(&s_page.bay)) {
        s_page.lands = false;
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_TURN);
    }
    return moved;
}

/**
 * Moves the page on top.
 * @param seconds Length of the step.
 * @return MOTECH_OK or the status of the page.
 */
int Honors_Step(double seconds) {
    static Glass s_glass;
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    const bool career = top == HONORS_OWNER_CAREER, page = career || top == HONORS_OWNER_AWARDS;
    if (!page || !UI_SceneSettled(UI_LAYER_MENU)) {
        return MOTECH_OK; /* the page moves once its doors have shut */
    }
    const Glass glass = glass_now();
    const bool resized = glass.left != s_glass.left || glass.right != s_glass.right; /* room for another number of columns */
    s_glass = glass;
    const bool moves = career ? step_bay(seconds) : BadgeGrid_Step(&s_page.grid, seconds);
    return moves || resized ? UI_ScreenRefresh(top) : MOTECH_OK;
}

/* ---- the model ------------------------------------------------------------------------------------------------------ */

/**
 * Places a model in a bay at the left side of a page.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 * @param widen How the page widens.
 * @param stand Where the model stands.
 * @param bay The middle of the bay.
 * @param closer How many times larger it is drawn.
 * @return The box of the picture of the menu camera.
 */
MwuiRect Honors_BayPicture(float target_w, float target_h, const MwuiWiden *widen, HonorsPoint stand, HonorsPoint bay, float closer) {
    /* The picture of the camera is 4:3 and as tall as the page, about the middle of the menu grid. */
    static constexpr float PICTURE_W = (float)MWUI_PAGE_ROWS * 4.0f / 3.0f, PICTURE_X = 0.5f * ((float)MWUI_PAGE_COLUMNS - PICTURE_W);
    const MwuiCells cells = {bay.x - closer * (stand.x - PICTURE_X), bay.y - closer * stand.y, closer * PICTURE_W,
                             closer * (float)MWUI_PAGE_ROWS};
    return mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, widen, cells, MWUI_HOLD_LEFT);
}

/**
 * Names the model of PLAYER AWARDS.
 * @param owner The page on top.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 * @param out Receives it.
 * @return False when the page shows none.
 */
bool Honors_Model(int owner, float target_w, float target_h, HonorsModel *out) {
    static constexpr float CLOSER = 0.8f; /* the bay has the name of the player over the badge */
    const int item = BadgeGrid_Under(&s_page.grid);
    const bool sized = target_w > 0.0f && target_h > 0.0f;
    if (owner != HONORS_OWNER_AWARDS || !sized || !item_held(item)) {
        return false;
    }
    out->item = item;
    out->coin = item < MAP_MEDALS ? k_medals[item] : nullptr;
    out->picture = Honors_BayPicture(target_w, target_h, &k_honors_widen, HONORS_STAND_MEDAL, BADGE_STAND, CLOSER);
    return true;
}

/* ---- the registry --------------------------------------------------------------------------------------------------- */

/**
 * The words of a text key of the pages.
 * @param state Unused.
 * @param key The key.
 * @return The words, or nullptr for a key the pages have not.
 */
static const char *honors_text(void *state, const char *key) {
    (void)state;
    if (key == nullptr) {
        return nullptr;
    }
    for (size_t i = 0; i < sizeof k_words / sizeof k_words[0]; i++) {
        if (strcmp(k_words[i].key, key) == 0) {
            return k_words[i].words;
        }
    }
    if (strcmp(key, "honors.players") == 0) {
        return RomText(ROM_TEXT_PLAYERS);
    }
    if (strcmp(key, "honors.dots") == 0) {
        return RomText(ROM_TEXT_FREE_SEAT);
    }
    return strcmp(key, PAGE_STRAP_CAP_KEY) == 0 ? PageStrapCap() : nullptr;
}

/**
 * Registers the three screens. A refused one stops the program.
 */
void UI_ScreensHonors(void) {
    static const UI_ScreenDef defs[] = {
        {.owner = HONORS_OWNER_HUB, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Honors", .build = build_hub,
         .text = honors_text, .type = &UI_SCREEN_MENU},
        {.owner = HONORS_OWNER_AWARDS, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU, .name = "Player awards",
         .build = build_awards, .text = honors_text, .type = &UI_SCREEN_MEDALS},
        {.owner = HONORS_OWNER_CAREER, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU, .name = "Career stats",
         .build = build_career, .text = honors_text, .type = &UI_SCREEN_CAREER},
    };
    for (size_t i = 0; i < sizeof defs / sizeof defs[0]; i++) {
        const int status = UI_ScreenRegister(&defs[i]);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "honors screen %s refused, status %d\n", defs[i].name, status);
            abort();
        }
    }
}
