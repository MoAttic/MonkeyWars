/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The HONORS hub, the AWARDS page and the CAREER CONSOLE as UI_Scene trees. See honors_screens.h.
 *
 * AWARDS is the page of the cartridge with more badges on it: the same left console, the same six columns and nine rows, smaller
 * badges and more glass between them. The CAREER CONSOLE has one tall bay with the award under the cursor, a grid of what is earned
 * and a drawer that a pressed badge opens. Every box is in cells of the menu grid.
 */
#include "ui/screens/honors_screens.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/archive_art.h"
#include "ui/bay_motion.h"
#include "ui/screens/console_page.h"
#include "ui/screens/honors_drawer.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

static_assert(AWARD_SLOTS_MEDALS == BADGES_MEDAL_TOTAL, "AWARDS has a place for every medal of the cartridge");

/** The cells the steel of the left console takes, those of the narrow bar and the free glass at each end of a grid, where its
 * arrows stand. */
static constexpr float LEFT_STEEL = 102.0f, RIGHT_BAR = 20.0f, GRID_MARGIN = 9.0f;
/** Every second medal opens a costume. */
constexpr int MEDALS_PER_COSTUME = 2;

/** The page on show. One page is open at a time, so there is one state. */
static struct Page {
    int player;
    BadgesPlayer shown;
    HonorsCareer career;
    int awards;
    BadgeGrid grid;
    BayMotion bay;    /* the bay of the CAREER CONSOLE slides open as the page comes */
    BayMotion drawer; /* the drawer is out at the width of the cartridge's bay and in at the wide one */
    bool open;        /* the drawer is asked in */
    bool stats;       /* it shows the career and not the badge under the cursor */
} s_page;

static HonorsAwards s_awards;

/**
 * Says where the awards come from.
 * @param awards The calls, or nullptr for the medals alone.
 */
void Honors_SetAwards(const HonorsAwards *awards) {
    s_awards = awards != nullptr ? *awards : (HonorsAwards){0};
}

/* ---- the hub, owner 20053 ------------------------------------------------------------------------------------------- */

/** The words of the pages the cartridge has none for. */
static const struct {
    const char *key, *words;
} k_words[] = {
    {"honors.awards", "AWARDS"},
    {"honors.career", "CAREER CONSOLE"},
    {"honors.medals", "N64 MEDALS"},
    {"honors.back", "BACK"},
    {"honors.none", "NO AWARDS YET"},
};

/* The hub has the glass, the rows and the letters of the main menu it opens from, one row less high. */
#define HUB_ROW(row, key) {.kind = MWUI_BUTTON, .id = (row), .text_key = (key), .min_h = 22.1f, .letters = 1.18f}
#define HUB_SPACER {.kind = MWUI_SPACER, .weight = 1.0f}

/**
 * Builds the hub. It opens with the cursor on AWARDS and keeps the row it was left by.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor or 0, and receives the row to focus.
 * @return The root.
 */
