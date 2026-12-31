/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The showcase of a mod pack. See pack_screen.h.
 */
#include "ui/screens/pack_screen.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_arsenal.h"
#include "assets/pack_cast.h"
#include "assets/pack_unlock.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/portrait_key.h"
#include "ui/screens/console_page.h"
#include "ui/screens/rom_text.h"
#include "ui/screens/scroll_arrows.h"
#include "ui/ui_screen.h"
#include "ui/ui_shade.h"
#include "ui/ui_text.h"

/* The grid on the glass, in cells. A part is a heading, a row of squares and their titles. */
static constexpr float GRID_X = 96.0f, CELL_HIGH = 36.0f, HEAD_HIGH = 10.0f, TITLE_HIGH = 9.0f,
                       ROW_STEP = 56.0f, PART_STEP = 60.0f;
/** The columns of a square: four of them, or three wide ones for weapons or levels alone. */
enum { FOUR = 4, FOUR_WIDE = 38, FOUR_PITCH = 41, THREE = 3, THREE_WIDE = 52, THREE_PITCH = 55 };
/** The heading row of the first part by the number of parts: one, two or three. */
static const float k_top[PACK_PART_COUNT] = {40.0f, 50.0f, 20.0f};
/** The draw alpha of an entry the player has not opened. */
enum { LOCKED_ALPHA = 90, SQUARE_ALPHA = 170 };
/** The most rows and squares a part builds, the nodes of one square and those of the whole grid. */
enum {
    ROWS_MOST = 2,
    SQUARES_MOST = ROWS_MOST * FOUR,
    SQUARE_NODES = 6,
    STUBS_MOST = 2 * FOUR,
    PART_NODES = 1 + SQUARES_MOST * SQUARE_NODES + STUBS_MOST + SCROLL_UPRIGHT_NODES,
    GRID_NODES = PACK_PART_COUNT * PART_NODES,
    BAY_NODES = 8
};
enum { WORDS = 64, TITLES = PACK_PART_COUNT * SQUARES_MOST, KEY_BYTES = 16 };

/** How the parts of a pack stand. */
typedef struct Shape {
    int count[PACK_PART_COUNT]; /* the shown entries of each */
    int parts;                  /* how many of them have any */
} Shape;

static char s_pack[PACK_ID_BYTES]; /* the pack on show */
static Pack_Part s_part;           /* of the chosen entry */
static int s_nth;                  /* which shown entry of it */
static bool s_on_back;             /* the cursor stands on GO BACK */
static int s_scroll[PACK_PART_COUNT];
static uint32_t
    s_plans[PACK_SCREEN_PLANS * 2]; /* the levels whose plan picture stands, 0 for a free place */

/** Finds the accepted pack of an id. */
static const Pack_Additive *pack_of(const char *id) {
    for (size_t i = 0; i < Pack_AdditiveCount(); ++i) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        if (strcmp(pack->id, id) == 0)
            return pack;
    }
    return nullptr;
}

/** Gives the pack on show, nullptr once it is gone or off. */
static const Pack_Additive *shown_pack(void) {
    const Pack_Additive *pack = pack_of(s_pack);
    return pack && !pack->off ? pack : nullptr;
}

static Shape shape_of(const Pack_Additive *pack) {
    Shape shape = {0};
    for (int part = 0; pack && part < PACK_PART_COUNT; ++part) {
        shape.count[part] = (int)Pack_PartCount(pack, (Pack_Part)part);
        shape.parts += shape.count[part] > 0;
    }
    return shape;
}

static int columns_of(const Shape *shape, int part) {
    return shape->parts == 1 && part != PACK_PART_CHARACTERS ? THREE : FOUR;
}

static int visible_rows(const Shape *shape) {
    return shape->parts == 1 ? ROWS_MOST : 1;
}

static int rows_of(const Shape *shape, int part) {
    const int columns = columns_of(shape, part);
    return (shape->count[part] + columns - 1) / columns;
}

