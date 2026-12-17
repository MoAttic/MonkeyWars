/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Writes code/ui/n64c_prompt_marks_table.c from cart menu string tables.
 *
 * Usage:
 *   gen_prompt_marks us-rev1=<rom> us=<rom> eu=<rom> eu-x=<rom> de=<rom>
 *   gen_prompt_marks --self-test
 *
 * A ROM is a z64, v64, or n64 image.
 */
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARCHIVE_ROM_OFFSET 0x200000u
#define HEADER_WORDS 21u
#define LANGUAGE_TABLE 8u
#define STRING_TABLE 10u
#define CONNECTOR_GLYPH "N64C_MARK_CONNECTOR"
#define PROMPT_WORD_GLYPH "N64C_MARK_PROMPT_WORD"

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

typedef struct {
    const char *name;
    const char *glyph;
} NameGlyph;

static const NameGlyph k_names[] = {
    {"START", "N64C_PROMPT_START"},
    {"C-UP", "N64C_PROMPT_OPTION"},
    {"A", "N64C_PROMPT_CONFIRM"},
    {"B", "N64C_PROMPT_BACK"},
    {"Z", "N64C_PROMPT_ACTION"},
    {"L", "N64C_PROMPT_BUMPER_L"},
    {"R", "N64C_PROMPT_BUMPER_R"},
};

static const char *const k_button_words[] = {
    "BUTTON", "BOUTON", "BOTTONE", "TASTO", "TASTE",
};

static int is_upper_alnum(unsigned char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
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

static int find_prompt_mark(const char *text, MarkRow *out)
{
    size_t len = strlen(text);
    memset(out, 0, sizeof *out);

    /* 1. Quoted name: 'NAME' (leftmost match, longest name at same pos). */
    size_t best_pos = len + 1;
    const NameGlyph *best = NULL;
    for (size_t p = 0; p < len; p++) {
        if (text[p] != '\'')
            continue;
        for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; i++) {
            size_t nlen = strlen(k_names[i].name);
            if (p + 1 + nlen < len && memcmp(text + p + 1, k_names[i].name, nlen) == 0 &&
                text[p + 1 + nlen] == '\'') {
                best_pos = p;
                best = &k_names[i];
                break;
            }
        }
        if (best)
            break;
    }
    if (best) {
        size_t nlen = strlen(best->name);
        size_t start = best_pos;
        size_t end = best_pos + nlen + 2;
        out->glyph = best->glyph;
        out->start = (int)start;
        out->end = (int)end;
        if (!match_word_after(text, len, end, &out->word_from, &out->word_to, &out->key_word))
            match_word_before(text, start, &out->word_from, &out->word_to, &out->key_word);
        return 1;
    }

    /* 2. Bare name followed by gap + button word. */
    for (size_t p = 0; p < len; p++) {
        if (p > 0 && (is_upper_alnum((unsigned char)text[p - 1]) || text[p - 1] == '\''))
            continue;
        for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; i++) {
            size_t nlen = strlen(k_names[i].name);
            if (p + nlen <= len && memcmp(text + p, k_names[i].name, nlen) == 0) {
                int wf = 0, wt = 0;
                const char *kw = NULL;
                if (match_word_after(text, len, p + nlen, &wf, &wt, &kw)) {
                    out->glyph = k_names[i].glyph;
                    out->start = (int)p;
                    out->end = (int)(p + nlen);
                    out->word_from = wf;
                    out->word_to = wt;
                    out->key_word = kw;
                    return 1;
                }
            }
        }
    }

    /* 3. Button word + gap followed by bare name. */
    for (size_t p = 0; p < len; p++) {
        if (p > 0 && is_upper_alnum((unsigned char)text[p - 1]))
            continue;
        size_t wlen = 0;
        const char *word = NULL;
        if (!match_button_word_at(text, len, p, &wlen, &word))
            continue;
        size_t g = p + wlen;
        while (g < len && is_gap_char((unsigned char)text[g]))
            g++;
        if (g == p + wlen)
            continue;
        for (size_t i = 0; i < sizeof k_names / sizeof k_names[0]; i++) {
            size_t nlen = strlen(k_names[i].name);
            if (g + nlen <= len && memcmp(text + g, k_names[i].name, nlen) == 0) {
                if (g + nlen == len || (!is_upper_alnum((unsigned char)text[g + nlen]) && text[g + nlen] != '\'')) {
                    out->glyph = k_names[i].glyph;
                    out->start = (int)g;
                    out->end = (int)(g + nlen);
                    out->word_from = (int)p;
                    out->word_to = (int)(p + wlen);
                    out->key_word = key_word_for(word);
                    return 1;
                }
            }
        }
    }
    return 0;
}

