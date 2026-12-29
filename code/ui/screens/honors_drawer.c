/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What the drawer of the CAREER CONSOLE says, one function for each kind. See honors_drawer.h.
 */
#include "ui/screens/honors_drawer.h"

#include <string.h>

#include "qcommon/com_format.h"
#include "ui/archive_art.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/trials_screens.h"

/** The nodes and the lines of a drawer, and how words wrap in its bays. */
enum { NODES_MOST = 48, LINES_MOST = 20, WORDS_LINES = 3, WORDS_WIDTH = 16 };
/** The extra costumes the medals of the cartridge open. */
constexpr int COSTUMES_TOTAL = 25;
/** The medals of the maps, which come before those of the feats. */
constexpr int MAP_MEDALS = 36;

/** The bays of the right console from its left end, and the room of the words in them. */
static const MwuiCells k_upper = {16, 15, 66, 80}, k_lower = {16, 128, 66, 79};
static constexpr float WORDS_X = 18.0f, WORDS_W = 62.0f, LINE_H = 9.0f;

/** A drawer while it is built. */
typedef struct Drawer {
    MwuiNode node[NODES_MOST];
    int count;
    char line[LINES_MOST][HONORS_GOAL_BYTES + 1];
    int lines;
    float x; /* the left end of the console on the menu grid, for boxes held to the right side */
} Drawer;

/**
 * Adds a node whose box counts from the left end of the console.
 * @param drawer The drawer.
 * @param node The node.
 */
static void add(Drawer *drawer, MwuiNode node) {
    if (drawer->count < NODES_MOST) {
        node.cells.x += drawer->x;
        drawer->node[drawer->count++] = node;
    }
}

/**
 * Adds words in a part of a line.
 * @param drawer The drawer.
 * @param words The words. Empty words add nothing.
 * @param align Where they stand.
 * @param x The left end of the part, from that of the line.
 * @param y The top of the line.
 * @param width The width of the part, which longer words shrink into.
 */
static void add_words_in(Drawer *drawer, const char *words, MwuiAlign align, float x, float y, float width) {
    if (drawer->lines == LINES_MOST || words[0] == '\0') {
        return;
    }
    char *line = drawer->line[drawer->lines++];
    Com_Text(line, sizeof drawer->line[0], "%c%s", MWUI_LITERAL_PREFIX, words);
    add(drawer, (MwuiNode){.kind = MWUI_LABEL, .text_key = line, .bare = 1, .thin = 1, .fits = 1,
                           .bank = UI_FONT_STYLE_THIN_GOLD, .align = align, .cells = {WORDS_X + x, y, width, LINE_H}});
}

/**
 * Adds a line of words.
 * @param drawer The drawer.
 * @param words The words.
 * @param align Where they stand.
 * @param y The top of the line.
 */
static void add_words(Drawer *drawer, const char *words, MwuiAlign align, float y) {
    add_words_in(drawer, words, align, 0.0f, y, WORDS_W);
}

/**
 * Cuts words into lines at their spaces.
 * @param words The words.
 * @param width The most characters of a line.
 * @param lines Receives the lines.
 * @param most The room of lines.
 * @return How many lines there are.
 */
int HonorsDrawer_Wrap(const char *words, int width, char lines[][HONORS_GOAL_BYTES], int most) {
    int count = 0;
    while (*words != '\0' && count < most) {
        size_t length = strlen(words);
        if (length > (size_t)width && count + 1 < most) {
            size_t cut = (size_t)width;
            while (cut > 0 && words[cut] != ' ') {
                cut--;
            }
            const char *space = cut > 0 ? words + cut : strchr(words, ' ');
            length = space != nullptr ? (size_t)(space - words) : length;
        }
        Com_Text(lines[count++], HONORS_GOAL_BYTES, "%.*s", (int)length, words);
        words += length;
        words += strspn(words, " ");
    }
    return count;
}

/**
 * Adds words over several lines in the middle of a bay.
 * @param drawer The drawer.
 * @param words The words.
 * @param y The top of the first line.
 * @return The top of the line after them.
 */
static float add_wrapped(Drawer *drawer, const char *words, float y) {
    char lines[WORDS_LINES][HONORS_GOAL_BYTES];
    const int count = HonorsDrawer_Wrap(words, WORDS_WIDTH, lines, WORDS_LINES);
    for (int i = 0; i < count; i++) {
        add_words(drawer, lines[i], MWUI_ALIGN_CENTRE, y + LINE_H * (float)i);
    }
    return y + LINE_H * (float)count;
}