static const MwuiNode *build_hub(void *state, int *focus_id) {
    static const MwuiNode rows[] = {
        HUB_ROW(HONORS_ID_AWARDS, "honors.awards"),
        HUB_ROW(HONORS_ID_CAREER, "honors.career"),
        HUB_ROW(HONORS_ID_MEDALS, "honors.medals"),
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
    return index >= 0 && index < s_page.awards && s_awards.read(s_page.player, index, out);
}

/**
 * Tells whether an item is earned.
 * @param item The item, or BADGE_GRID_NONE.
 * @return True when it is.
 */
static bool item_held(int item) {
    HonorsAward award;
    if (item == HONORS_ITEM_ICONS) {
        return s_page.career.icons > 0;
    }
    if (item >= 0 && item < BADGES_MEDAL_TOTAL) {
        return s_page.shown.medal[item];
    }
    return read_award(item, &award) && award.held;
}

/**
 * Reads the player on show and the awards there are.
 * @return MOTECH_OK or the refusal of the game.
 */
static int read_player(void) {
    const struct {
        int stat, *value;
    } counts[] = {{BADGES_STAT_WINS, &s_page.career.wins},
                  {BADGES_STAT_KILLS, &s_page.career.kills},
                  {BADGES_STAT_DEATHS, &s_page.career.deaths},
                  {BADGES_STAT_MEDALS, &s_page.career.medals},
                  {BADGES_STAT_ICONS, &s_page.career.icons}};
    int status = G_BadgesChoices(&s_page.player);
    if (status == MOTECH_OK) {
        status = G_BadgesPlayer(s_page.player, &s_page.shown);
    }
    for (size_t i = 0; status == MOTECH_OK && i < sizeof counts / sizeof counts[0]; i++) {
        status = G_BadgesStat(s_page.player, counts[i].stat, counts[i].value);
    }
    s_page.career.rank = s_page.shown.rank;
    s_page.career.costumes = s_page.career.medals / MEDALS_PER_COSTUME;
    const int awards = s_awards.count != nullptr ? s_awards.count() : 0;
    s_page.awards = awards < AWARD_SLOTS_AWARDS ? awards : AWARD_SLOTS_AWARDS;
    return status;
}

/**
 * Lays the grid of the CAREER CONSOLE out: only what is earned, the medals in their order, the icons and then the awards.
 * @param rows The rows of the grid.
 */
static void fill_career(int rows) {
    int count = 0;
    BadgeGrid_Clear(&s_page.grid);
    for (int i = 0; i <= BADGES_MEDAL_TOTAL + s_page.awards; i++) {
        /* The icons stand between the medals and the awards. */
        const int item = i == BADGES_MEDAL_TOTAL ? HONORS_ITEM_ICONS : i - (i > BADGES_MEDAL_TOTAL);
        if (item_held(item) && BadgeGrid_Put(&s_page.grid, count / rows, count % rows, item)) {
            count++;
        }
    }
}

/**
 * Finds the badge a page opens with: the newest award, else the first medal, else the first award there is to earn.
 * @return The item.
 */
static int opening_item(void) {
    HonorsAward award;
    int newest = BADGE_GRID_NONE;
    int64_t when = 0;
    for (int i = 0; i < s_page.awards; i++) {
        if (read_award(HONORS_ITEM_AWARD + i, &award) && award.held && award.when > when) {
            newest = HONORS_ITEM_AWARD + i;
            when = award.when;
        }
    }
    for (int medal = 0; newest == BADGE_GRID_NONE && medal < BADGES_MEDAL_TOTAL; medal++) {
        newest = s_page.shown.medal[medal] ? medal : BADGE_GRID_NONE;
    }
    if (newest == BADGE_GRID_NONE) {
        newest = s_page.awards > 0 ? HONORS_ITEM_AWARD : 0;
    }
    return newest;
}

/* ---- parts of both pages -------------------------------------------------------------------------------------------- */

/** The ids of a grid. */
static const BadgeGridIds k_ids = {.first = HONORS_ID_ITEM_FIRST,
                                   .left = HONORS_ID_LEFT,
                                   .right = HONORS_ID_RIGHT,
                                   .up = HONORS_ID_UP,
                                   .down = HONORS_ID_DOWN};

/** The words a page builds with literal keys, each in its own place. */
enum { LINE_CAPTION, LINE_OWNER, LINE_GOAL, LINES_GOAL = 3, LINE_COUNT = LINE_GOAL + LINES_GOAL };
static char s_lines[LINE_COUNT][HONORS_GOAL_BYTES + 1];

/**
 * Keeps words for a label.
 * @param line The place.
 * @param words The words.
 * @return The text key of the label.
 */
static const char *keep_line(int line, const char *words) {
    Com_Text(s_lines[line], sizeof s_lines[line], "%c%s", MWUI_LITERAL_PREFIX, words);
    return s_lines[line];
}

/**
 * Finds the columns of a page in the window.
 * @param widen How it widens.
 * @return The columns, those of the menu grid before there is a target.
 */
static float page_columns(const MwuiWiden *widen) {
    float width = 0.0f, height = 0.0f;
    UI_SceneTarget(&width, &height);
    return width > 0.0f && height > 0.0f ? mwui_square_columns(width, height, widen) : (float)MWUI_PAGE_COLUMNS;
}

/**
 * Builds a badge as a stretched picture.
 * @param key The image key.
 * @param at The box around the badge.
 * @param side The side of the picture, which stands in the middle of the box.
 * @param alpha Its alpha.
 * @return The node.
 */
static MwuiNode badge_picture(const char *key, MwuiCells at, float side, float alpha) {
    const float in = 0.5f * (at.w - side);
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = (int)fmaxf(alpha, 1.0f),
                      .cells = {at.x + in, at.y + in, side, side}};
}

/** The pictures of the awards on show. A node keeps the key of its picture until the next build. */
static char s_pictures[BADGE_GRID_NODES][HONORS_KEY_BYTES];
static int s_picture_count;

/**
 * Finds the picture of an item.
 * @param item The item.
 * @param held Receives whether it is earned.
 * @return The image key, valid until the next build, or nullptr for an item with no picture of its own.
 */
static const char *item_picture(int item, bool *held) {
    HonorsAward award;
    *held = item_held(item);
    if (item < BADGES_MEDAL_TOTAL) {
        return UI_BadgesPicture(item);
    }
    if (s_picture_count == BADGE_GRID_NODES || !read_award(item, &award)) {
        return nullptr;
    }
    char *key = s_pictures[s_picture_count++];
    Com_Text(key, HONORS_KEY_BYTES, "%s", award.picture);
    return key;
}