static int find_string_mark(const char *text, MarkRow *out)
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

static void list_push(MarkList *list, MarkRow row)
{
    if (list->count == list->cap) {
        size_t ncap = list->cap ? list->cap * 2 : 32;
        MarkRow *grown = realloc(list->rows, ncap * sizeof *grown);
        if (!grown) {
            perror("realloc");
            exit(1);
        }
        list->rows = grown;
        list->cap = ncap;
    }
    list->rows[list->count++] = row;
}

static int row_equal(const MarkRow *a, const MarkRow *b)
{
    if (a->language != b->language || a->string_id != b->string_id || strcmp(a->glyph, b->glyph) != 0 ||
        a->start != b->start || a->end != b->end || a->word_from != b->word_from || a->word_to != b->word_to)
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

static void render_carts(FILE *fp, const CartMarks *carts, size_t ncarts)
{
    char (*names)[64] = calloc(ncarts, sizeof *names);
    if (!names) {
        perror("calloc");
        exit(1);
    }

    fprintf(fp, "/* SPDX-License-Identifier: GPL-3.0-or-later */\n");
    fprintf(fp, "/* Generated by tools/gen_prompt_marks.c from the carts' menu string tables. Do not edit. */\n");
    fprintf(fp, "#include \"n64c_prompt_marks.h\"\n\n");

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
        fprintf(fp, "static const N64cPromptMark %s[] = {\n", names[i]);
        for (size_t k = 0; k < carts[i].list.count; k++) {
            const MarkRow *r = &carts[i].list.rows[k];
            if (r->key_word)
                fprintf(fp, "    {%d, %d, %s, %d, %d, %d, %d, \"%s\"},\n",
                        r->language, r->string_id, r->glyph, r->start, r->end, r->word_from, r->word_to, r->key_word);
            else
                fprintf(fp, "    {%d, %d, %s, %d, %d, %d, %d, NULL},\n",
                        r->language, r->string_id, r->glyph, r->start, r->end, r->word_from, r->word_to);
        }
        fprintf(fp, "};\n\n");
    }

    fprintf(fp, "const N64cPromptMarkSet n64c_prompt_mark_sets[] = {\n");
    for (size_t i = 0; i < ncarts; i++)
        fprintf(fp, "    {\"%s\", %s, sizeof %s / sizeof *%s},\n", carts[i].cart, names[i], names[i], names[i]);
    fprintf(fp, "    {NULL, NULL, 0},\n");
    fprintf(fp, "};\n");
    free(names);
}

static uint32_t read_be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static uint8_t *load_rom(const char *path, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        perror(path);
        exit(1);
    }
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    fseek(fp, 0, SEEK_SET);
    if (sz < 4) {
        fprintf(stderr, "%s is too small\n", path);
        exit(1);
    }
    uint8_t *data = malloc((size_t)sz);
    if (!data || fread(data, 1, (size_t)sz, fp) != (size_t)sz) {
        fprintf(stderr, "failed to read %s\n", path);
        exit(1);
    }
    fclose(fp);
    if (data[0] == 0x37 && data[1] == 0x80 && data[2] == 0x40 && data[3] == 0x12) {
        for (size_t i = 0; i + 1 < (size_t)sz; i += 2) {
            uint8_t t = data[i];
            data[i] = data[i + 1];
            data[i + 1] = t;
        }
    } else if (data[0] == 0x40 && data[1] == 0x12 && data[2] == 0x37 && data[3] == 0x80) {
        for (size_t i = 0; i + 3 < (size_t)sz; i += 4) {
            uint8_t t0 = data[i], t1 = data[i + 1];
            data[i] = data[i + 3];
            data[i + 1] = data[i + 2];
            data[i + 2] = t1;
            data[i + 3] = t0;
        }
    } else if (!(data[0] == 0x80 && data[1] == 0x37 && data[2] == 0x12 && data[3] == 0x40)) {
        fprintf(stderr, "%s is not an N64 ROM\n", path);
        exit(1);
    }
    *out_len = (size_t)sz;
    return data;
}

