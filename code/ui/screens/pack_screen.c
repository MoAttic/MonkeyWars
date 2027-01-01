/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The page of a content pack. See pack_screen.h.
 */
#include "ui/screens/pack_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_parts.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_game.h"
#include "qcommon/com_utf8.h"
#include "qcommon/pack_mods.h"
#include "ui/screens/action_pair.h"
#include "ui/screens/console_page.h"
#include "ui/screens/steel_square.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

/** The lines of words over GO BACK: the title, the state and a count for each part. */
enum { LINE_TITLE, LINE_STATUS, LINE_COUNTS, LINES = LINE_COUNTS + PACK_PART_COUNT };
enum { PAGE_NODES = STEEL_SQUARE_NODES + LINES + ACTION_ALONE_NODES, WORD_BYTES = 96 };

/** The middle of the line under the title and the way from one line to the next, in pixels of the reference window. */
static constexpr float STATUS_Y = 390.0f, LINE_STEP = 100.0f;

/** What the page tells of a pack. */
typedef struct PackFacts {
    const char *title;
    bool on;
    size_t count[PACK_PART_COUNT];
} PackFacts;

static char s_words[LINES][WORD_BYTES]; /* the lines of the pack on show, as literal keys */

/** Reads the additive pack of an id. False for none. */
static bool read_additive(const char *id, PackFacts *out) {
    for (size_t i = 0; i < Pack_AdditiveCount(); ++i) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        if (strcmp(pack->id, id) != 0)
            continue;
        *out = (PackFacts){.title = pack->title, .on = !pack->off};
        for (int part = 0; part < PACK_PART_COUNT; ++part)
            out->count[part] = Pack_PartCount(pack, (Pack_Part)part);
        return true;
    }
    return false;
}

/** Reads the mod of an id, which changes files of the game and adds no entry to a menu. False for none. */
static bool read_mod(const char *id, PackFacts *out) {
    for (int i = 1; i < Mods_Count(); ++i) { /* the first choice is the game with no mod */
        if (strcmp(Mods_Id(i), id) != 0)
            continue;
        *out = (PackFacts){.title = Mods_Name(i), .on = i == Mods_Current()};
        return true;
    }
    return false;
}

/** Reads what the page tells of an id. False for one that names no pack. */
static bool read_facts(const char *id, PackFacts *out) {
    if (!id)
        return false;
    if (strcmp(id, PACK_RAGE_WARS_ID) == 0) {
        *out = (PackFacts){.title = PACK_RAGE_WARS_TITLE,
                           .on = true,
                           .count = {PACK_RAGE_WARS_CHARACTERS, PACK_RAGE_WARS_WEAPONS, PACK_RAGE_WARS_LEVELS}};
        return true;
    }
    if (!read_additive(id, out) && !read_mod(id, out))
        return false;
    const Com_Game *game = Com_GameFind(id);
    if (game)
        out->title = game->title;
    return true;
}

/** Writes the lines of the page. A title too long for its line is cut behind a whole letter. */
static void write_lines(const PackFacts *facts) {
    static const char *const names[PACK_PART_COUNT] = {"CHARACTER", "WEAPON", "LEVEL"};
    Com_Text(s_words[LINE_TITLE], WORD_BYTES, "%c%.*s", MWUI_LITERAL_PREFIX, (int)Com_Utf8Fit(facts->title, WORD_BYTES - 2),
             facts->title);
    Com_Utf8Uncolon(s_words[LINE_TITLE] + 1);
    Com_Utf8Caption(s_words[LINE_TITLE] + 1);
    Com_Text(s_words[LINE_STATUS], WORD_BYTES, "%cSTATUS %s", MWUI_LITERAL_PREFIX, facts->on ? "ON" : "OFF");
    for (int part = 0; part < PACK_PART_COUNT; ++part)
        Com_Text(s_words[LINE_COUNTS + part], WORD_BYTES, "%c%zu %s%s", MWUI_LITERAL_PREFIX, facts->count[part], names[part],
                 facts->count[part] == 1 ? "" : "S");
}

/** Builds one line in the middle of the square: the title in the gold of the headings, the others in the large font. */
static MwuiNode line_node(int line) {
    const bool title = line == LINE_TITLE;
    const float letters = title ? STEEL_HEADING_LETTERS : STEEL_WORDS_LETTERS, half = STEEL_LINE * letters;
    const float y = title ? STEEL_HEADING : STATUS_Y + LINE_STEP * (float)(line - LINE_STATUS);
    return (MwuiNode){.kind = MWUI_LABEL,
                      .text_key = s_words[line],
                      .bare = 1,
                      .thin = title,
                      .bank = title ? UI_FONT_STYLE_THIN_GOLD : 0,
                      .fits = 1,
                      .align = MWUI_ALIGN_CENTRE,
                      .letters = letters,
                      .cells = Steel_Px(STEEL_MIDDLE - STEEL_WIDE_HALF, y - half, STEEL_MIDDLE + STEEL_WIDE_HALF, y + half)};
}

const MwuiNode *PackScreen_Build(void *state, int *focus_id) {
    static const MwuiWiden window = {.most = 0.0f};
    static const MwuiStep stays = {0};
    static const ActionWay back = {PACK_ROW_BACK, "=GO BACK", &stays};
    static MwuiNode nodes[PAGE_NODES], root;
    (void)state;
    int count = SteelSquare_Build(nodes);
    for (int line = 0; line < LINES; ++line)
        nodes[count++] = line_node(line);
    ActionPair_Alone(&back, 0.5f * (float)MWUI_PAGE_COLUMNS, &nodes[count]);
    count += ACTION_ALONE_NODES;
    root = (MwuiNode){.kind = MWUI_PAGE, .square = &window, .chrome = PAGE_CHROME_WARRIORS, .children = nodes, .child_count = count};
    *focus_id = PACK_ROW_BACK;
    return &root;
}

/**
 * Answers the text callback of the registry. Every word of the page is literal in its tree.
 * @param state Unused.
 * @param key The text key.
 * @return nullptr.
 */
static const char *no_words(void *state, const char *key) {
    (void)state;
    (void)key;
    return nullptr;
}

int PackScreen_Open(const char *id) {
    PackFacts facts;
    if (!read_facts(id, &facts))
        return MOTECH_ERR_NOT_FOUND;
    write_lines(&facts);
    return UI_ScreenTop(UI_LAYER_MENU) == PACK_SCREEN_OWNER ? UI_ScreenRefresh(PACK_SCREEN_OWNER) : UI_ScreenOpen(PACK_SCREEN_OWNER);
}

int PackScreen_Action(const MwuiAction *action) {
    if (!action)
        return MOTECH_ERR_INVALID;
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE && action->id == PACK_ROW_BACK;
    return pressed || action->kind == MWUI_ACT_BACK ? UI_ScreenClose(PACK_SCREEN_OWNER) : MOTECH_OK;
}

void UI_ScreensPack(void) {
    static const UI_ScreenDef def = {
        .owner = PACK_SCREEN_OWNER,
        .backdrop = UI_BACKDROP_ROCK,
        .layer = UI_LAYER_MENU,
        .name = "Content pack",
        .type = &UI_SCREEN_CONSOLE,
        .build = PackScreen_Build,
        .text = no_words,
    };
    const int status = UI_ScreenRegister(&def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "pack screen %d refused with status %d\n", def.owner, status);
        abort();
    }
}