/** The two layers of a glass bay. */
#define BAY_LAYERS(bx, by, bw, bh) PAGE_BAY_GLASS(bx, by, bw, bh)

/**
 * Adds the arrows of a grid that scrolls.
 * @param nodes Receives up to four nodes.
 * @param left The left end of the glass.
 * @param right Its right end.
 * @return How many there are.
 */
static int build_arrows(MwuiNode nodes[4], float left, float right) {
    static constexpr float WIDE = 4.0f, HIGH = 10.0f, TOP = 105.0f, REACH = 3.0f, EDGE = 3.0f;
    if (!BadgeGrid_Scrolls(&s_page.grid)) {
        return 0;
    }
    const float at[] = {left + EDGE, right - EDGE - WIDE};
    const char *const keys[] = {UI_ART_ARROW_LEFT, UI_ART_ARROW_RIGHT};
    for (int i = 0; i < 2; i++) {
        nodes[2 * i] = (MwuiNode)PAGE_PICTURE(keys[i], at[i], TOP, WIDE, HIGH);
        nodes[2 * i + 1] = (MwuiNode){.kind = MWUI_BUTTON, .id = HONORS_ID_PREV_PAGE + i, .bare = 1, .wheels = 1,
                                      .press = MWUI_PRESS_KEEPS,
                                      .cells = {at[i] - REACH, TOP - REACH, WIDE + 2 * REACH, HIGH + 2 * REACH}};
    }
    return 4;
}

/**
 * Reads the name of an item, which stands under the grid. A medal that is not earned stays without words, as on the cartridge.
 * @param item The item.
 * @return The name, valid until the next call.
 */
static const char *item_name(int item) {
    static HonorsAward award;
    if (item == HONORS_ITEM_ICONS) {
        return "MINIGAME ICONS";
    }
    if (item >= 0 && item < BADGES_MEDAL_TOTAL) {
        const char *name = s_page.shown.medal[item] ? G_BadgesMedalName(item) : nullptr;
        return name != nullptr ? name : "";
    }
    return read_award(item, &award) ? award.name : "";
}

/**
 * Reads what an item is for and whose it is.
 * @param item The item.
 * @param goal Receives the words, valid until the next call. Empty for a medal that is not earned.
 * @param owner Receives the game, the same way.
 */
static void item_words(int item, const char **goal, const char **owner) {
    static HonorsAward award;
    *goal = "";
    *owner = "";
    if (read_award(item, &award)) {
        *goal = award.goal;
        *owner = award.owner;
    } else if (item == HONORS_ITEM_ICONS) {
        *goal = "WON IN TRIALS";
        *owner = "RAGE WARS";
    } else if (item_held(item)) {
        /* The first medals are those of the maps. The name of a feat says what it is for. */
        *goal = item < TRIALS_LEVEL_COUNT ? "WIN 2 MATCHES HERE" : G_BadgesMedalName(item);
        *owner = "RAGE WARS";
    }
}

/**
 * Adds the goal of the item under the cursor over up to three lines, and its game under them.
 * @param nodes Receives the labels.
 * @param count How many nodes there are.
 * @param room The box of the words: the goal from its top down, the game in its last line.
 * @param width The most characters of a line.
 * @return The new count.
 */
static int add_item_words(MwuiNode *nodes, int count, MwuiCells room, int width) {
    static constexpr float LINE = 9.0f;
    char lines[LINES_GOAL][HONORS_GOAL_BYTES];
    const char *goal, *owner;
    item_words(BadgeGrid_Under(&s_page.grid), &goal, &owner);
    const int wrapped = HonorsDrawer_Wrap(goal, width, lines, LINES_GOAL);
    for (int i = 0; i < wrapped; i++) {
        nodes[count] = (MwuiNode)PAGE_WORDS(keep_line(LINE_GOAL + i, lines[i]), UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, room.x,
                                            room.y + LINE * (float)i, room.w, LINE);
        nodes[count++].fits = 1;
    }
    if (owner[0] != '\0') {
        nodes[count] = (MwuiNode)PAGE_WORDS(keep_line(LINE_OWNER, owner), UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, room.x,
                                            room.y + room.h - LINE, room.w, LINE);
        nodes[count++].fits = 1;
    }
    return count;
}

/**
 * Puts the focus on the badge under the cursor.
 * @param focus_id Receives its id, or the strap of a page with no badge.
 */
static void focus_cursor(int *focus_id) {
    const int item = BadgeGrid_Under(&s_page.grid);
    *focus_id = item != BADGE_GRID_NONE ? HONORS_ID_ITEM_FIRST + item : HONORS_ID_STRAP;
}

/* ---- AWARDS, owner 20054 -------------------------------------------------------------------------------------------- */

