/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The rows and the bays of CAREER STATS. See honors_career.h.
 */
#include "ui/screens/honors_career.h"

#include "qcommon/com_format.h"
#include "ui/archive_art.h"
#include "ui/screens/console_page.h"

/** The groups, the nodes of the glass, and room for the words of a row. */
enum { GROUPS = 3, GLASS_NODES = 2 * (GROUPS + HONORS_CAREER_ROWS), WORDS_BYTES = 24, BAY_WORDS = 5 };
static_assert(WORDS_BYTES > sizeof "=LONGEST KILLSTREAK", "the longest label fits");

/** The middle of the first line of the upper group and of the two groups under it, and the cells from line to line. */
static constexpr float UPPER_Y = 51.2f, LOWER_Y = 131.0f, LINE_PITCH = 18.9f;
/** The heading and the gold line of a group, up from its first line. */
static constexpr float HEADING_UP = 18.5f, RULE_UP = 11.8f;
/** The gold lines of the page. */
static constexpr float RULE_H = 0.8f;
static constexpr int RULE_ALPHA = 170;
/** The free glass at each side and between the two columns, as shares of the glass. */
static constexpr float SIDE_SHARE = 0.063f, GAP_SHARE = 0.045f;
/** The same on a glass as narrow as that of a 4:3 window, whose columns take more of it. */
static constexpr float NARROW_GLASS = 200.0f, NARROW_SIDE_SHARE = 0.04f, NARROW_GAP_SHARE = 0.035f;
/** The height of a line, how large its label and its number are, and the part of the line the label takes. */
static constexpr float LINE_H = 12.0f, LABEL_LETTERS = 0.9f, NUMBER_LETTERS = 1.25f, LABEL_SHARE = 0.78f;
/** A narrow glass has no room for a label beside its number, so the number stands under it: from the middle of the line, how far up
 * the middle of the label is and how far down that of the number. */
static constexpr float STACK_LABEL_UP = 4.2f, STACK_NUMBER_DOWN = 3.6f;

/** The bays of the left console. */
static constexpr MwuiCells k_upper_bay = {18, 15, 66, 80};
static constexpr float BAY_X = 20.0f, BAY_W = 62.0f;
/** The width of the window as it starts to open, that of a bay beside a rack. */
static constexpr float WINDOW_SHUT_W = 34.0f;

/** The glass while it is built. */
typedef struct Glass {
    MwuiNode node[GLASS_NODES];
    int count;
    char label[HONORS_CAREER_ROWS][WORDS_BYTES], value[HONORS_CAREER_ROWS][WORDS_BYTES];
    int rows;
    bool stacked; /* each number stands under its label */
} Glass;

/** One group: where its first line stands and how wide its lines are. */
typedef struct Group {
    float x, y, w;
} Group;

/**
 * Takes a share as whole percent.
 * @param part The part.
 * @param whole The whole.
 * @return 0 to 100.
 */
int HonorsCareer_Percent(uint32_t part, uint32_t whole) {
    if (whole == 0) {
        return 0;
    }
    return part < whole ? (int)((uint64_t)part * 100u / whole) : 100;
}

/**
 * Adds a node of the glass.
 * @param glass The glass.
 * @param node The node.
 */
static void add(Glass *glass, MwuiNode node) {
    if (glass->count < GLASS_NODES) {
        glass->node[glass->count++] = node;
    }
}

/**
 * Adds the heading of a group and the gold line under it.
 * @param glass The glass.
 * @param group The group.
 * @param key The text key of the heading.
 */
static void add_heading(Glass *glass, Group group, const char *key) {
    static constexpr float HEADING_H = 9.0f;
    add(glass, (MwuiNode)PAGE_WORDS(key, UI_FONT_STYLE_THIN_WHITE, MWUI_ALIGN_LEFT, group.x,
                                    group.y - HEADING_UP - 0.5f * HEADING_H, group.w, HEADING_H));
    add(glass, (MwuiNode){.kind = MWUI_FILL, .gold = 1, .alpha = RULE_ALPHA,
                          .cells = {group.x, group.y - RULE_UP, group.w, RULE_H}});
}

/**
 * Adds a row: its label at the left and its value at the right, or under it on a stacked glass.
 * @param glass The glass.
 * @param group The group.
 * @param line The line of the group, from 0.
 * @param label The label.
 * @param value The value. It shrinks into its part of the row.
 */
