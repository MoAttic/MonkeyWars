/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "prompt_mark_rules.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    const char *glyph;
} NameGlyph;

static const NameGlyph k_names[] = {
    {"START", "PROMPT_START"},
    {"C-UP", "PROMPT_OPTION"},
    {"A", "PROMPT_CONFIRM"},
    {"B", "PROMPT_BACK"},
    {"Z", "PROMPT_ACTION"},
    {"L", "PROMPT_BUMPER_L"},
    {"R", "PROMPT_BUMPER_R"},
};

static const char *const k_button_words[] = {
    "BUTTON", "BOUTON", "BOTTONE", "TASTO", "TASTE",
};

static int is_upper_alnum(unsigned char c)
{
    int upper = c >= 'A' && c <= 'Z', digit = c >= '0' && c <= '9';
    return upper || digit;
}

static int is_gap_char(unsigned char c)
{
    return c == ' ' || c == '-';
}

static const char *key_word_for(const char *word)
{
    return strcmp(word, "BUTTON") == 0 ? "KEY" : NULL;
}

/* Match one of k_button_words at text[pos] with trailing non-[A-Z0-9]. */
static int match_button_word_at(const char *text, size_t len, size_t pos, size_t *word_len, const char **word_out)
{
    for (size_t i = 0; i < sizeof k_button_words / sizeof k_button_words[0]; i++) {
        size_t wlen = strlen(k_button_words[i]);
        if (pos + wlen <= len && memcmp(text + pos, k_button_words[i], wlen) == 0) {
            if (pos + wlen == len || !is_upper_alnum((unsigned char)text[pos + wlen])) {
                *word_len = wlen;
                *word_out = k_button_words[i];
                return 1;
            }
        }
    }
    return 0;
}

/* Match [ -]+ followed by a button word starting at pos. */
static int match_word_after(const char *text, size_t len, size_t pos, int *wfrom, int *wto, const char **kw)
{
    size_t p = pos;
    while (p < len && is_gap_char((unsigned char)text[p]))
        p++;
    if (p == pos)
        return 0;
    size_t wlen = 0;
    const char *word = NULL;
    if (!match_button_word_at(text, len, p, &wlen, &word))
        return 0;
    *wfrom = (int)p;
    *wto = (int)(p + wlen);
    *kw = key_word_for(word);
    return 1;
}

/* Match (?<![A-Z0-9])(BUTTON_WORDS)[ -]+ immediately before limit. */
static int match_word_before(const char *text, size_t limit, int *wfrom, int *wto, const char **kw)
{
    size_t p = limit;
    while (p > 0 && is_gap_char((unsigned char)text[p - 1]))
        p--;
    if (p == limit)
        return 0;
    for (size_t i = 0; i < sizeof k_button_words / sizeof k_button_words[0]; i++) {
        size_t wlen = strlen(k_button_words[i]);
        if (p >= wlen && memcmp(text + p - wlen, k_button_words[i], wlen) == 0) {
            size_t ws = p - wlen;
            if (ws == 0 || !is_upper_alnum((unsigned char)text[ws - 1])) {
                *wfrom = (int)ws;
                *wto = (int)p;
                *kw = key_word_for(k_button_words[i]);
                return 1;
            }
        }
    }
    return 0;
}

/* The name of an input at text[pos] with a quote after it, NULL when none stands there. */
static const NameGlyph *quoted_name_at(const char *text, size_t len, size_t pos)
{
    for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; i++) {
        size_t end = pos + strlen(k_names[i].name);
        if (end < len && memcmp(text + pos, k_names[i].name, end - pos) == 0 && text[end] == '\'')
            return &k_names[i];
    }
    return NULL;
}