static const MwuiWiden k_awards_widen = {.left = LEFT_STEEL, .right = RIGHT_BAR};
/** The badges are a fifth smaller than on the cartridge and the columns stand further apart. */
static const BadgeGridLook k_awards_look = {.y = 19.0f, .pitch_x = 30.0f, .pitch_y = 20.0f, .side = 19.0f,
                                            .rows = BADGE_GRID_ROWS};
static constexpr float AWARDS_BADGE = 14.0f;
/** The alphas of an empty socket and of an award that is not earned. */
static constexpr float SOCKET_ALPHA = 110.0f, LOCKED_ALPHA = 60.0f, WHOLE_ALPHA = 255.0f;

static const MwuiNode k_awards_glass[] = {
    PAGE_WIDE_GLASS(90, 18, 187, 183),
    PAGE_WIDE_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 18, 0, 183, 18, 201),
    PAGE_WIDE_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 255, 18, 0, 183, 18, 201),
};

/**
 * Draws a badge of AWARDS: an earned one in colour, a medal that is not earned as its empty socket, and any other award that is
 * not earned as a faint mark.
 * @param user Unused.
 * @param item The item.
 * @param at The box around the badge.
 * @param share How far it is on the glass, above 0 to 1.
 * @param out Receives the nodes.
 * @return How many nodes there are.
 */
static int draw_award(void *user, int item, MwuiCells at, float share, MwuiNode *out) {
    bool held = false;
    const char *key = item_picture(item, &held);
    (void)user;
    if (item < BADGES_MEDAL_TOTAL && !held) {
        out[0] = badge_picture(UI_ART_SOCKET, at, AWARDS_BADGE, SOCKET_ALPHA * share);
        return 1;
    }
    if (key == nullptr) {
        return 0;
    }
    out[0] = badge_picture(key, at, AWARDS_BADGE, (held ? WHOLE_ALPHA : LOCKED_ALPHA) * share);
    return 1;
}

/** The lower bay of AWARDS: the middle of its badge and the room of its words. */
static constexpr HonorsPoint AWARDS_BAY = {51.0f, 148.0f};
static const MwuiCells k_awards_words = {19, 169, 64, 36};

/**
 * Builds the lower bay: the four dots over an empty socket, else the words of the badge and, for one that is not earned, its faint
 * picture. The game stands the model of an earned one there.
 * @return The page.
 */
static MwuiNode build_awards_bay(void) {
    static constexpr float PICTURE = 30.0f;
    static MwuiNode nodes[2 + LINES_GOAL];
    const int item = BadgeGrid_Under(&s_page.grid);
    const bool held = item_held(item);
    int count = 0;
    if (item < HONORS_ITEM_AWARD && !held) {
        nodes[count++] = (MwuiNode)PAGE_WORDS("badges.dots", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, 18, 159, 66, 11);
    } else {
        bool unused = false;
        const char *key = held ? nullptr : item_picture(item, &unused);
        if (key != nullptr) {
            const MwuiCells at = {AWARDS_BAY.x - 0.5f * PICTURE, AWARDS_BAY.y - 0.5f * PICTURE, PICTURE, PICTURE};
            nodes[count++] = badge_picture(key, at, PICTURE, 2.0f * LOCKED_ALPHA);
        }
        count = add_item_words(nodes, count, k_awards_words, 16);
    }
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = nodes, .child_count = count};
}

/**
 * Builds AWARDS.
 * @param state Unused.
 * @param focus_id Receives the badge under the cursor.
 * @return The root, or nullptr for a player the game does not hold.
 */
static const MwuiNode *build_awards(void *state, int *focus_id) {
    static MwuiNode arrows[4], caption, pages[5 + UI_BADGES_LEFT_PAGES], root;
    (void)state;
    if (read_player() != MOTECH_OK) {
        return nullptr;
    }
    /* The boxes of the glass keep to the middle of the page, so the doors of the page hide them while they move. */
    const float columns = page_columns(&k_awards_widen), aside = 0.5f * (columns - (float)MWUI_PAGE_COLUMNS);
    const float left = LEFT_STEEL - aside, right = columns - RIGHT_BAR - aside;
    const float width = right - left - 2.0f * GRID_MARGIN;

    s_picture_count = 0;
    AwardSlots_Fill(&s_page.grid, s_page.shown.medal, s_page.awards);
    BadgeGrid_Fit(&s_page.grid, BadgeGrid_Room(&k_awards_look, width));
    int count = 0;
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(k_awards_glass)};
    count += UI_BadgesLeft(&pages[count]);
    pages[count++] = BadgeGrid_Build(&s_page.grid, &k_awards_look, &k_ids, left + GRID_MARGIN, width, draw_award, nullptr);
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = arrows, .child_count = build_arrows(arrows, left, right)};
    pages[count++] = build_awards_bay();
    caption = (MwuiNode)PAGE_WORDS(keep_line(LINE_CAPTION, item_name(BadgeGrid_Under(&s_page.grid))), UI_FONT_STYLE_THIN_WHITE,
                                   MWUI_ALIGN_CENTRE, left, 204, right - left, 9);
    caption.fits = 1;
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = &caption, .child_count = 1};
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &k_awards_widen, .chrome = PAGE_CHROME_BADGES, .sideways = 1, .children = pages,
                      .child_count = count};
    focus_cursor(focus_id);
    return &root;
}