static void add_row(Glass *glass, Group group, int line, const char *label, const char *value) {
    if (glass->rows == HONORS_CAREER_ROWS) {
        return;
    }
    const int row = glass->rows++;
    const float top = group.y + LINE_PITCH * (float)line - 0.5f * LINE_H;
    const float wide = glass->stacked ? group.w : group.w * LABEL_SHARE;
    Com_Text(glass->label[row], WORDS_BYTES, "%c%s", MWUI_LITERAL_PREFIX, label);
    Com_Text(glass->value[row], WORDS_BYTES, "%c%s", MWUI_LITERAL_PREFIX, value);
    MwuiNode name = PAGE_WORDS(glass->label[row], UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_LEFT, group.x,
                               glass->stacked ? top - STACK_LABEL_UP : top, wide, LINE_H);
    MwuiNode number = glass->stacked
                          ? (MwuiNode)PAGE_WORDS(glass->value[row], UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_LEFT, group.x,
                                                 top + STACK_NUMBER_DOWN, group.w, LINE_H)
                          : (MwuiNode)PAGE_WORDS(glass->value[row], UI_FONT_STYLE_THIN_GOLD, MWUI_ALIGN_RIGHT, group.x + wide,
                                                 top, group.w - wide, LINE_H);
    name.fits = 1;
    number.fits = 1;
    name.even = 1; /* all rows shrink by one share where the glass is narrow, so their letters stay one size */
    number.even = 1;
    name.letters = LABEL_LETTERS;
    number.letters = NUMBER_LETTERS;
    add(glass, name);
    add(glass, number);
}

/**
 * Adds a row with a count.
 * @param glass The glass.
 * @param group The group.
 * @param line The line of the group, from 0.
 * @param label The label.
 * @param count The count.
 */
static void add_count(Glass *glass, Group group, int line, const char *label, uint32_t count) {
    char value[WORDS_BYTES];
    Com_Text(value, sizeof value, "%u", count);
    add_row(glass, group, line, label, value);
}

/**
 * Adds a row with a share.
 * @param glass The glass.
 * @param group The group.
 * @param line The line of the group, from 0.
 * @param label The label.
 * @param percent The share.
 */
static void add_percent(Glass *glass, Group group, int line, const char *label, int percent) {
    char value[WORDS_BYTES];
    Com_Text(value, sizeof value, "%d%%", percent);
    add_row(glass, group, line, label, value);
}

/**
 * Adds the kills for each death. A player who never died has the kills themselves.
 * @param glass The glass.
 * @param group The group.
 * @param line The line of the group.
 * @param view The player.
 */
static void add_ratio(Glass *glass, Group group, int line, const HonorsCareerView *view) {
    char value[WORDS_BYTES];
    const uint64_t deaths = view->career.deaths > 0u ? view->career.deaths : 1u;
    const uint64_t hundredths = ((uint64_t)view->career.kills * 100u + deaths / 2u) / deaths;
    Com_Text(value, sizeof value, "%u.%02u", (unsigned)(hundredths / 100u), (unsigned)(hundredths % 100u));
    add_row(glass, group, line, "K/D RATIO", value);
}

/**
 * Builds the three groups.
 * @param view The player.
 * @param left The left end of the glass.
 * @param width Its width.
 * @return The page.
 */
MwuiNode HonorsCareer_Rows(const HonorsCareerView *view, float left, float width) {
    static Glass glass;
    const HonorsCareer *career = &view->career;
    const bool narrow = width < NARROW_GLASS;
    const float side = (narrow ? NARROW_SIDE_SHARE : SIDE_SHARE) * width;
    const float gap = (narrow ? NARROW_GAP_SHARE : GAP_SHARE) * width;
    const float column = 0.5f * (width - 2.0f * side - gap);
    const float second = left + side + column + gap;
    const Group combat = {left + side, UPPER_Y, column}, enemies = {second, UPPER_Y, column};
    const Group record = {combat.x, LOWER_Y, column}, specials = {second, LOWER_Y, column};

    glass.count = 0;
    glass.rows = 0;
    glass.stacked = narrow;
    add_heading(&glass, (Group){combat.x, combat.y, 2.0f * column + gap}, "=COMBAT");
    add_count(&glass, combat, 0, "KILLS", career->kills);
    add_count(&glass, combat, 1, "DEATHS", career->deaths);
    add_ratio(&glass, combat, 2, view);
    add_count(&glass, enemies, 0, "ENEMIES KILLED", career->killed);
    add_count(&glass, enemies, 1, "ENEMIES GIBBED", career->gibbed);
    add_percent(&glass, enemies, 2, "ACCURACY", HonorsCareer_Percent(career->hits, career->shots));

    add_heading(&glass, record, "=RECORD");
    add_count(&glass, record, 0, "WINS", career->wins);
    add_count(&glass, record, 1, "MATCHES PLAYED", career->matches);
    add_percent(&glass, record, 2, "WIN RATE", HonorsCareer_Percent(career->wins, career->matches));
    add_count(&glass, record, 3, narrow ? "BEST STREAK" : "LONGEST KILLSTREAK", career->streak);

    add_heading(&glass, specials, "=SPECIALS");
    add_count(&glass, specials, 0, "SNIPE KILLS", career->snipes);
    add_count(&glass, specials, 1, "MONKEYS KILLED", career->monkeys);
    add_count(&glass, specials, 2, "CHICKENS KILLED", career->chickens);
    add_count(&glass, specials, 3, "SUICIDES", career->suicides);
    return (MwuiNode){.kind = MWUI_PAGE, .children = glass.node, .child_count = glass.count};
}

