/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Mods page: one row for each active mod or pack, then REFRESH and BACK. */
#include "ui/screens/expansions_screen.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ui/mwui_menu.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/rom_text.h"
#include "ui/ui_screen.h"
#include "qcommon/com_format.h"

enum {
    EXP_ID_REFRESH = 1,
    EXP_ID_BACK = 2,
};

/* The most rows of one column. A longer list takes more columns, so REFRESH and BACK stay on the screen. The columns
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

/* Grows the row storage, which the page keeps for its next build. */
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

static const MwuiNode *expansions_build(void *state, int *focus_id) {
    (void)state;
    static MwuiNode kids[3];
    static MwuiNode panel;

    const size_t count = read_rows();
    const size_t columns = column_count(count);
    int n = 0;
    if (count)
        kids[n++] = (MwuiNode){.kind = columns > 1 ? MWUI_GRID : MWUI_VBOX,
                               .columns = columns > 1 ? (int)columns : 0,
                               .children = s_rows,
                               .child_count = (int)count};
    kids[n++] = (MwuiNode){.kind = MWUI_BUTTON, .id = EXP_ID_REFRESH, .text_key = "exp.refresh"};
    kids[n++] = (MwuiNode){.kind = MWUI_BUTTON, .id = EXP_ID_BACK, .text_key = "exp.back"};

    panel = (MwuiNode){.kind = MWUI_PANEL, .min_w = 300.0f, .children = kids, .child_count = n};
    /* A rebuild keeps the row under the cursor. An opening (0) or a row the page does not have starts on REFRESH. */
    if (*focus_id < EXP_ID_REFRESH || *focus_id > EXP_ID_BACK)
        *focus_id = EXP_ID_REFRESH;
    return ConsoleFrame_Wrap(&panel);
}

static const char *expansions_text(void *state, const char *key) {
    (void)state;
    if (!key)
        return nullptr;
    /* Mods is a port page: the cartridge has no strings for these two, so they stay literal. */
    if (strcmp(key, "exp.on") == 0)
        return "ON";
    if (strcmp(key, "exp.refresh") == 0)
        return "REFRESH";
    if (strcmp(key, "exp.back") == 0)
        return RomText(ROM_TEXT_GO_BACK);
    return nullptr;
}

static float expansions_level(void *state, int id) {
    (void)state;
    (void)id;
    return 0.0f;
}

void UI_ScreensExpansions(void) {
    const UI_ScreenDef def = {
        .owner = EXPANSIONS_SCREEN_OWNER,
        .backdrop = UI_BACKDROP_ROCK,
        .layer = UI_LAYER_MENU,
        .name = "Mod options",
        .type = &UI_SCREEN_MENU,
        .build = expansions_build,
        .text = expansions_text,
        .level = expansions_level,
        .state = nullptr,
    };
    const int status = UI_ScreenRegister(&def);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "mods screen %d refused with status %d\n", def.owner, status);
        abort();
    }
}

int Expansions_Action(const MwuiAction *action) {
    if (!action)
        return MOTECH_ERR_INVALID;
    if (action->kind == MWUI_ACT_BACK)
        return UI_ScreenClose(EXPANSIONS_SCREEN_OWNER);
    if (action->kind != MWUI_ACT_ACTIVATE)
        return MOTECH_OK;

    switch (action->id) {
    case EXP_ID_REFRESH:
        if (s_hooks.refresh)
            s_hooks.refresh(s_hooks.ctx);
        return UI_ScreenRefresh(EXPANSIONS_SCREEN_OWNER);
    case EXP_ID_BACK:
        return UI_ScreenClose(EXPANSIONS_SCREEN_OWNER);
    default:
        return MOTECH_OK;
    }
}
