/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile paths, damaged language files and string tables, and the bounds of the prompt mark rules.
 */
#include "packaging/native/inst.h"
#include "packaging/native/inst_text.h"
#include "prompt_mark_rules.h"
#include "test_check.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define USER "installer_edges_user"
#define LANGUAGES USER "/mods"

static uint32_t next_random(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    return *state = x;
}

static void be32_put(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24u);
    p[1] = (uint8_t)(v >> 16u);
    p[2] = (uint8_t)(v >> 8u);
    p[3] = (uint8_t)v;
}

/* ---- paths ---- */

static void expect_dir(const char *option, const char *resolved, const char *want) {
    char out[64];
    Test_Check(inst_user_dir(out, sizeof out, option, resolved) == 0 && !strcmp(out, want), want);
}

static void path_edges(void) {
    expect_dir("a////", NULL, "a");
    expect_dir("////", NULL, "/");
    expect_dir("", "r//s/", "r/s");
    expect_dir("C:\\", NULL, "C:\\");
    expect_dir("C:/", NULL, "C:/");
    expect_dir("x/\"\"\"", NULL, "x");
    expect_dir("../..", NULL, "../..");
    char out[INST_PATH];
    Test_Check(inst_user_dir(out, sizeof out, NULL, NULL) == -1, "nothing applies");
    Test_Check(inst_user_dir(out, sizeof out, "", "") == -1, "both empty");
    Test_Check(inst_user_dir(out, 4, "abc", NULL) == 0, "exact room");
    Test_Check(inst_user_dir(out, 3, "abc", NULL) == -1, "one byte short");
    Test_Check(inst_user_dir(out, 0, "abc", NULL) == -1, "no room");

    static char overlong[3 * INST_PATH];
    memset(overlong, 'p', sizeof overlong - 1);
    Test_Check(inst_user_dir(out, sizeof out, overlong, NULL) == -1, "overlong option");
    Test_Check(inst_program_base(out, sizeof out, overlong, false) == -1, "overlong program");
    Test_Check(inst_program_base(out, sizeof out, NULL, false) == -1, "no program");
    Test_Check(inst_program_base(out, sizeof out, "", false) == -1, "empty program");
    Test_Check(!inst_program_base(out, sizeof out, "/", false) && !strcmp(out, "/base"), "root");
    Test_Check(!inst_program_base(out, sizeof out, "a//b\\", false) && !strcmp(out, "a/b/base"),
               "separators");
    Test_Check(inst_user_prepare(overlong) == -1, "overlong user");

    Test_Check(inst_user_prepare_game(USER "///", "game") == 0, "the tree is made");
    Test_Check(inst_user_prepare_game(USER, "") == 0 && inst_user_prepare_game(USER, NULL) == 0,
               "no game id");
    FILE *f = fopen(USER "/logs/plain", "wb");
    Test_Check(f && !fclose(f), "a plain file");
    Test_Check(inst_user_prepare(USER "/logs/plain") == -1, "a file is no user folder");
    Test_Check(!remove(USER "/logs/plain"), "the plain file goes");
    inst_log_rotate(overlong, "x", 3);
    inst_log_rotate(USER "/logs", overlong, 3);
    inst_log_rotate(USER "/logs", "x", 0);
    inst_log_rotate(USER "/logs", "x", -1);

    static const char *const unsafe[] = {"",    "/",    "/a",   "a/",     ".",    "..",      "./a",
                                         "a/.", "a/..", "../a", "a/../b", "a//b", "a\\..\\b"};
    for (size_t i = 0; i < sizeof unsafe / sizeof *unsafe; ++i)
        Test_Check(!inst_safe_path(unsafe[i]), "an unsafe path is refused");
    Test_Check(!inst_safe_path(NULL), "no path");
    Test_Check(inst_safe_path("...") && inst_safe_path(".a") && inst_safe_path("a./b.."),
               "dots inside a name");
    char name[257];
    memset(name, 'n', sizeof name);
    name[255] = 0;
    Test_Check(inst_safe_path(name), "255 bytes");
    name[255] = 'n';
    name[256] = 0;
    Test_Check(!inst_safe_path(name), "256 bytes");
}

/* ---- language files ---- */

/* Loads one file alone and tells how many strings of the language it gave, -1 when it was skipped.
 */