/** Finds the part with entries before or after one, -1 for none. */
static int neighbour(const Shape *shape, int part, int way) {
    for (part += way; part >= 0 && part < PACK_PART_COUNT; part += way)
        if (shape->count[part] > 0)
            return part;
    return -1;
}

/** Keeps the scrolls inside their grids and the chosen entry on the glass. */
static void settle(const Shape *shape) {
    if (s_part >= PACK_PART_COUNT || shape->count[s_part] == 0) {
        s_part = (Pack_Part)(neighbour(shape, -1, 1) < 0 ? 0 : neighbour(shape, -1, 1));
        s_nth = 0;
    }
    if (s_nth >= shape->count[s_part])
        s_nth = shape->count[s_part] > 0 ? shape->count[s_part] - 1 : 0;
    const int visible = visible_rows(shape);
    for (int part = 0; part < PACK_PART_COUNT; ++part) {
        const int most = rows_of(shape, part) - visible;
        if (s_scroll[part] > most)
            s_scroll[part] = most;
        if (s_scroll[part] < 0)
            s_scroll[part] = 0;
    }
    const int row = s_nth / columns_of(shape, (int)s_part);
    if (row < s_scroll[s_part])
        s_scroll[s_part] = row;
    if (row >= s_scroll[s_part] + visible)
        s_scroll[s_part] = row - visible + 1;
}

/** Gives the entry of a row and a column of a part, the last one for a column past the end of the
 * row. */
static int entry_at(const Shape *shape, int part, int row, int column) {
    const int nth = row * columns_of(shape, part) + column;
    return nth < shape->count[part] ? nth : shape->count[part] - 1;
}

/** Names where the directions lead from a square. A row goes round, and past the rows of a part
 * stands the next part. */
static MwuiStep step_of(const Shape *shape, int part, int nth) {
    const int columns = columns_of(shape, part), row = nth / columns, column = nth % columns;
    const int left = shape->count[part] - row * columns, length = left < columns ? left : columns;
    const int before = neighbour(shape, part, -1), after = neighbour(shape, part, 1);
    MwuiStep step = {
        .right = PackScreen_Cell((Pack_Part)part, row * columns + (column + 1) % length),
        .left = PackScreen_Cell((Pack_Part)part, row * columns + (column + length - 1) % length)};
    if (row > 0) {
        step.up = PackScreen_Cell((Pack_Part)part, entry_at(shape, part, row - 1, column));
    } else if (before >= 0) {
        const int bottom = s_scroll[before] + visible_rows(shape) - 1,
                  last = rows_of(shape, before) - 1;
        step.up = PackScreen_Cell((Pack_Part)before,
                                  entry_at(shape, before, bottom < last ? bottom : last, column));
    }
    if (row + 1 < rows_of(shape, part))
        step.down = PackScreen_Cell((Pack_Part)part, entry_at(shape, part, row + 1, column));
    else if (after >= 0)
        step.down =
            PackScreen_Cell((Pack_Part)after, entry_at(shape, after, s_scroll[after], column));
    else
        step.down = PACK_ROW_BACK;
    return step;
}

/** Writes words as a literal key in capitals. A character the font does not hold reads as '?'. */
static void literal(char out[WORDS], const char *words) {
    Com_Text(out, WORDS, "%c%.*s", MWUI_LITERAL_PREFIX, WORDS - 2, words);
    for (char *at = out + 1; *at; ++at) {
        const unsigned char c = (unsigned char)*at;
        *at = (char)(c >= ' ' && c <= '~' ? toupper(c) : '?');
    }
}

bool PackScreen_PlanStands(uint32_t level, bool stands) {
    uint32_t *free_place = nullptr;
    for (size_t i = 0; i < sizeof s_plans / sizeof s_plans[0]; ++i) {
        if (s_plans[i] == level) {
            if (stands)
                return false;
            s_plans[i] = 0;
            return true;
        }
        if (!free_place && s_plans[i] == 0)
            free_place = &s_plans[i];
    }
    if (!stands || !free_place)
        return false;
    *free_place = level;
    return true;
}