/* ---- the CAREER CONSOLE, owner 20055 -------------------------------------------------------------------------------- */

/** The tiles of the console and the badge in one. */
static const BadgeGridLook k_career_look = {.y = 25.0f, .pitch_x = 27.6f, .pitch_y = 27.6f, .side = 21.0f, .cursor = 2.0f, .rows = 6};
static constexpr float CAREER_BADGE = 15.0f;
/** The frame of a tile is faint, so the cursor around it is the brightest thing on the glass. */
static constexpr float FRAME_ALPHA = 90.0f;
/** The free glass at the right end of the console, and the cells of the glass a page as wide as the menu grid keeps. */
static constexpr float CAREER_EDGE = 6.0f;
/** The bay takes this share of the columns a window has past 4:3, up to a bay twice as wide. */
static constexpr float CAREER_BAY_SHARE = 0.65f, CAREER_BAY_MOST = 64.0f;
/** The tall bay of the left console at 4:3, and the height of its award. */
static const MwuiCells k_career_bay = {18, 15, 66, 192};
static constexpr float CAREER_AWARD_Y = 92.0f;

/** How the page widens. The bay gains the columns the motion of the bay gives it. */
static MwuiWiden s_career_widen = {.consoles = 1};

/** A part of the picture of the left console. The two seam columns widen with the bay. */
#define CAREER_STEEL(from, wide, ...)                                                                                   \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_CONSOLE_LEFT, .fit = MWUI_FIT_STRETCH, .hold = MWUI_HOLD_LEFT,              \
     .cells = {(from), 2, (wide), 217}, .part = {(from) - 2, 0, (wide), 217}, .grow = {__VA_ARGS__}}

static const MwuiNode k_career_left[] = {
    CAREER_STEEL(2, PAGE_SEAM_LEFT - 2, 0),
    CAREER_STEEL(PAGE_SEAM_LEFT, PAGE_SEAM_COLUMNS, .w = 1.0f),
    CAREER_STEEL(PAGE_SEAM_LEFT + PAGE_SEAM_COLUMNS, 102 - PAGE_SEAM_LEFT - PAGE_SEAM_COLUMNS, .x = 1.0f),
    {.kind = MWUI_FILL, .grow = PAGE_BAY_GROWS, .cells = {18, 15, 66, 192}},
    {.kind = MWUI_FILL, .rock = 1, .grow = PAGE_BAY_GROWS, .cells = {18, 15, 66, 192}},
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .grow = PAGE_BAY_GROWS, .cells = {18, 15, 66, 192}},
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA, .grow = PAGE_BAY_GROWS,
     .cells = {18, 15, 66, 192}},
    {.kind = MWUI_FILL, .gold = 1, .alpha = 128, .grow = PAGE_BAY_GROWS, .cells = {18, 14, 66, 1}},
};
static const MwuiNode k_career_glass[] = {
    PAGE_WIDE_GLASS(90, 18, 194, 183),
    PAGE_WIDE_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, 90, 18, 0, 183, 18, 201),
    PAGE_WIDE_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, 262, 18, 0, 183, 18, 201),
};
enum { CAREER_GLASS_LAYERS = sizeof k_career_glass / sizeof k_career_glass[0] };

/**
 * Tells how far a motion is between its two widths.
 * @param motion The motion.
 * @return 0 to 1.
 */
static float motion_share(const BayMotion *motion) {
    return (float)(bay_motion_width(motion) - BAY_WIDTH_CLASSIC) / (float)(BAY_WIDTH_WIDE - BAY_WIDTH_CLASSIC);
}

/**
 * Draws a tile of the console: its frame, and the badge or the count of the icons in it.
 * @param user Unused.
 * @param item The item.
 * @param at The box around the badge.
 * @param share How far it is on the glass, above 0 to 1.
 * @param out Receives the nodes.
 * @return How many nodes there are.
 */
