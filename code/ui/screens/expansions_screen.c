/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Content Packs tab: TUROK RAGE WARS, always ON, one row for each installed pack or mod with its ON or OFF, then ADD CONTENT. A press on a row
 * opens the page of its pack or the installer, and left and right switch a pack or mod. */
#include "ui/screens/expansions_screen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_game.h"
#include "qcommon/com_letters.h"
#include "ui/ui_scene.h"

/* The most rows of one column. A longer list takes more columns, so TUROK RAGE WARS, ADD CONTENT and GO BACK stay on the screen. The columns
 * share the characters of one line, since the frame refuses words drawn under a quarter of their width. */
enum { EXP_COLUMN_ROWS = 7, EXP_LINE_CHARS = 48, EXP_NAME_CHARS_MIN = 4, EXP_CAPTION_BYTES = EXP_LINE_CHARS * (int)COM_UTF8_MOST + 2 };

/* A row's caption as a literal text key: '=' and the name in capitals with no colon. */
typedef struct ExpansionsCaption {
    char key[EXP_CAPTION_BYTES];
} ExpansionsCaption;

static ExpansionsHooks s_hooks;
static ExpansionsCaption *s_captions;
static MwuiNode *s_rows;
static size_t s_room, s_count; /* the rows there is room for, and those of the last build */

/* Grows the row storage, which the tab keeps for its next build. */
static void reserve(size_t count) {
    if (count <= s_room)
        return;
    ExpansionsCaption *captions = realloc(s_captions, count * sizeof *captions);
    if (captions)
        s_captions = captions;
    MwuiNode *rows = realloc(s_rows, count * sizeof *rows);
    if (rows)
        s_rows = rows;
    if (!captions || !rows) {
        (void)fprintf(stderr, "content packs: no memory for %zu rows\n", count);
        abort();
    }
    s_room = count;
}

/* Gives the columns that a list of rows takes. */
static size_t column_count(size_t rows) {
    return (rows + EXP_COLUMN_ROWS - 1) / EXP_COLUMN_ROWS;
}

/* Reads the pack or mod at a place. False past the last one and with no hook. */
static bool read_entry(size_t index, ExpansionsEntry *out) {
    *out = (ExpansionsEntry){0};
    return s_hooks.entry && s_hooks.entry(s_hooks.ctx, index, out);
}

/* Writes the caption of a title. The colons go before the cut, so they take none of the letters of the row. */
static void write_caption(char *key, const char *title, size_t chars) {
    Com_Text(key, EXP_CAPTION_BYTES, "=%.*s", (int)Com_Utf8Fit(title, EXP_CAPTION_BYTES - 2), title);
    Com_Utf8Uncolon(key + 1);
    key[1 + Com_LettersFirst(key + 1, chars)] = '\0';
    Com_Utf8Caption(key);
}

/* Reads the packs into the rows and gives their count. A name of too many letters for its row is cut. */
static size_t read_rows(void) {
    ExpansionsEntry entry;
    size_t count = 0;
    while (read_entry(count, &entry))
        ++count;
    reserve(count);
    size_t chars = count ? EXP_LINE_CHARS / column_count(count) : EXP_LINE_CHARS;
    if (chars < EXP_NAME_CHARS_MIN)
        chars = EXP_NAME_CHARS_MIN;
    for (size_t i = 0; i < count; ++i) {
        char *key = s_captions[i].key;
        if (!read_entry(i, &entry))
            return i;
        const Com_Game *game = Com_GameFind(entry.id);
        write_caption(key, game ? game->title : entry.title, chars);
        s_rows[i] = (MwuiNode){.kind = MWUI_CHOICE, .id = EXPANSIONS_ROW_PACK + (int)i, .text_key = key,
                               .value_key = entry.on ? "exp.on" : "exp.off", .disabled = entry.fixed, .leads = 1,
                               .say = MWUI_SAY_PRESS};
    }
    return count;
}

void Expansions_Bind(const ExpansionsHooks *hooks) {
    s_hooks = hooks ? *hooks : (ExpansionsHooks){0};
}

int Expansions_Rows(MwuiNode *out, int *lines) {
    const size_t count = s_count = read_rows();
    const size_t columns = column_count(count);
    int nodes = 0;
    *lines = 2;
    out[nodes++] = (MwuiNode){.kind = MWUI_CHOICE, .id = EXPANSIONS_ROW_RAGE_WARS, .text_key = "exp.rage_wars",
                              .value_key = "exp.on", .value_disabled = 1, .leads = 1, .say = MWUI_SAY_PRESS};
    if (count) {
        MwuiNode list = {.kind = MWUI_VBOX, .children = s_rows, .child_count = (int)count};
        if (columns > 1) {
            list.kind = MWUI_GRID;
            list.columns = (int)columns;
        }
        out[nodes++] = list;
        *lines += (int)((count + columns - 1) / columns);
    }
    out[nodes++] = (MwuiNode){
        .kind = MWUI_BUTTON, .id = EXPANSIONS_ROW_ADD, .text_key = "exp.add", .disabled = !s_hooks.add};
    return nodes;
}

bool Expansions_Holds(int id) {
    if (id < EXPANSIONS_ROW_PACK || (size_t)(id - EXPANSIONS_ROW_PACK) >= s_count)
        return false;
    return !s_rows[id - EXPANSIONS_ROW_PACK].disabled;
}

const char *Expansions_Words(const char *key) {
    /* The cartridge has no strings for these, so they stay literal. */
    if (strcmp(key, "exp.on") == 0)
        return "ON";
    if (strcmp(key, "exp.off") == 0)
        return "OFF";
    if (strcmp(key, "exp.add") == 0)
        return "ADD CONTENT";
    return strcmp(key, "exp.rage_wars") == 0 ? "TUROK RAGE WARS" : nullptr;
}

/* Turns the pack of a row to the other state. A greyed row and one that is gone take nothing. */
static bool turn_row(int id) {
    ExpansionsEntry entry;
    if (!Expansions_Holds(id))
        return false;
    const size_t place = (size_t)(id - EXPANSIONS_ROW_PACK);
    if (!read_entry(place, &entry) || entry.fixed)
        return false;
    if (s_hooks.turn)
        s_hooks.turn(s_hooks.ctx, place, !entry.on);
    return true;
}

/** Opens the page of Rage Wars, that of the pack or mod of a row, or the installer. */
static bool open_page(int id) {
    if (id == EXPANSIONS_ROW_ADD)
        return s_hooks.add(s_hooks.ctx);
    if (id == EXPANSIONS_ROW_RAGE_WARS)
        return s_hooks.open_rage_wars && s_hooks.open_rage_wars(s_hooks.ctx);
    return s_hooks.open && s_hooks.open(s_hooks.ctx, (size_t)(id - EXPANSIONS_ROW_PACK));
}

/** Tells whether a press on a row opens something now. Rage Wars always does, and a greyed row and a pack that is gone do not. */
static bool opens(int id) {
    ExpansionsEntry entry;
    if (id == EXPANSIONS_ROW_ADD)
        return s_hooks.add != nullptr;
    if (id == EXPANSIONS_ROW_RAGE_WARS)
        return true;
    return Expansions_Holds(id) && read_entry((size_t)(id - EXPANSIONS_ROW_PACK), &entry) && !entry.fixed;
}

bool Expansions_Act(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_ADJUST)
        return turn_row(action->id);
    if (action->kind == MWUI_ACT_ACTIVATE && opens(action->id) && !open_page(action->id))
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_REFUSE);
    return false;
}