static MarkList scan_rom(const uint8_t *rom, size_t rom_len)
{
    MarkList list = {0};
    if (ARCHIVE_ROM_OFFSET + 4 * HEADER_WORDS > rom_len) {
        fprintf(stderr, "ROM too small for menu archive header\n");
        exit(1);
    }
    const uint8_t *base = rom + ARCHIVE_ROM_OFFSET;
    uint32_t table = read_be32(base + 4 * LANGUAGE_TABLE);
    uint32_t table_len = read_be32(base + 4 * (LANGUAGE_TABLE + 1));
    uint32_t strings = read_be32(base + 4 * STRING_TABLE);
    uint32_t strings_len = read_be32(base + 4 * (STRING_TABLE + 1));
    uint32_t nlangs = table_len / 8;

    for (uint32_t lang = 0; lang < nlangs; lang++) {
        uint32_t first = read_be32(base + table + 8 * lang);
        uint32_t count = read_be32(base + table + 8 * lang + 4);
        uint32_t last = (lang + 1 < nlangs) ? read_be32(base + table + 8 * (lang + 1)) : strings_len;
        const uint8_t *p = base + strings + first;
        const uint8_t *end = base + strings + last;
        for (uint32_t sid = 0; sid < count && p < end; sid++) {
            const uint8_t *nul = memchr(p, '\0', (size_t)(end - p));
            size_t slen = nul ? (size_t)(nul - p) : (size_t)(end - p);
            char *s = malloc(slen + 1);
            if (!s) {
                perror("malloc");
                exit(1);
            }
            memcpy(s, p, slen);
            s[slen] = '\0';
            MarkRow row;
            if (find_string_mark(s, &row)) {
                row.language = (int)lang;
                row.string_id = (int)sid;
                list_push(&list, row);
            }
            free(s);
            p = nul ? nul + 1 : end;
        }
    }
    return list;
}

static int expect_mark(const char *text, int want_hit, const char *glyph, int s, int e, int wf, int wt, const char *kw)
{
    MarkRow got;
    int hit = find_string_mark(text, &got);
    if (hit != want_hit) {
        fprintf(stderr, "FAIL [%s]: hit=%d want=%d\n", text, hit, want_hit);
        return 1;
    }
    if (!want_hit)
        return 0;
    MarkRow want = {0, 0, glyph, s, e, wf, wt, kw};
    if (!row_equal(&got, &want)) {
        fprintf(stderr, "FAIL [%s]: got (%s %d..%d %d..%d %s) want (%s %d..%d %d..%d %s)\n",
                text, got.glyph, got.start, got.end, got.word_from, got.word_to, got.key_word ? got.key_word : "NULL",
                want.glyph, want.start, want.end, want.word_from, want.word_to, want.key_word ? want.key_word : "NULL");
        return 1;
    }
    return 0;
}