static int draw_career(void *user, int item, MwuiCells at, float share, MwuiNode *out) {
    static char icons[16];
    bool held = false;
    (void)user;
    out[0] = badge_picture(UI_ART_CELL, at, at.w, FRAME_ALPHA * share);
    if (item == HONORS_ITEM_ICONS) {
        Com_Text(icons, sizeof icons, "%c%d", MWUI_LITERAL_PREFIX, s_page.career.icons);
        out[1] = (MwuiNode)PAGE_WORDS(icons, UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, at.x, at.y + 0.5f * (at.h - 9.0f), at.w, 9);
        out[1].alpha = (int)fmaxf(WHOLE_ALPHA * share, 1.0f);
        return 2;
    }
    const char *key = item_picture(item, &held);
    if (key == nullptr) {
        return 1;
    }
    out[1] = badge_picture(key, at, CAREER_BADGE, WHOLE_ALPHA * share);
    return 2;
}

/**
 * Reads what the drawer says.
 * @param award Room for the award under the cursor.
 * @return The view.
 */
static HonorsDrawerView drawer_view(HonorsAward *award) {
    const int item = BadgeGrid_Under(&s_page.grid);
    HonorsDrawerView view = {.kind = HONORS_DRAWER_STATS, .career = s_page.career};
    if (s_page.stats || item == BADGE_GRID_NONE) {
        return view;
    }
    if (item == HONORS_ITEM_ICONS) {
        view.kind = HONORS_DRAWER_ICONS;
    } else if (read_award(item, award)) {
        view.kind = HONORS_DRAWER_AWARD;
        view.award = award;
    } else {
        view.kind = HONORS_DRAWER_MEDAL;
        view.medal = item;
        view.medal_name = item_name(item);
    }
    return view;
}

/**
 * Builds the line under a grid that scrolls: how much of it is in view and where.
 * @param nodes Receives up to three nodes.
 * @param x The left end of the line.
 * @param width Its width.
 * @return How many there are.
 */
static int build_track(MwuiNode nodes[3], float x, float width) {
    static constexpr float TRACK_Y = 193.0f, TRACK_H = 1.0f;
    const BadgeGrid *grid = &s_page.grid;
    if (!BadgeGrid_Scrolls(grid)) {
        return 0;
    }
    const float per = width / (float)grid->columns, whole = per * (float)grid->shown;
    const float at = fmodf(fmodf(GridSlide_At(&grid->slide), (float)grid->columns) + (float)grid->columns, (float)grid->columns) * per;
    const float first = fminf(whole, width - at); /* the part past the right end goes on at the left one */
    nodes[0] = (MwuiNode){.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .cells = {x, TRACK_Y, width, TRACK_H}};
    nodes[1] = (MwuiNode){.kind = MWUI_FILL, .gold = 1, .cells = {x + at, TRACK_Y, first, TRACK_H}};
    if (whole - first < 0.01f) {
        return 2;
    }
    nodes[2] = (MwuiNode){.kind = MWUI_FILL, .gold = 1, .cells = {x, TRACK_Y, whole - first, TRACK_H}};
    return 3;
}

/**
 * Builds the words on the glass: the title, which is the strap of the page, the name of the badge and, with nothing earned yet, that.
 * @param nodes Receives the nodes.
 * @param left The left end of the glass.
 * @param width Its width.
 * @return How many there are.
 */
static int build_career_words(MwuiNode nodes[4], float left, float width) {
    const int item = BadgeGrid_Under(&s_page.grid);
    int count = 0;
    nodes[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = "honors.career", .bare = 1, .align = MWUI_ALIGN_CENTRE,
                                .bank = UI_FONT_STYLE_HIGHLIGHT, .cells = {left, 5, width, 12}};
    nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = HONORS_ID_STRAP, .bare = 1, .strap = 1, .press = MWUI_PRESS_KEEPS,
                                .cells = {left, 5, width, 12}};
    nodes[count] = (MwuiNode)PAGE_WORDS(keep_line(LINE_CAPTION, item_name(item)), UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_CENTRE, left,
                                        204, width, 9);
    nodes[count++].fits = 1;
    if (item == BADGE_GRID_NONE) {
        nodes[count++] = (MwuiNode)PAGE_WORDS("honors.none", UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_CENTRE, left, 105, width, 9);
    }
    return count;
}

/**
 * Builds the CAREER CONSOLE.
 * @param state Unused.
 * @param focus_id Receives the badge under the cursor.
 * @return The root, or nullptr for a player the game does not hold.
 */