/* 1. Quoted name: 'NAME' (leftmost match, longest name at same pos), with a button word after or before it. */
static int find_quoted_mark(const char *text, size_t len, MarkRow *out)
{
    for (size_t p = 0; p < len; p++) {
        const NameGlyph *name = text[p] == '\'' ? quoted_name_at(text, len, p + 1) : NULL;
        if (!name)
            continue;
        size_t end = p + strlen(name->name) + 2;
        out->glyph = name->glyph;
        out->start = (int)p;
        out->end = (int)end;
        if (!match_word_after(text, len, end, &out->word_from, &out->word_to, &out->key_word))
            match_word_before(text, p, &out->word_from, &out->word_to, &out->key_word);
        return 1;
    }
    return 0;
}

/* Tells whether a character may stand beside a bare name: no letter or digit of a longer word and no quote. */
static int ends_name(char c)
{
    return !is_upper_alnum((unsigned char)c) && c != '\'';
}

/* 2. Bare name followed by gap + button word. */
static int find_name_then_word(const char *text, size_t len, MarkRow *out)
{
    for (size_t p = 0; p < len; p++) {
        if (p > 0 && !ends_name(text[p - 1]))
            continue;
        for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; i++) {
            size_t nlen = strlen(k_names[i].name);
            if (p + nlen > len || memcmp(text + p, k_names[i].name, nlen) != 0)
                continue;
            if (match_word_after(text, len, p + nlen, &out->word_from, &out->word_to, &out->key_word)) {
                out->glyph = k_names[i].glyph;
                out->start = (int)p;
                out->end = (int)(p + nlen);
                return 1;
            }
        }
    }
    return 0;
}

/* The bare name of an input at text[pos] that no longer word runs on from, NULL when none stands there. */
static const NameGlyph *bare_name_at(const char *text, size_t len, size_t pos)
{
    for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; i++) {
        size_t end = pos + strlen(k_names[i].name);
        if (end > len || memcmp(text + pos, k_names[i].name, end - pos) != 0)
            continue;
        if (end == len || ends_name(text[end]))
            return &k_names[i];
    }
    return NULL;
}

/* 3. Button word + gap followed by bare name. */
static int find_word_then_name(const char *text, size_t len, MarkRow *out)
{
    for (size_t p = 0; p < len; p++) {
        size_t wlen = 0;
        const char *word = NULL;
        if (p > 0 && is_upper_alnum((unsigned char)text[p - 1]))
            continue;
        if (!match_button_word_at(text, len, p, &wlen, &word))
            continue;
        size_t g = p + wlen;
        while (g < len && is_gap_char((unsigned char)text[g]))
            g++;
        const NameGlyph *name = g > p + wlen ? bare_name_at(text, len, g) : NULL;
        if (!name)
            continue;
        out->glyph = name->glyph;
        out->start = (int)g;
        out->end = (int)(g + strlen(name->name));
        out->word_from = (int)p;
        out->word_to = (int)(p + wlen);
        out->key_word = key_word_for(word);
        return 1;
    }
    return 0;
}

static int find_prompt_mark(const char *text, MarkRow *out)
{
    size_t len = strlen(text);
    memset(out, 0, sizeof *out);
    return find_quoted_mark(text, len, out) || find_name_then_word(text, len, out) || find_word_then_name(text, len, out);
}

int find_string_mark(const char *text, MarkRow *out)
{
    if (find_prompt_mark(text, out))
        return 1;
    size_t len = strlen(text);
    memset(out, 0, sizeof *out);
    if (len >= 1 && text[0] == '=') {
        out->glyph = CONNECTOR_GLYPH;
        out->start = 0;
        out->end = (len >= 2 && text[1] == ' ') ? 2 : 1;
        return 1;
    }
    if (len >= 1 && text[len - 1] == '=') {
        out->glyph = CONNECTOR_GLYPH;
        out->start = (int)(len - ((len >= 2 && text[len - 2] == ' ') ? 2 : 1));
        out->end = (int)len;
        return 1;
    }
    /* A line that opens with a button word and names no input carries the word of a prompt the line before it in the
       menu split off ("PRESS THE 'A' " over "BUTTON TO"). */
    {
        size_t wlen = 0;
        const char *word = NULL;
        if (match_button_word_at(text, len, 0, &wlen, &word)) {
            out->glyph = PROMPT_WORD_GLYPH;
            out->word_from = 0;
            out->word_to = (int)wlen;
            out->key_word = key_word_for(word);
            return 1;
        }
    }
    return 0;
}

