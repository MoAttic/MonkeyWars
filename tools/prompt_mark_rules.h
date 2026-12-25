/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The rules that mark the button names, button words and connectors of a menu string, and the writer of the C table that
 * holds the marks. tools/gen_prompt_marks.c feeds them the strings of the carts. */
#ifndef PROMPT_MARK_RULES_H
#define PROMPT_MARK_RULES_H
#include <stddef.h>
#include <stdio.h>

#define CONNECTOR_GLYPH "MARK_CONNECTOR"
#define PROMPT_WORD_GLYPH "MARK_PROMPT_WORD"

typedef struct {
    int language;
    int string_id;
    const char *glyph;
    int start;
    int end;
    int word_from;
    int word_to;
    const char *key_word;
} MarkRow;

typedef struct {
    MarkRow *rows;
    size_t count;
    size_t cap;
} MarkList;

typedef struct {
    const char *cart;
    MarkList list;
} CartMarks;

/* Finds the mark of a string. Returns 0 when it has none. The language and string id of the row stay 0. */
int find_string_mark(const char *text, MarkRow *out);

int row_equal(const MarkRow *a, const MarkRow *b);

/* Writes the table source. Carts with equal marks share one array. The caller checks fp for a write error. */
void render_carts(FILE *fp, const CartMarks *carts, size_t ncarts);
#endif