static const MwuiNode *build_career(void *state, int *focus_id) {
    static MwuiNode glass[CAREER_GLASS_LAYERS], arrows[4], track[3], words[4], bay[1 + LINES_GOAL], pages[8], root;
    static HonorsAward award;
    (void)state;
    if (read_player() != MOTECH_OK) {
        return nullptr;
    }
    const float columns = page_columns(&s_career_widen), aside = 0.5f * (columns - (float)MWUI_PAGE_COLUMNS);
    const float spare = fmaxf(columns - (float)BAY_EXTRA_FROM, 0.0f);
    const float extra = floorf(fminf(CAREER_BAY_SHARE * spare, CAREER_BAY_MOST) * motion_share(&s_page.bay));
    const float drawer = motion_share(&s_page.drawer);
    const float left = LEFT_STEEL + extra - aside, right = columns - fmaxf(HONORS_DRAWER_WIDTH * drawer, CAREER_EDGE) - aside;
    const float width = right - left - 2.0f * GRID_MARGIN;

    s_career_widen.extra = (int)extra;
    s_picture_count = 0;
    fill_career(k_career_look.rows);
    BadgeGrid_Fit(&s_page.grid, BadgeGrid_Room(&k_career_look, width));
    for (int i = 0; i < CAREER_GLASS_LAYERS; i++) {
        glass[i] = PageGlassGives(k_career_glass[i], 1.0f, 0.0f);
    }
    const MwuiCells room = {k_career_bay.x + 2, 170, k_career_bay.w - 4 + extra, 34};
    int count = 0;
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(glass)};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(k_career_left)};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = bay,
                                .child_count = add_item_words(bay, 0, room, 16 + (int)extra / 5)};
    pages[count++] = BadgeGrid_Build(&s_page.grid, &k_career_look, &k_ids, left + GRID_MARGIN, width, draw_career, nullptr);
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = arrows, .child_count = build_arrows(arrows, left, right)};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = track,
                                .child_count = build_track(track, left + 0.25f * (right - left), 0.5f * (right - left))};
    pages[count++] = (MwuiNode){.kind = MWUI_PAGE, .children = words, .child_count = build_career_words(words, left, right - left)};
    if (drawer > 0.0f) {
        const HonorsDrawerView view = drawer_view(&award);
        pages[count++] = HonorsDrawer_Build(&view, drawer);
    }
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &s_career_widen, .chrome = PAGE_CHROME_CAREER, .sideways = 1, .children = pages,
                      .child_count = count};
    focus_cursor(focus_id);
    return &root;
}

/* ---- the actions ---------------------------------------------------------------------------------------------------- */

/**
 * Aims a motion at one of its two widths.
 * @param motion The motion.
 * @param wide The wide one.
 */
static void aim(BayMotion *motion, bool wide) {
    bay_motion_aim(motion, HONORS_OWNER_CAREER, wide ? BAY_WIDTH_WIDE : BAY_WIDTH_CLASSIC, BAY_DOOR_SLIDE);
}

/**
 * Sends the drawer in or out, which is heard as sliding steel.
 * @param open True for in.
 */
static void slide_drawer(bool open) {
    if (s_page.open != open) {
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_STRAP);
    }
    s_page.open = open;
    aim(&s_page.drawer, open);
}

/**
 * Opens the drawer on something, or shuts it when it shows that already.
 * @param stats True for the career, false for the badge under the cursor.
 * @param same The badge is the one the drawer shows.
 */