static bool plan_stands(uint32_t level) {
    for (size_t i = 0; i < sizeof s_plans / sizeof s_plans[0]; ++i)
        if (s_plans[i] == level)
            return true;
    return false;
}

/** The text keys of the pictures of one build. */
static char s_pictures[TITLES + 1][KEY_BYTES];
static int s_picture_count;

static const char *picture_key(void) {
    return s_pictures[s_picture_count];
}

/**
 * Adds the picture of an entry over a box: the portrait of a character, the icon of a weapon, or
 * the picture of a level and, for a level that brings none, its plan once that is drawn.
 * @return The new count.
 */
static int add_picture(MwuiNode *out, int count, const Pack_Additive *pack, Pack_Part part,
                       size_t at, MwuiCells cells, int alpha) {
    char *key = s_pictures[s_picture_count];
    key[0] = '\0';
    if (part == PACK_PART_CHARACTERS) {
        const Pack_Character *character = &pack->characters[at];
        const int number = Pack_CastFind(character->name);
        if (number >= 0)
            UI_PortraitKey(PACK_PORTRAIT_FIRST + number, key);
        if (!character->portrait[0])
            out[count++] = (MwuiNode){.kind = MWUI_IMAGE,
                                      .text_key = UI_SHADE_PORTRAIT,
                                      .fit = MWUI_FIT_CONTAIN,
                                      .alpha = alpha,
                                      .cells = cells};
    } else if (part == PACK_PART_WEAPONS) {
        const Pack_Weapon *weapon = &pack->weapons[at];
        const int number = Pack_ArsenalFind(weapon->name);
        if (number >= 0 && weapon->spec.icon[0])
            UI_BadgeKey(Pack_ArsenalPictureOf(number, PACK_PICTURE_ICON), key);
    } else {
        const Pack_Arena *arena = &pack->arenas[at];
        if (arena->portrait[0])
            Com_Text(key, KEY_BYTES, "level/%u", (unsigned)arena->level);
        else if (plan_stands(arena->level))
            Com_Text(key, KEY_BYTES, "plan/%u", (unsigned)arena->level);
    }
    if (key[0]) {
        /* A view of a level fills its box, cut at the sides. A plan and the rest show whole. */
        const bool view = strncmp(key, "level/", 6) == 0;
        out[count++] = (MwuiNode){.kind = MWUI_IMAGE,
                                  .text_key = picture_key(),
                                  .fit = view ? MWUI_FIT_COVER : MWUI_FIT_CONTAIN,
                                  .alpha = alpha,
                                  .cells = cells};
        ++s_picture_count;
    }
    return count;
}

/** Builds one part: its heading, the squares of the rows on show, the rows past them and its tab.
 */