/**
 * Builds the words of the lower bay.
 * @param view The player.
 * @return The page.
 */
MwuiNode HonorsCareer_Words(const HonorsCareerView *view) {
    static char lines[BAY_WORDS][HONORS_NAME_BYTES + 1];
    static MwuiNode nodes[BAY_WORDS + 1];
    /* The rank is white, and a gold line parts the player from the fighter. */
    static const struct {
        float y, h, letters;
        int bank;
    } places[BAY_WORDS] = {{131.0f, 14.0f, 1.5f, UI_FONT_STYLE_THIN_GOLD},
                           {146.5f, 10.5f, 1.1f, UI_FONT_STYLE_THIN_WHITE},
                           {167.5f, 9.0f, 1.0f, UI_FONT_STYLE_THIN_GOLD},
                           {177.5f, 13.0f, 1.35f, UI_FONT_STYLE_THIN_GOLD},
                           {191.3f, 9.0f, 1.0f, UI_FONT_STYLE_THIN_GOLD}};
    static constexpr float LINE_Y = 161.6f, LINE_INSET = 6.5f;
    const uint32_t matches = view->career.fighter_matches;
    Com_Text(lines[0], sizeof lines[0], "%c%s", MWUI_LITERAL_PREFIX, view->name);
    Com_Text(lines[1], sizeof lines[1], "%c%s", MWUI_LITERAL_PREFIX, view->rank);
    Com_Text(lines[2], sizeof lines[2], "%c%s", MWUI_LITERAL_PREFIX, matches == 0u ? "FIGHTER" : "MOST PLAYED");
    Com_Text(lines[3], sizeof lines[3], "%c%s", MWUI_LITERAL_PREFIX, view->career.fighter_name);
    Com_Text(lines[4], sizeof lines[4], "%c%u %s", MWUI_LITERAL_PREFIX, matches, matches == 1u ? "MATCH" : "MATCHES");
    for (int i = 0; i < BAY_WORDS; i++) {
        nodes[i] = (MwuiNode)PAGE_WORDS(lines[i], places[i].bank, MWUI_ALIGN_CENTRE, BAY_X, places[i].y, BAY_W, places[i].h);
        nodes[i].letters = places[i].letters;
        nodes[i].fits = 1;
    }
    nodes[BAY_WORDS] = (MwuiNode){.kind = MWUI_FILL, .gold = 1, .alpha = RULE_ALPHA,
                                  .cells = {BAY_X + LINE_INSET, LINE_Y, BAY_W - 2.0f * LINE_INSET, RULE_H}};
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(nodes)};
}

/**
 * Builds the upper bay.
 * @param open How far the window is open.
 * @param window Receives its box.
 * @return The page.
 */
MwuiNode HonorsCareer_Bay(float open, MwuiCells *window) {
    static MwuiNode nodes[3];
    const float wide = WINDOW_SHUT_W + (k_upper_bay.w - WINDOW_SHUT_W) * open, rest = k_upper_bay.w - wide;
    const float edge = k_upper_bay.x + wide;
    int count = 0;
    *window = (MwuiCells){k_upper_bay.x, k_upper_bay.y, wide, k_upper_bay.h};
    nodes[count++] = (MwuiNode){.kind = MWUI_VIEWPORT, .id = HONORS_ID_VIEW, .window = 1, .cells = *window};
    if (rest > 0.0f) {
        const MwuiNode glass[] = {PAGE_BAY_GLASS(edge, k_upper_bay.y, rest, k_upper_bay.h)};
        nodes[count++] = glass[0];
        nodes[count++] = glass[1];
    }
    return (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = nodes, .child_count = count};
}
