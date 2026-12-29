/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Mods & Expansions tab: one row for each active mod or pack, then REFRESH. */
#include "ui/screens/expansions_screen.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_format.h"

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
static size_t s_room;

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

/* Reads the names into the rows and gives their count. A name too long for its row is cut, and a character that the
 * font does not hold reads as '?'. */
static size_t read_rows(void) {
    const char *(*const active)(void *, size_t) = s_hooks.active;
    void *const ctx = s_hooks.ctx;
    if (!active)
        return 0;
    size_t count = 0;
    while (active(ctx, count))
        ++count;
    reserve(count);
    size_t chars = count ? EXP_LINE_CHARS / column_count(count) : EXP_LINE_CHARS;
    if (chars < EXP_NAME_CHARS_MIN)
        chars = EXP_NAME_CHARS_MIN;
    for (size_t i = 0; i < count; ++i) {
        char *key = s_captions[i].key;
        if (!Com_Format(key, EXP_CAPTION_BYTES, "=%.*s:", (int)chars, active(ctx, i)))
            key[EXP_CAPTION_BYTES - 1] = '\0';
        for (char *at = key; *at; ++at) {
            const unsigned char c = (unsigned char)*at;
            *at = (char)(c >= ' ' && c <= '~' ? toupper(c) : '?');
        }
        s_rows[i] = (MwuiNode){.kind = MWUI_CHOICE, .text_key = key, .value_key = "exp.on", .disabled = 1,
                               .undimmed = 1};
    }
    return count;
}

void Expansions_Bind(const ExpansionsHooks *hooks) {
    s_hooks = hooks ? *hooks : (ExpansionsHooks){0};
}

int Expansions_Rows(MwuiNode *out, int *lines) {
    const size_t count = read_rows();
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

const char *Expansions_Words(const char *key) {
    /* The cartridge has no strings for these two, so they stay literal. */
    if (strcmp(key, "exp.on") == 0)
        return "ON";
    return strcmp(key, "exp.refresh") == 0 ? "REFRESH" : nullptr;
}

bool Expansions_Act(const MwuiAction *action) {
    if (action->kind != MWUI_ACT_ACTIVATE || action->id != EXPANSIONS_ROW_REFRESH)
        return false;
    if (s_hooks.refresh)
        s_hooks.refresh(s_hooks.ctx);
    return true;
}