static int build_part(MwuiNode *out, int count, const Pack_Additive *pack, const Shape *shape,
                      int part, float top) {
    static const char *const headings[PACK_PART_COUNT] = {"=CHARACTERS", "=WEAPONS", "=LEVELS"};
    static char titles[TITLES][WORDS];
    static MwuiStep steps[TITLES];
    const int columns = columns_of(shape, part), visible = visible_rows(shape),
              scroll = s_scroll[part];
    const float wide = columns == THREE ? (float)THREE_WIDE : (float)FOUR_WIDE;
    const float pitch = columns == THREE ? (float)THREE_PITCH : (float)FOUR_PITCH;
    out[count++] = (MwuiNode){.kind = MWUI_LABEL,
                              .text_key = headings[part],
                              .bare = 1,
                              .thin = 1,
                              .bank = UI_FONT_STYLE_THIN_WHITE,
                              .align = MWUI_ALIGN_LEFT,
                              .cells = {GRID_X, top, 162.0f, HEAD_HIGH}};
    for (int slot = 0; slot < visible * columns; ++slot) {
        const int nth = scroll * columns + slot;
        if (nth >= shape->count[part])
            break;
        const size_t at = Pack_PartAt(pack, (Pack_Part)part, (size_t)nth);
        const int place = part * SQUARES_MOST + slot, id = PackScreen_Cell((Pack_Part)part, nth);
        const int alpha = Pack_EntryOpen(pack, Pack_PartList((Pack_Part)part),
                                         Pack_PartId(pack, (Pack_Part)part, at))
                              ? 0
                              : LOCKED_ALPHA;
        const float x = (float)GRID_X + pitch * (float)(slot % columns);
        const int line = slot / columns;
        const float y = top + HEAD_HIGH + (float)line * ROW_STEP;
        const MwuiCells square = {x, y, wide, CELL_HIGH};
        out[count++] = (MwuiNode){.kind = MWUI_FILL, .alpha = SQUARE_ALPHA, .cells = square};
        count = add_picture(out, count, pack, (Pack_Part)part, at, square, alpha);
        steps[place] = step_of(shape, part, nth);
        out[count++] = (MwuiNode){
            .kind = MWUI_BUTTON, .id = id, .bare = 1, .step = &steps[place], .cells = square};
        out[count++] =
            (MwuiNode){.kind = MWUI_MARK, .id = id, .mark = MWUI_MARK_BRACKETS, .cells = square};
        literal(titles[place], Pack_PartTitle(pack, (Pack_Part)part, at));
        out[count++] = (MwuiNode){.kind = MWUI_LABEL,
                                  .id = id,
                                  .text_key = titles[place],
                                  .bare = 1,
                                  .thin = 1,
                                  .fits = 1,
                                  .bank = UI_FONT_STYLE_THIN_GOLD,
                                  .align = MWUI_ALIGN_CENTRE,
                                  .alpha = alpha,
                                  .cells = {x, y + CELL_HIGH + 1.0f, wide, TITLE_HIGH}};
    }
    /* A step leads only to a row of the tree, so a row just past the glass stands as one bare cell
     * at its column. */
    for (int side = 0; side < 2; ++side) {
        const int row = side == 0 ? scroll - 1 : scroll + visible;
        for (int column = 0;
             row >= 0 && column < columns && row * columns + column < shape->count[part];
             ++column) {
            const float y =
                side == 0 ? top + 1.0f : top + HEAD_HIGH + (float)visible * ROW_STEP - 2.0f;
            out[count++] =
                (MwuiNode){.kind = MWUI_BUTTON,
                           .id = PackScreen_Cell((Pack_Part)part, row * columns + column),
                           .bare = 1,
                           .cells = {(float)GRID_X + pitch * (float)column, y, 1.0f, 1.0f}};
        }
    }
    const int rows = rows_of(shape, part);
    if (rows > visible) {
        const ScrollUpright tab = {.steel = SCROLL_ARROWS_BAR,
                                   .middle = top + HEAD_HIGH +
                                             0.5f * ((float)(visible - 1) * ROW_STEP + CELL_HIGH),
                                   .up = scroll + visible >= rows,
                                   .id = PACK_ROW_TAB + part};
        count += ScrollArrows_Upright(&tab, out + count);
    }
    return count;
}