/**
 * Adds lines in the middle of a bay, from its top down.
 * @param drawer The drawer.
 * @param lines The lines.
 * @param count How many.
 * @param bay The bay.
 */
static void add_lines(Drawer *drawer, const char *const *lines, int count, MwuiCells bay) {
    static constexpr float FIRST = 9.0f, STEP = 16.0f;
    for (int i = 0; i < count; i++) {
        add_words(drawer, lines[i], MWUI_ALIGN_CENTRE, bay.y + FIRST + STEP * (float)i);
    }
}

/**
 * Adds a bar that is filled as far as a value is to its total.
 * @param drawer The drawer.
 * @param value The value.
 * @param total The total, above 0.
 * @param y Its top.
 */
static void add_bar(Drawer *drawer, int value, int total, float y) {
    static constexpr float BAR_H = 2.0f;
    const float full = (float)(value < total ? value : total) / (float)total;
    add(drawer, (MwuiNode){.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .cells = {WORDS_X, y, WORDS_W, BAR_H}});
    if (full > 0.0f) {
        add(drawer, (MwuiNode){.kind = MWUI_FILL, .gold = 1, .cells = {WORDS_X, y, WORDS_W * full, BAR_H}});
    }
}

/**
 * Adds a count: its name flush left and its value flush right.
 * @param drawer The drawer.
 * @param name The name.
 * @param value The value.
 * @param total What it is out of, 0 for a plain count.
 * @param y The top of the line.
 */
static void add_count(Drawer *drawer, const char *name, int value, int total, float y) {
    char number[32];
    Com_Text(number, sizeof number, total > 0 ? "%d/%d" : "%d", value, total);
    static constexpr float NAME_W = 34.0f, GAP = 3.0f;
    add_words_in(drawer, name, MWUI_ALIGN_LEFT, 0.0f, y, NAME_W);
    add_words_in(drawer, number, MWUI_ALIGN_RIGHT, NAME_W + GAP, y, WORDS_W - NAME_W - GAP);
}

/* ---- the contents --------------------------------------------------------------------------------------------------- */

/**
 * A medal of the cartridge: what it was given for, and where it is saved. A feat says all in its name.
 * @param drawer The drawer.
 * @param view What it is built from.
 */
static void build_medal(Drawer *drawer, const HonorsDrawerView *view) {
    char medals[32], rank[HONORS_NAME_BYTES];
    add_words(drawer, "RAGE WARS MEDAL", MWUI_ALIGN_CENTRE, k_upper.y + 6);
    const float under = add_wrapped(drawer, view->medal_name, k_upper.y + 21);
    if (view->medal < MAP_MEDALS) {
        (void)add_wrapped(drawer, "WIN 2 MATCHES ON THIS MAP", under + 6);
    }
    Com_Text(medals, sizeof medals, "%s %d/%d", RomText(ROM_TEXT_MEDALS), view->career.medals, BADGES_MEDAL_TOTAL);
    Com_Text(rank, sizeof rank, "RANK %s", view->career.rank);
    add_lines(drawer, (const char *const[]){"SAVED ON", "CONTROLLER PAK", medals, rank}, 4, k_lower);
}

/**
 * The minigame icons: how many of them there are. The cartridge has no name and no place for a single one.
 * @param drawer The drawer.
 * @param view What it is built from.
 */
static void build_icons(Drawer *drawer, const HonorsDrawerView *view) {
    char icons[32];
    Com_Text(icons, sizeof icons, "%d/%d", view->career.icons, BADGES_ICON_TOTAL);
    add_lines(drawer, (const char *const[]){"MINIGAME ICONS", icons, "WON IN TRIALS"}, 3, k_upper);
    add_bar(drawer, view->career.icons, BADGES_ICON_TOTAL, k_upper.y + 60);
    add_lines(drawer, (const char *const[]){"SAVED ON", "CONTROLLER PAK", "AS A COUNT"}, 3, k_lower);
}

/**
 * An award of the port, another game or a mod: whose it is, its name and its goal, and where it is saved.
 * @param drawer The drawer.
 * @param view What it is built from.
 */