static void press_drawer(bool stats, bool same) {
    const bool shut = s_page.open && s_page.stats == stats && same;
    if (!shut) {
        s_page.stats = stats;
    }
    slide_drawer(!shut);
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
 * Presses a row.
 * @param owner The page.
 * @param id The row.
 * @param wish Receives what is left to the program.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a row the page has not.
 */
static int press_row(int owner, int id, HonorsWish *wish) {
    const bool career = owner == HONORS_OWNER_CAREER;
    switch (id) {
    case HONORS_ID_STRAP:
        if (career) {
            press_drawer(true, true);
        } else {
            *wish = HONORS_WISH_NEXT_PLAYER;
        }
        return MOTECH_OK;
    case HONORS_ID_DRAWER:
        slide_drawer(false);
        return MOTECH_OK;
    case HONORS_ID_PREV_PAGE:
    case HONORS_ID_NEXT_PAGE:
        turn_page(id == HONORS_ID_NEXT_PAGE ? 1 : -1);
        return MOTECH_OK;
    default:
        break;
    }
    if (id < HONORS_ID_ITEM_FIRST) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const bool same = BadgeGrid_Under(&s_page.grid) == id - HONORS_ID_ITEM_FIRST;
    (void)BadgeGrid_Select(&s_page.grid, id - HONORS_ID_ITEM_FIRST); /* a badge that just slid out leaves the cursor */
    if (career) {
        press_drawer(false, same);
    }
    return MOTECH_OK;
}

/**
 * Handles an action of AWARDS or the CAREER CONSOLE.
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
    int status = MOTECH_OK;
    switch (action->kind) {
    case MWUI_ACT_BACK:
        if (!s_page.open) {
            *wish = HONORS_WISH_LEAVE;
        } else {
            slide_drawer(false);
        }
        break;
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
        status = press_row(owner, action->id, wish);
        break;
    default:
        return MOTECH_OK;
    }
    return status == MOTECH_OK && *wish == HONORS_WISH_NONE ? UI_ScreenRefresh(owner) : status;
}

/**
 * Puts a page at its start.
 * @param owner The page.
 */
void Honors_Enter(int owner) {
    s_page = (struct Page){0};
    aim(&s_page.bay, false);
    aim(&s_page.drawer, false);
    if (read_player() != MOTECH_OK) {
        return; /* the build of the page refuses that player and is named there */
    }
    if (owner == HONORS_OWNER_CAREER) {
        fill_career(k_career_look.rows);
        aim(&s_page.bay, true);
    } else {
        AwardSlots_Fill(&s_page.grid, s_page.shown.medal, s_page.awards);
    }
    s_page.grid.shown = s_page.grid.columns; /* the first build says how many the glass holds */
    s_page.grid.slide.at = GRID_SLIDE_SECONDS;
    (void)BadgeGrid_Select(&s_page.grid, opening_item()); /* a grid with nothing on it has no cursor */
}

/**
 * Moves the slide of the grid, the bay and the drawer.
 * @param seconds Length of the step.
 * @return MOTECH_OK or the status of the page.
 */
int Honors_Step(double seconds) {
    static float s_columns;
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    const bool career = top == HONORS_OWNER_CAREER, page = career || top == HONORS_OWNER_AWARDS;
    if (!page || !UI_SceneSettled(UI_LAYER_MENU)) {
        return MOTECH_OK; /* the page moves once its doors have shut */
    }
    const float columns = page_columns(career ? &s_career_widen : &k_awards_widen);
    bool moves = columns != s_columns; /* a window of another shape has room for another number of columns */
    s_columns = columns;
    moves = BadgeGrid_Step(&s_page.grid, seconds) || moves;
    if (career) {
        moves = bay_motion_step(&s_page.bay, seconds) || moves;
        moves = bay_motion_step(&s_page.drawer, seconds) || moves;
    }
    return moves ? UI_ScreenRefresh(top) : MOTECH_OK;
}

/* ---- the models ----------------------------------------------------------------------------------------------------- */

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
    static constexpr float PICTURE_W = MWUI_PAGE_ROWS * 4.0f / 3.0f, PICTURE_X = 0.5f * (MWUI_PAGE_COLUMNS - PICTURE_W);
    const MwuiCells cells = {bay.x - closer * (stand.x - PICTURE_X), bay.y - closer * stand.y, closer * PICTURE_W,
                             closer * (float)MWUI_PAGE_ROWS};
    return mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, widen, cells, MWUI_HOLD_LEFT);
}

/**
 * Names the model of AWARDS or the CAREER CONSOLE.
 * @param owner The page.
 * @param target_w The width of the target.
 * @param target_h The height of the target.
 * @param out Receives it.
 * @return False when the page shows none.
 */
bool Honors_Model(int owner, float target_w, float target_h, HonorsModel *out) {
    static constexpr float AWARDS_CLOSER = 0.62f, CAREER_CLOSER = 1.25f, ICONS_CLOSER = 0.53f;
    const int item = BadgeGrid_Under(&s_page.grid);
    const bool career = owner == HONORS_OWNER_CAREER, page = career || owner == HONORS_OWNER_AWARDS;
    const bool sized = target_w > 0.0f && target_h > 0.0f;
    if (!page || !sized || !item_held(item)) {
        return false;
    }
    const float middle = k_career_bay.x + 0.5f * (k_career_bay.w + (float)s_career_widen.extra);
    const HonorsPoint bay = career ? (HonorsPoint){middle, CAREER_AWARD_Y} : AWARDS_BAY;
    const bool icons = item == HONORS_ITEM_ICONS;
    const float page_closer = career ? CAREER_CLOSER : AWARDS_CLOSER, own_closer = icons ? ICONS_CLOSER : 1.0f;
    const HonorsPoint stand = icons ? HONORS_STAND_ICONS : HONORS_STAND_MEDAL;
    const MwuiWiden *widen = career ? &s_career_widen : &k_awards_widen;
    out->item = item;
    out->picture = Honors_BayPicture(target_w, target_h, widen, stand, bay, page_closer * own_closer);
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
    return strcmp(key, PAGE_STRAP_CAP_KEY) == 0 ? PageStrapCap() : UI_BadgesWords(key);
}

/**
 * Registers the three screens. A refused one stops the program.
 */
void UI_ScreensHonors(void) {
    static const UI_ScreenDef defs[] = {
        {.owner = HONORS_OWNER_HUB, .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU, .name = "Honors", .build = build_hub,
         .text = honors_text, .type = &UI_SCREEN_MENU},
        {.owner = HONORS_OWNER_AWARDS, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU, .name = "Awards",
         .build = build_awards, .text = honors_text, .type = &UI_SCREEN_MEDALS},
        {.owner = HONORS_OWNER_CAREER, .backdrop = UI_BACKDROP_BLACK, .layer = UI_LAYER_MENU, .name = "Career console",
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