/** Builds the words of the two bays and, for a level, its picture in the upper one. */
static int build_bays(MwuiNode *out, const Pack_Additive *pack, const Shape *shape) {
    static const char *const counted[PACK_PART_COUNT] = {"FIGHTERS", "WEAPONS", "LEVELS"};
    static const char *const one[PACK_PART_COUNT] = {"FIGHTER", "WEAPON", "LEVEL"};
    static char title[WORDS], chosen[WORDS], counts[PACK_PART_COUNT][WORDS];
    static MwuiStep back;
    int count = 0;
    back = (MwuiStep){0};
    if (pack && shape->parts > 0) {
        const size_t at = Pack_PartAt(pack, s_part, (size_t)s_nth);
        literal(title, pack->title);
        literal(chosen, Pack_PartTitle(pack, s_part, at));
        back.up = PackScreen_Cell(s_part, s_nth);
        out[count++] = (MwuiNode){.kind = MWUI_LABEL,
                                  .text_key = title,
                                  .bare = 1,
                                  .thin = 1,
                                  .fits = 1,
                                  .bank = UI_FONT_STYLE_THIN_GOLD,
                                  .align = MWUI_ALIGN_CENTRE,
                                  .cells = {20, 17, 62, 11}};
        if (s_part == PACK_PART_LEVELS)
            count = add_picture(out, count, pack, s_part, at, (MwuiCells){19, 30, 64, 63}, 0);
        out[count++] = (MwuiNode){.kind = MWUI_LABEL,
                                  .text_key = chosen,
                                  .bare = 1,
                                  .thin = 1,
                                  .fits = 1,
                                  .bank = UI_FONT_STYLE_THIN_GOLD,
                                  .align = MWUI_ALIGN_CENTRE,
                                  .cells = {20, 132, 62, 13}};
        float y = 150.0f;
        for (int part = 0; part < PACK_PART_COUNT; ++part) {
            if (shape->count[part] == 0)
                continue;
            Com_Text(counts[part], WORDS, "%c%d %s", MWUI_LITERAL_PREFIX, shape->count[part],
                     shape->count[part] == 1 ? one[part] : counted[part]);
            out[count++] = (MwuiNode){.kind = MWUI_LABEL,
                                      .text_key = counts[part],
                                      .bare = 1,
                                      .thin = 1,
                                      .fits = 1,
                                      .bank = UI_FONT_STYLE_THIN_WHITE,
                                      .align = MWUI_ALIGN_CENTRE,
                                      .cells = {20, y, 62, 10}};
            y += 11.0f;
        }
    }
    out[count++] = (MwuiNode){.kind = MWUI_BUTTON,
                              .id = PACK_ROW_BACK,
                              .text_key = "pack.back",
                              .bare = 1,
                              .thin = 1,
                              .bank = UI_FONT_STYLE_THIN_GOLD,
                              .align = MWUI_ALIGN_CENTRE,
                              .bar = MWUI_BAR_CURSOR,
                              .step = &back,
                              .cells = {20, 190, 62, 12}};
    return count;
}

static const MwuiNode *build(void *state, int *focus_id) {
    static const MwuiNode glass[] = {PAGE_SETUP_GLASS};
    static const MwuiNode steel[] = {PAGE_BAY_GLASS(18, 15, 66, 80),
                                     PAGE_BAY_GLASS(18, 128, 66, 79), PAGE_CONSOLE_LEFT,
                                     PAGE_STRAP_WORDS("=PACK")};
    static const MwuiNode bar[] = {PAGE_CONSOLE_BAR};
    static MwuiNode grid[GRID_NODES], bays[BAY_NODES + PACK_PART_COUNT], pages[5], root;
    (void)state;
    const Pack_Additive *pack = shown_pack();
    const Shape shape = shape_of(pack);
    int squares = 0;
    s_picture_count = 0;
    if (pack && shape.parts > 0) {
        settle(&shape);
        float top = k_top[shape.parts - 1];
        for (int part = 0; part < PACK_PART_COUNT; ++part) {
            if (shape.count[part] == 0)
                continue;
            squares = build_part(grid, squares, pack, &shape, part, top);
            top += PART_STEP;
        }
    } else {
        s_on_back = true;
    }
    const int words = build_bays(bays, pack, &shape);
    pages[0] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(glass)};
    pages[1] = (MwuiNode){.kind = MWUI_PAGE, .children = grid, .child_count = squares};
    pages[2] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(steel)};
    pages[3] = (MwuiNode){.kind = MWUI_PAGE, MWUI_CHILDREN(bar)};
    pages[4] = (MwuiNode){
        .kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = bays, .child_count = words};
    root = (MwuiNode){.kind = MWUI_PAGE,
                      .square = &k_narrow_widen,
                      .chrome = PAGE_CHROME_SETUP,
                      .black_surround = 1,
                      MWUI_CHILDREN(pages)};
    *focus_id = s_on_back ? PACK_ROW_BACK : PackScreen_Cell(s_part, s_nth);
    return &root;
}

