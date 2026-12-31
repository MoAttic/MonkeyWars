/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Mods & Expansions tab: one row for each installed pack or mod with its ON or OFF, then REFRESH. A press on a row
 * opens the showcase of its pack and left and right switch it. */
#include "ui/screens/expansions_screen.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_format.h"
#include "ui/ui_scene.h"

/* The most rows of one column. A longer list takes more columns, so REFRESH and GO BACK stay on the screen. The columns
 * share the characters of one line, since the frame refuses words drawn under a quarter of their width. */
enum { EXP_COLUMN_ROWS = 8, EXP_LINE_CHARS = 48, EXP_NAME_CHARS_MIN = 4, EXP_CAPTION_BYTES = EXP_LINE_CHARS + 3 };

/* A row's caption as a literal text key: '=', the name in capitals and a colon. */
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
        (void)fprintf(stderr, "mods screen: no memory for %zu rows\n", count);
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

/* Reads the packs into the rows and gives their count. A name too long for its row is cut, and a character that the
 * font does not hold reads as '?'. */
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
        if (!Com_Format(key, EXP_CAPTION_BYTES, "=%.*s:", (int)chars, entry.title))
            key[EXP_CAPTION_BYTES - 1] = '\0';
        for (char *at = key; *at; ++at) {
            const unsigned char c = (unsigned char)*at;
            *at = (char)(c >= ' ' && c <= '~' ? toupper(c) : '?');
        }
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
    *lines = 1;
    if (count) {
        MwuiNode list = {.kind = MWUI_VBOX, .children = s_rows, .child_count = (int)count};
        if (columns > 1) {
            list.kind = MWUI_GRID;
            list.columns = (int)columns;
        }
        out[nodes++] = list;
        *lines += (int)((count + columns - 1) / columns);
    }
    out[nodes++] = (MwuiNode){.kind = MWUI_BUTTON, .id = EXPANSIONS_ROW_REFRESH, .text_key = "exp.refresh"};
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
    return strcmp(key, "exp.refresh") == 0 ? "REFRESH" : nullptr;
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

/** Opens the showcase of the pack of a row. A row with none to show sounds the refusal. */
static void open_row(int id) {
    const size_t place = (size_t)(id - EXPANSIONS_ROW_PACK);
    ExpansionsEntry entry;
    if (!Expansions_Holds(id) || !read_entry(place, &entry) || entry.fixed)
        return;
    if (!s_hooks.open || !s_hooks.open(s_hooks.ctx, place))
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_REFUSE);
}

bool Expansions_Act(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_ADJUST && turn_row(action->id))
        return true;
    if (action->kind == MWUI_ACT_ACTIVATE && action->id >= EXPANSIONS_ROW_PACK) {
        open_row(action->id);
        return false;
    }
    if (action->kind != MWUI_ACT_ACTIVATE || action->id != EXPANSIONS_ROW_REFRESH)
        return false;
    if (s_hooks.refresh)
        s_hooks.refresh(s_hooks.ctx);
    return true;
}