static void build_award(Drawer *drawer, const HonorsDrawerView *view) {
    const HonorsAward *award = view->award;
    add_words(drawer, award->owner, MWUI_ALIGN_CENTRE, k_upper.y + 6);
    const float under = add_wrapped(drawer, award->name, k_upper.y + 21);
    (void)add_wrapped(drawer, award->goal, under + 6);
    add_lines(drawer, (const char *const[]){"SAVED IN", "LOCAL PROFILE", "NOT ON THE", "CONTROLLER PAK"}, 4, k_lower);
}

/**
 * The career: the rank and the totals above, what the medals and the Trials gave below.
 * @param drawer The drawer.
 * @param view What it is built from.
 */
static void build_stats(Drawer *drawer, const HonorsDrawerView *view) {
    const HonorsCareer *career = &view->career;
    const struct {
        const char *name;
        int value, total;
    } shares[] = {{RomText(ROM_TEXT_MEDALS), career->medals, BADGES_MEDAL_TOTAL},
                  {RomText(ROM_TEXT_ICONS), career->icons, BADGES_ICON_TOTAL},
                  {"COSTUMES", career->costumes, COSTUMES_TOTAL}};
    add_words(drawer, "RANK", MWUI_ALIGN_CENTRE, k_upper.y + 6);
    add_words(drawer, career->rank, MWUI_ALIGN_CENTRE, k_upper.y + 16);
    add_count(drawer, RomText(ROM_TEXT_WINS), career->wins, 0, k_upper.y + 34);
    add_count(drawer, RomText(ROM_TEXT_KILLS), career->kills, 0, k_upper.y + 48);
    add_count(drawer, RomText(ROM_TEXT_DEATHS), career->deaths, 0, k_upper.y + 62);
    for (size_t i = 0; i < sizeof shares / sizeof shares[0]; i++) {
        const float y = k_lower.y + 8.0f + 23.0f * (float)i;
        add_count(drawer, shares[i].name, shares[i].value, shares[i].total, y);
        add_bar(drawer, shares[i].value, shares[i].total, y + 11);
    }
}

/** What a drawer says, by its kind, and the word on its strap. */
static const struct {
    const char *strap;
    void (*build)(Drawer *drawer, const HonorsDrawerView *view);
} k_contents[HONORS_DRAWER_KINDS] = {
    [HONORS_DRAWER_MEDAL] = {"=MEDAL", build_medal},
    [HONORS_DRAWER_ICONS] = {"=ICON", build_icons},
    [HONORS_DRAWER_AWARD] = {"=AWARD", build_award},
    [HONORS_DRAWER_STATS] = {"=STATS", build_stats},
};

/* ---- the console ---------------------------------------------------------------------------------------------------- */

/**
 * Builds the drawer: its steel, its glass, the word on its strap and what its kind says.
 * @param view What it says.
 * @param share How far it is in, above 0 to 1.
 * @return A page held to the right side, valid until the next build.
 */
MwuiNode HonorsDrawer_Build(const HonorsDrawerView *view, float share) {
    static Drawer drawer;
    static const MwuiNode steel[] = {PAGE_PICTURE(UI_ART_CONSOLE_RIGHT, 0, 2, 100, 217), PAGE_BAY_GLASS(16, 15, 66, 80),
                                     PAGE_BAY_GLASS(16, 128, 66, 79)};

    drawer = (Drawer){.x = (float)MWUI_PAGE_COLUMNS - HONORS_DRAWER_WIDTH * share};
    for (size_t i = 0; i < sizeof steel / sizeof steel[0]; i++) {
        add(&drawer, steel[i]);
    }
    add(&drawer, (MwuiNode){.kind = MWUI_LABEL, .text_key = k_contents[view->kind].strap, .bare = 1, .thin = 1,
                            .bank = UI_FONT_STYLE_THIN_STRAP, .align = MWUI_ALIGN_RIGHT, .cells = {39, 105, 44, 13}});
    k_contents[view->kind].build(&drawer, view);
    add(&drawer, (MwuiNode){.kind = MWUI_BUTTON, .id = HONORS_ID_DRAWER, .bare = 1, .say = MWUI_SAY_STRAP,
                            .press = MWUI_PRESS_KEEPS, .cells = {23, 103, 62, 15}});
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_RIGHT, .children = drawer.node, .child_count = drawer.count};
}