static const char *words(void *state, const char *key) {
    (void)state;
    return key && strcmp(key, "pack.back") == 0 ? RomText(ROM_TEXT_GO_BACK) : nullptr;
}

static float level(void *state, int id) {
    (void)state;
    (void)id;
    return 0.0f;
}

int PackScreen_Open(const char *id, Pack_Part part, const char *entry) {
    const Pack_Additive *pack = id ? pack_of(id) : nullptr;
    if (!pack || pack->off || !Pack_HasShowcase(pack))
        return MOTECH_ERR_NOT_FOUND;
    const Shape shape = shape_of(pack);
    if (part == PACK_PART_COUNT)
    {
        const int first = neighbour(&shape, -1, 1);
        if (first < 0)
            return MOTECH_ERR_NOT_FOUND;
        part = (Pack_Part)first;
    }
    if (part < 0 || part >= PACK_PART_COUNT || shape.count[part] == 0)
        return MOTECH_ERR_NOT_FOUND;
    const int nth = entry ? Pack_PartFind(pack, part, entry) : 0;
    if (nth < 0)
        return MOTECH_ERR_NOT_FOUND;
    Com_Text(s_pack, sizeof s_pack, "%s", pack->id);
    s_part = part;
    s_nth = nth;
    s_on_back = false;
    memset(s_scroll, 0, sizeof s_scroll);
    if (UI_ScreenTop(UI_LAYER_MENU) == PACK_SCREEN_OWNER)
        return UI_ScreenRefresh(PACK_SCREEN_OWNER);
    memset(s_plans, 0, sizeof s_plans);
    return UI_ScreenOpen(PACK_SCREEN_OWNER);
}

/** Scrolls a part by one row and stands the cursor on the row that came in, in the column it was.
 */
static bool scroll_part(const Shape *shape, int part, int way) {
    const int visible = visible_rows(shape), to = s_scroll[part] + way;
    if (to < 0 || to > rows_of(shape, part) - visible)
        return false;
    const int column = s_nth % columns_of(shape, (int)s_part);
    s_scroll[part] = to;
    s_part = (Pack_Part)part;
    s_nth =
        entry_at(shape, part, way > 0 ? to + visible - 1 : to, column % columns_of(shape, part));
    s_on_back = false;
    return true;
}

/** Stands the cursor on the square of a row. False for a row that is no square of the pack or the
 * one it stands on. */
static bool stand(const Shape *shape, int id) {
    if (id < PACK_ROW_CELL)
        return false;
    const int part = (id - PACK_ROW_CELL) / PACK_ROW_STRIDE,
              nth = (id - PACK_ROW_CELL) % PACK_ROW_STRIDE;
    if (part >= PACK_PART_COUNT || nth >= shape->count[part])
        return false;
    if (!s_on_back && part == (int)s_part && nth == s_nth)
        return false;
    s_part = (Pack_Part)part;
    s_nth = nth;
    s_on_back = false;
    return true;
}

/** Takes a press or a wheel on the tab of a part. A wheel up shows the rows above. */
static bool tab_act(const Shape *shape, int part, const MwuiAction *action) {
    if (action->kind == MWUI_ACT_ADJUST)
        return scroll_part(shape, part, action->delta > 0 ? -1 : 1);
    if (action->kind != MWUI_ACT_ACTIVATE)
        return false;
    const bool below = s_scroll[part] + visible_rows(shape) < rows_of(shape, part);
    return scroll_part(shape, part, below ? 1 : -1);
}

/** Takes the cursor or a press on a row that is no tab. */
static bool row_act(const Shape *shape, const MwuiAction *action) {
    const bool points = action->kind == MWUI_ACT_FOCUS;
    if (!points && action->kind != MWUI_ACT_ACTIVATE)
        return false;
    if (points && action->id == PACK_ROW_BACK) {
        s_on_back = true;
        return false;
    }
    return stand(shape, action->id);
}