int row_equal(const MarkRow *a, const MarkRow *b)
{
    if (a->language != b->language || a->string_id != b->string_id || strcmp(a->glyph, b->glyph) != 0)
        return 0;
    if (a->start != b->start || a->end != b->end)
        return 0;
    if (a->word_from != b->word_from || a->word_to != b->word_to)
        return 0;
    if (a->key_word == NULL && b->key_word == NULL)
        return 1;
    if (a->key_word == NULL || b->key_word == NULL)
        return 0;
    return strcmp(a->key_word, b->key_word) == 0;
}

static int list_equal(const MarkList *a, const MarkList *b)
{
    if (a->count != b->count)
        return 0;
    for (size_t i = 0; i < a->count; i++)
        if (!row_equal(&a->rows[i], &b->rows[i]))
            return 0;
    return 1;
}

static void make_array_name(const char *cart, char *buf, size_t cap)
{
    size_t n = (size_t)snprintf(buf, cap, "k_marks_");
    for (size_t i = 0; cart[i] && n + 1 < cap; i++) {
        unsigned char c = (unsigned char)cart[i];
        buf[n++] = (isalnum(c) || c == '_') ? (char)c : '_';
    }
    buf[n] = '\0';
}

void render_carts(FILE *fp, const CartMarks *carts, size_t ncarts)
{
    char (*names)[64] = calloc(ncarts, sizeof *names);
    if (!names) {
        perror("calloc");
        exit(1);
    }

    (void)fprintf(fp, "/* SPDX-License-Identifier: GPL-3.0-or-later */\n");
    (void)fprintf(fp, "/* Generated by tools/gen_prompt_marks.c from the carts' menu string tables. Do not edit. */\n");
    (void)fprintf(fp, "#include \"prompt_marks.h\"\n\n");

    for (size_t i = 0; i < ncarts; i++) {
        int shared = -1;
        for (size_t j = 0; j < i; j++) {
            if (list_equal(&carts[i].list, &carts[j].list)) {
                shared = (int)j;
                break;
            }
        }
        if (shared >= 0) {
            memcpy(names[i], names[shared], sizeof names[i]);
            continue;
        }
        make_array_name(carts[i].cart, names[i], sizeof names[i]);
        (void)fprintf(fp, "static const PromptMark %s[] = {\n", names[i]);
        for (size_t k = 0; k < carts[i].list.count; k++) {
            const MarkRow *r = &carts[i].list.rows[k];
            if (r->key_word)
                (void)fprintf(fp, "    {%d, %d, %s, %d, %d, %d, %d, \"%s\"},\n",
                              r->language, r->string_id, r->glyph, r->start, r->end, r->word_from, r->word_to,
                              r->key_word);
            else
                (void)fprintf(fp, "    {%d, %d, %s, %d, %d, %d, %d, NULL},\n",
                              r->language, r->string_id, r->glyph, r->start, r->end, r->word_from, r->word_to);
        }
        (void)fprintf(fp, "};\n\n");
    }

    (void)fprintf(fp, "const PromptMarkSet prompt_mark_sets[] = {\n");
    for (size_t i = 0; i < ncarts; i++)
        (void)fprintf(fp, "    {\"%s\", %s, sizeof %s / sizeof *%s},\n", carts[i].cart, names[i], names[i], names[i]);
    (void)fprintf(fp, "    {NULL, NULL, 0},\n");
    (void)fprintf(fp, "};\n");
    free(names);
}