static int self_test(void)
{
    int fail = 0;
    const char *CONFIRM = "N64C_PROMPT_CONFIRM";
    const char *BACK = "N64C_PROMPT_BACK";
    const char *START = "N64C_PROMPT_START";

    fail += expect_mark("PRESS 'A' TO", 1, CONFIRM, 6, 9, 0, 0, NULL);
    fail += expect_mark("PRESS THE 'A' ", 1, CONFIRM, 10, 13, 0, 0, NULL);
    fail += expect_mark("PRESS THE 'A' BUTTON", 1, CONFIRM, 10, 13, 14, 20, "KEY");
    fail += expect_mark("PRESS 'B' TO BYPASS", 1, BACK, 6, 9, 0, 0, NULL);
    fail += expect_mark("AND PRESS 'START'", 1, START, 10, 17, 0, 0, NULL);
    fail += expect_mark("LE BOUTON 'A'", 1, CONFIRM, 10, 13, 3, 9, NULL);
    fail += expect_mark("'A' BOTTONE PER", 1, CONFIRM, 0, 3, 4, 11, NULL);
    fail += expect_mark("PREMI IL TASTO 'A'", 1, CONFIRM, 15, 18, 9, 14, NULL);
    fail += expect_mark("'A'-TASTE, UM ZU", 1, CONFIRM, 0, 3, 4, 9, NULL);
    fail += expect_mark("BOUTON A POUR", 1, CONFIRM, 7, 8, 0, 6, NULL);
    fail += expect_mark("APPUYEZ SUR LE BOUTON A", 1, CONFIRM, 22, 23, 15, 21, NULL);
    fail += expect_mark("DRbCKEN SIE DIE A-TASTE,", 1, CONFIRM, 16, 17, 18, 23, NULL);
    fail += expect_mark("PRESS THE B BUTTON", 1, BACK, 10, 11, 12, 18, "KEY");
    fail += expect_mark("A MAN WITH A PLAN", 0, NULL, 0, 0, 0, 0, NULL);
    fail += expect_mark("BUTTON TO", 1, PROMPT_WORD_GLYPH, 0, 0, 0, 6, "KEY");
    fail += expect_mark("BUTTON", 1, PROMPT_WORD_GLYPH, 0, 0, 0, 6, "KEY");
    fail += expect_mark("BOUTON POUR", 1, PROMPT_WORD_GLYPH, 0, 0, 0, 6, NULL);
    fail += expect_mark("BUTTONS", 0, NULL, 0, 0, 0, 0, NULL);
    fail += expect_mark("THE BUTTON", 0, NULL, 0, 0, 0, 0, NULL);
    fail += expect_mark("PRESS START", 0, NULL, 0, 0, 0, 0, NULL);
    fail += expect_mark("L", 0, NULL, 0, 0, 0, 0, NULL);
    fail += expect_mark("L'ARBORESCENCE", 0, NULL, 0, 0, 0, 0, NULL);
    fail += expect_mark("BOUTONS", 0, NULL, 0, 0, 0, 0, NULL);
    fail += expect_mark("= SKINS", 1, CONNECTOR_GLYPH, 0, 2, 0, 0, NULL);
    fail += expect_mark("SKINS =", 1, CONNECTOR_GLYPH, 5, 7, 0, 0, NULL);
    fail += expect_mark("=PREDEFINITA", 1, CONNECTOR_GLYPH, 0, 1, 0, 0, NULL);
    fail += expect_mark("PREDEFINITA=", 1, CONNECTOR_GLYPH, 11, 12, 0, 0, NULL);
    fail += expect_mark("A = B", 0, NULL, 0, 0, 0, 0, NULL);

    /* Render deduplication test. */
    MarkRow r1 = {0, 28, CONFIRM, 10, 13, 0, 0, NULL};
    MarkRow r2 = {0, 30, CONFIRM, 10, 13, 14, 20, "KEY"};
    CartMarks carts[3] = {
        {"us", {&r1, 1, 1}},
        {"eu", {&r1, 1, 1}},
        {"eu-x", {&r2, 1, 1}},
    };
    FILE *tmp = tmpfile();
    if (!tmp) {
        perror("tmpfile");
        return 1;
    }
    render_carts(tmp, carts, 3);
    long sz = ftell(tmp);
    rewind(tmp);
    char *buf = calloc(1, (size_t)sz + 1);
    if (!buf || fread(buf, 1, (size_t)sz, tmp) != (size_t)sz) {
        fprintf(stderr, "failed reading rendered buffer\n");
        return 1;
    }
    fclose(tmp);

    int array_defs = 0;
    for (const char *p = buf; (p = strstr(p, "static const N64cPromptMark ")) != NULL; p++)
        array_defs++;
    if (array_defs != 2) {
        fprintf(stderr, "expected 2 shared mark arrays, got %d\n", array_defs);
        fail++;
    }
    if (!strstr(buf, "{\"eu\", k_marks_us, sizeof k_marks_us / sizeof *k_marks_us}")) {
        fprintf(stderr, "eu did not share k_marks_us\n");
        fail++;
    }
    if (!strstr(buf, "{0, 30, N64C_PROMPT_CONFIRM, 10, 13, 14, 20, \"KEY\"},")) {
        fprintf(stderr, "missing KEY row\n");
        fail++;
    }
    if (!strstr(buf, "{0, 28, N64C_PROMPT_CONFIRM, 10, 13, 0, 0, NULL},")) {
        fprintf(stderr, "missing NULL key row\n");
        fail++;
    }
    free(buf);
    return fail ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--self-test") == 0)
        return self_test();
    if (argc < 2) {
        fprintf(stderr, "usage: %s <cart>=<rom>... | --self-test\n", argv[0]);
        return 2;
    }
    size_t ncarts = (size_t)(argc - 1);
    CartMarks *carts = calloc(ncarts, sizeof *carts);
    if (!carts) {
        perror("calloc");
        return 1;
    }
    for (size_t i = 0; i < ncarts; i++) {
        char *eq = strchr(argv[i + 1], '=');
        if (!eq) {
            fprintf(stderr, "expected cart=rom, got %s\n", argv[i + 1]);
            return 2;
        }
        *eq = '\0';
        size_t rom_len = 0;
        uint8_t *rom = load_rom(eq + 1, &rom_len);
        carts[i].cart = argv[i + 1];
        carts[i].list = scan_rom(rom, rom_len);
        free(rom);
    }
    render_carts(stdout, carts, ncarts);
    for (size_t i = 0; i < ncarts; i++)
        free(carts[i].list.rows);
    free(carts);
    return 0;
}