static long load_one(const char *file, const void *bytes, size_t size) {
    char path[256];
    Test_Check(snprintf(path, sizeof path, LANGUAGES "/%s", file) < (int)sizeof path, "a path");
    FILE *f = fopen(path, "wb");
    Test_Check(f && fwrite(bytes, 1, size, f) == size && !fclose(f), "the fixture writes");
    InstI18nSet *set = inst_i18n_set_new();
    size_t skipped = 0;
    Test_Check(set && inst_i18n_set_load(set, LANGUAGES, false, &skipped) == 0,
               "damage is no error");
    const long result = skipped ? -1 : (long)inst_i18n_set_size(set, "fr");
    inst_i18n_set_free(set);
    Test_Check(!remove(path), "the fixture goes");
    return result;
}

static long load_text(const char *json) {
    return load_one("fr.json", json, strlen(json));
}

static void language_files(void) {
    static const char good[] =
        "{\"name\":\"F\",\"strings\":{\"a\":\"\\u00e9\\ud83d\\ude00\"},"
        "\"marks\":{\"a\":{\"glyph\":1,\"key_word\":\"TOUCHE_TOO_LONG\"}},\"x\":[1,{\"y\":[]}]}";
    Test_Check(load_text(good) == 1, "a whole file");
    for (size_t n = 0; n + 1 < sizeof good; ++n)
        Test_Check(load_one("fr.json", good, n) == -1, "every truncation is skipped");
    static const char *const bad[] = {
        "[]",
        "{\"strings\":[]}",
        "{\"strings\":{\"a\":1}}",
        "{\"strings\":{\"a\":\"\\q\"}}",
        "{\"strings\":{\"a\":\"\\u12\"}}",
        "{\"strings\":{\"a\":\"\\u12zz\"}}",
        "{\"strings\":{\"a\":\"\\ud800\"}}",
        "{\"strings\":{\"a\":\"\\udc00\"}}",
        "{\"strings\":{\"a\":\"\\ud800\\u0041\"}}",
        "{\"marks\":{\"a\":[]}}",
        "{\"marks\":{\"a\":{\"glyph\":\"x\"}}}",
        "{\"x\":[[[[[[[[[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]]]]]]]]]}",
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(load_text(bad[i]) == -1, bad[i]);
    Test_Check(load_text("{}") == 0, "no strings");
    Test_Check(load_text("{\"strings\":{\"\":\"x\",\"A\":\"1\",\"a\":\"2\"}}") == 1,
               "no empty key, one per case");
    Test_Check(load_one("abcdefghijklmnop.json", "{}", 2) == -1, "a code too long");
    Test_Check(load_one("a_b.json", "{}", 2) == -1, "a code with an underscore");
    Test_Check(load_one("-.json", "{}", 2) == -1, "a bare dash");
    Test_Check(inst_i18n_set_load(NULL, "no_such_folder", false, NULL) == 0, "a missing folder");

    static const char *const codes[] = {NULL,
                                        "",
                                        "-",
                                        "a-",
                                        "-a",
                                        "a--b",
                                        "abcdefghi",
                                        "..",
                                        "a/b",
                                        "fr\n",
                                        "en us",
                                        "\xc3\xa9",
                                        "abcdefgh-abcdefg"};
    for (size_t i = 0; i < sizeof codes / sizeof *codes; ++i)
        Test_Check(!inst_i18n_code_valid(codes[i]), "a bad language tag");
    Test_Check(inst_i18n_code_valid("abcdefgh") && inst_i18n_code_valid("abcdefgh-abcdef"),
               "the longest tags");
    Test_Check(!inst_i18n_cart_code(NULL, 0) && !inst_i18n_cart_code("jp", 0) &&
                   !inst_i18n_cart_code("eu", 4) && !inst_i18n_cart_code("us", SIZE_MAX),
               "no code past a cart");
}

/* ---- the menu archive ---- */

typedef struct {
    uint8_t bytes[256];
    size_t size;
} Archive;

static int archive_read(void *context, size_t offset, void *out, size_t size) {
    const Archive *a = context;
    if (offset < 0x200000u || offset - 0x200000u > a->size || size > a->size - (offset - 0x200000u))
        return -1;
    memcpy(out, a->bytes + (offset - 0x200000u), size);
    return 0;
}

/* English and French, two strings each, and one menu page of 4 bytes. */
static Archive archive_make(void) {
    static const char strings[] = "Play\0Quit\0Jouer\0Quit";
    Archive a = {.size = 84 + 16 + sizeof strings + 12 + 4};
    const uint32_t at = 100 + sizeof strings;
    be32_put(a.bytes + 32, 84);
    be32_put(a.bytes + 36, 16);
    be32_put(a.bytes + 40, 100);
    be32_put(a.bytes + 44, sizeof strings);
    be32_put(a.bytes + 48, at);
    be32_put(a.bytes + 52, 12);
    be32_put(a.bytes + 56, at + 12);
    be32_put(a.bytes + 60, 4);
    be32_put(a.bytes + 88, 2);
    be32_put(a.bytes + 92, 10);
    be32_put(a.bytes + 96, 2);
    memcpy(a.bytes + 100, strings, sizeof strings);
    be32_put(a.bytes + at + 4, 4);
    return a;
}

static int extract(const Archive *a, size_t *added) {
    Archive copy = *a;
    InstI18nSet *set = inst_i18n_set_new();
    Test_Check(set != NULL, "a set");
    const int result = inst_i18n_extract(set, "eu", archive_read, &copy, NULL, NULL, added);
    inst_i18n_set_free(set);
    return result;
}

static void archive_edges(void) {
    Archive good = archive_make();
    size_t added = 0;
    InstI18nSet *set = inst_i18n_set_new();
    Test_Check(set && !inst_i18n_extract(set, "eu", archive_read, &good, NULL, NULL, &added),
               "the archive reads");
    Test_Check(added == 6, "two strings and the resident one in two languages");
    const char *keys[] = {"PLAY", NULL, "", "Quit"};
    InstI18nLocale *locale = inst_i18n_locale_new(set, keys, 4);
    Test_Check(inst_i18n_locale_count(locale) == 2 &&
                   !strcmp(inst_i18n_locale_code(locale, 0), "en"),
               "two shown");
    Test_Check(!inst_i18n_locale_code(locale, 2) && !inst_i18n_locale_name(locale, SIZE_MAX),
               "no third");
    InstI18nString text;
    Test_Check(inst_i18n_translate(locale, "fr", 0, &text) && !strcmp(text.text, "Jouer"),
               "French");
    Test_Check(!inst_i18n_translate(locale, "zz", 3, &text),
               "an unknown language keeps the cartridge text");
    const int ids[] = {-1, 1, 2, 4, 0x40000000};
    for (size_t i = 0; i < 5; ++i)
        Test_Check(!inst_i18n_translate(locale, "fr", ids[i], &text), "no text for a bad id");
    Test_Check(!inst_i18n_translate_key(locale, NULL, NULL, &text), "no key");
    Test_Check(!inst_i18n_translate_key(locale, "fr", "", &text), "an empty key");
    inst_i18n_locale_free(locale);

    Test_Check(inst_i18n_extract(NULL, "eu", archive_read, &good, NULL, NULL, NULL) == -1,
               "no set");
    const uint32_t hostile[] = {0, 7, 72, 0x100001u, UINT32_MAX};
    for (size_t word = 32; word <= 44; word += 4)
        for (size_t i = 0; i < 5; ++i) {
            Archive a = good;
            be32_put(a.bytes + word, hostile[i]);
            /* A table at offset 0 or 7 lies inside the archive, so it may read. */
            const int result = extract(&a, &added);
            Test_Check(result == 0 || result == -1, "a hostile header returns");
            Test_Check(i < 3 || result == -1, "an offset past the limit is refused");
        }
    for (size_t n = 0; n < 110; ++n) { /* from 110 on English reads and French is left out */
        Archive a = good;
        a.size = n;
        Test_Check(extract(&a, &added) == -1, "a truncated archive");
    }
    Archive open_string = good;
    be32_put(open_string.bytes + 44, 9);
    be32_put(open_string.bytes + 36, 8);
    Test_Check(extract(&open_string, &added) == -1, "a string with no end");
}

static void text_edges(void) {
    Archive a = archive_make();
    InstTextTable table;
    size_t count = 0;
    Test_Check(!inst_text_menu_languages(a.bytes, a.size, &count) && count == 2, "two languages");
    Test_Check(!inst_text_menu_read(a.bytes, a.size, 1, &table) && table.row_count == 2,
               "French reads");
    char *json = NULL;
    size_t size = 0;
    Test_Check(inst_text_json(&table, "../x", &json, &size) == -1 && errno == EINVAL,
               "a bad language");
    inst_text_free(&table);
    Test_Check(inst_text_json(&table, "fr", &json, &size) == -1, "an empty table");
    Test_Check(inst_text_menu_read(a.bytes, a.size, 2, &table) == -1, "no third language");
    Test_Check(inst_text_menu_read(a.bytes, a.size, SIZE_MAX, &table) == -1, "nor a huge one");
    for (size_t n = 0; n < 100 + 20; ++n)
        Test_Check(inst_text_menu_read(a.bytes, n, 0, &table) == -1, "a truncated archive");
    const uint32_t counts[] = {0, 11, UINT32_MAX};
    for (size_t i = 0; i < 3; ++i) {
        Archive edit = a;
        be32_put(edit.bytes + 88, counts[i]);
        Test_Check(inst_text_menu_read(edit.bytes, edit.size, 0, &table) == -1,
                   "a hostile string count");
    }
    Archive padded = a;
    be32_put(padded.bytes + 88, 1);
    Test_Check(inst_text_menu_read(padded.bytes, padded.size, 0, &table) == -1,
               "a string past the count");

    InstMenuPage page;
    Test_Check(!inst_text_page(a.bytes, a.size, 0, &page) && page.size == 4, "one page");
    Test_Check(inst_text_page(a.bytes, a.size, 1, &page) == -1, "no second page");
    be32_put(a.bytes + 100 + 21, UINT32_MAX);
    Test_Check(inst_text_page(a.bytes, a.size, 0, &page) == -1, "a page outside its block");
    be32_put(a.bytes + 52, 11);
    Test_Check(inst_text_page_count(a.bytes, a.size, &count) == -1, "a ragged directory");

    char path[64];
    Test_Check(inst_text_path(path, 0, INST_TEXT_MENU, "fr") == -1, "no room");
    Test_Check(inst_text_path(path, 22, INST_TEXT_MENU, "fr") == -1, "one short");
    Test_Check(inst_text_path(path, 23, INST_TEXT_MENU, "fr") == 0, "exact room");
    Test_Check(inst_text_page_path(path, 8, 0) == -1, "no room for a page");
    Test_Check(!inst_text_facts(NULL) && !inst_text_facts("") && !inst_text_facts("us-rev"),
               "unknown carts");

    /* One message row of one language, at ROM 0x1100, with address 0x80000400 standing for ROM
     * 0x1000. */
    enum { ROM = 0x3000 };
    uint8_t *rom = calloc(1, ROM);
    Test_Check(rom != NULL, "memory for a ROM");
    InstTextFacts facts = {.cart = "us", .messages = 0x1100, .message_rows = 1, .languages = 1};
    Test_Check(inst_text_messages_read(rom, ROM, &facts, 0, &table) == -1, "a null pointer");
    Test_Check(inst_text_messages_read(rom, 0x1000, &facts, 0, &table) == -1, "no boot segment");
    Test_Check(inst_text_messages_read(rom, ROM, &facts, 1, &table) == -1, "no such column");
    Test_Check(inst_text_messages_read(rom, ROM, NULL, 0, &table) == -1, "no facts");
    be32_put(rom + 0x1100, 0x80000600u);
    memcpy(rom + 0x1200, "a\"\\\x01\xe9", 6);
    Test_Check(!inst_text_messages_read(rom, ROM, &facts, 0, &table), "one string");
    Test_Check(!inst_text_json(&table, "en", &json, &size) &&
                   strstr(json, "\"a\\\"\\\\\\u0001\xc3\xa9\""),
               "quotes, controls and Latin 1 are escaped");
    free(json);
    inst_text_free(&table);
    Test_Check(inst_text_messages_read(rom, 0x1205, &facts, 0, &table) == -1, "a string cut off");
    for (size_t i = 0; i < 1100; ++i)
        be32_put(rom + 0x1200 + 4 * i, 0x80000500u);
    Test_Check(inst_text_messages_read(rom, ROM, &facts, 0, &table) == -1, "a list past the limit");
    Test_Check(inst_text_messages_read(rom, 0x1208, &facts, 0, &table) == -1, "a list with no end");
    facts.messages = SIZE_MAX;
    Test_Check(inst_text_messages_read(rom, ROM, &facts, 0, &table) == -1, "a table past the ROM");
    free(rom);
}

/* ---- prompt marks ---- */

static int mark_of(const char *text, MarkRow *row) {
    const size_t length = strlen(text);
    char *copy = malloc(length + 1);
    Test_Check(copy != NULL, "memory for a string");
    memcpy(copy, text, length + 1);
    const int found = find_string_mark(copy, row);
    free(copy);
    if (found)
        Test_Check(row->glyph && row->start >= 0 && row->start <= row->end &&
                       (size_t)row->end <= length && row->word_from >= 0 &&
                       row->word_from <= row->word_to && (size_t)row->word_to <= length,
                   "a mark lies inside its string");
    return found;
}

static void mark_edges(void) {
    static const char *const none[] = {"",         "'", "''",    "'A",       "A'",        "'START",
                                       "'STARTX'", "A", "BUTTO", "BUTTONS",  "XA BUTTON", "[A]",
                                       "[A",       " ", "- - -", "a button", "\x01\xff"};
    MarkRow row;
    for (size_t i = 0; i < sizeof none / sizeof *none; ++i)
        Test_Check(!mark_of(none[i], &row), "no mark");
    Test_Check(mark_of("=", &row) && row.start == 0 && row.end == 1, "a lone connector");
    Test_Check(mark_of(" =", &row) && row.start == 0 && row.end == 2, "a trailing connector");
    Test_Check(mark_of("= ", &row) && row.start == 0 && row.end == 2, "a leading connector");
    Test_Check(mark_of("'A'", &row) && row.start == 0 && row.end == 3, "a quoted name alone");
    Test_Check(mark_of("BUTTON A'", &row) && !strcmp(row.glyph, PROMPT_WORD_GLYPH),
               "an open quote is no name");
    Test_Check(mark_of("BUTTON", &row) && row.word_to == 6 && !strcmp(row.key_word, "KEY"),
               "the word alone");

    enum { LONG = 0x10000 };
    char *text = malloc(LONG + 1);
    Test_Check(text != NULL, "memory for a long string");
    memset(text, ' ', LONG);
    text[LONG] = 0;
    Test_Check(!mark_of(text, &row), "a long run of gaps");
    text[0] = 'A';
    memcpy(text + LONG - 6, "BUTTON", 6);
    Test_Check(mark_of(text, &row) && row.word_to == LONG, "a mark across a long string");
    memset(text, '\'', LONG);
    Test_Check(!mark_of(text, &row), "a long run of quotes");
    free(text);

    static const char *const pieces[] = {"'", "=", " ", "-",     "A",    "B",      "Z",    "L",
                                         "R", "X", "[", "START", "C-UP", "BUTTON", "TASTE"};
    uint32_t seed = 2463534242u;
    for (int round = 0; round < 5000; ++round) {
        char mixed[128] = "";
        const unsigned parts = next_random(&seed) % 12;
        size_t used = 0;
        for (unsigned i = 0; i < parts; ++i) {
            const char *piece = pieces[next_random(&seed) % (sizeof pieces / sizeof *pieces)];
            const size_t n = strlen(piece);
            memcpy(mixed + used, piece, n + 1); /* eleven pieces of six bytes at most */
            used += n;
        }
        (void)mark_of(mixed, &row);
    }

    MarkRow a = {.glyph = CONNECTOR_GLYPH}, b = a;
    Test_Check(row_equal(&a, &b), "equal without a word");
    b.key_word = "KEY";
    Test_Check(!row_equal(&a, &b) && !row_equal(&b, &a), "one word only");

    char long_cart[200];
    memset(long_cart, '-', sizeof long_cart - 1);
    long_cart[sizeof long_cart - 1] = 0;
    MarkRow rows[2] = {a, b};
    CartMarks carts[3] = {{long_cart, {rows, 2, 2}}, {"eu-x", {rows, 2, 2}}, {"", {rows, 1, 1}}};
    FILE *out = tmpfile();
    Test_Check(out != NULL, "a scratch file");
    render_carts(out, carts, 3);
    Test_Check(!fseek(out, 0, SEEK_SET), "back to the start");
    char written[2048];
    written[fread(written, 1, sizeof written - 1, out)] = 0;
    Test_Check(!fclose(out), "the scratch file closes");
    Test_Check(strstr(written, "static const PromptMark k_marks_[] = {"), "an empty cart name");
    Test_Check(strstr(written, "{\"eu-x\", k_marks________"),
               "equal carts share one array of a safe name");
}

int main(void) {
    path_edges();
    language_files();
    archive_edges();
    text_edges();
    mark_edges();
    return 0;
}