/** Tells whether an action leaves the screen: BACK, or a press on GO BACK. */
static bool leaves(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK)
        return true;
    return action->kind == MWUI_ACT_ACTIVATE && action->id == PACK_ROW_BACK;
}

int PackScreen_Action(const MwuiAction *action) {
    if (!action)
        return MOTECH_ERR_INVALID;
    if (leaves(action))
        return UI_ScreenClose(PACK_SCREEN_OWNER);
    const Shape shape = shape_of(shown_pack());
    const int part = action->id - PACK_ROW_TAB;
    const bool tab = part >= 0 && part < PACK_PART_COUNT;
    const bool moved = tab ? tab_act(&shape, part, action) : row_act(&shape, action);
    return moved ? UI_ScreenRefresh(PACK_SCREEN_OWNER) : MOTECH_OK;
}

bool PackScreen_Shown(PackScreenShown *out) {
    const Pack_Additive *pack = shown_pack();
    const Shape shape = shape_of(pack);
    if (UI_ScreenTop(UI_LAYER_MENU) != PACK_SCREEN_OWNER || !pack || shape.parts == 0)
        return false;
    *out = (PackScreenShown){.part = s_part, .number = -1};
    const size_t at = Pack_PartAt(pack, s_part, (size_t)s_nth);
    if (at >= Pack_PartTotal(pack, s_part))
        return false;
    if (s_part == PACK_PART_CHARACTERS)
        out->number = Pack_CastFind(pack->characters[at].name);
    else if (s_part == PACK_PART_WEAPONS)
        out->number = Pack_ArsenalFind(pack->weapons[at].name);
    else if (!pack->arenas[at].portrait[0])
        out->plans[out->plan_count++] = pack->arenas[at].level;
    const int columns = columns_of(&shape, PACK_PART_LEVELS),
              first = s_scroll[PACK_PART_LEVELS] * columns;
    for (int slot = 0;
         slot < visible_rows(&shape) * columns && first + slot < shape.count[PACK_PART_LEVELS];
         ++slot) {
        const int nth = first + slot;
        const Pack_Arena *arena = &pack->arenas[Pack_PartAt(pack, PACK_PART_LEVELS, (size_t)nth)];
        if (!arena->portrait[0] && out->plan_count < PACK_SCREEN_PLANS)
            out->plans[out->plan_count++] = arena->level;
    }
    return true;
}

/** The middle of the upper bay under the title of the pack, in cells. */
static constexpr float BAY_X = 51.0f, BAY_Y = 61.0f;

int PackScreen_WeaponPicture(float target_w, float target_h, MwuiRect *out) {
    /* The camera's picture is 4:3 and as tall as the page, set around the middle of the bay. */
    static constexpr float PICTURE_W = (float)MWUI_PAGE_ROWS * 4.0f / 3.0f,
                           PICTURE_H = (float)MWUI_PAGE_ROWS;
    static const MwuiCells picture = {BAY_X - 0.5f * PICTURE_W, BAY_Y - 0.5f * PICTURE_H, PICTURE_W,
                                      PICTURE_H};
    if (!out || !(target_w > 0.0f) || !(target_h > 0.0f))
        return MOTECH_ERR_INVALID;
    *out = mwui_square_box((MwuiRect){0.0f, 0.0f, target_w, target_h}, &k_narrow_widen, picture,
                           MWUI_HOLD_LEFT);
    return MOTECH_OK;
}

void UI_ScreensPack(void) {
    static const UI_ScreenDef def = {
        .owner = PACK_SCREEN_OWNER,
        .backdrop = UI_BACKDROP_ROCK,
        .layer = UI_LAYER_MENU,
        .name = "Mod pack",
        .type = &UI_SCREEN_MAP,
        .build = build,
        .text = words,
        .level = level,
    };
    const int status = UI_ScreenRegister(&def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "pack screen %d refused with status %d\n", def.owner, status);
        abort();
    }
}
