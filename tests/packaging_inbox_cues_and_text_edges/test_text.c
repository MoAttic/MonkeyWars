// SPDX-License-Identifier: GPL-3.0-or-later
/* The text export of inst_text.h against empty, cut, overlong and hostile archives and message
 * tables. */
#include <errno.h>

#include "packaging/native/inst_text.h"

#include "fixtures.h"

enum {
    ARCHIVE = 160,
    LANGUAGES_AT = 84,
    STRINGS_AT = 92,
    STRINGS = 16,
    PAGES_AT = 108,
    DATA_AT = 120,
    ROM = 0x8000,
    TABLE = 0x2000,
    ROWS = 2,
};

static void archive_make(uint8_t a[ARCHIVE]) {
    memset(a, 0, ARCHIVE);
    static const uint32_t header[][2] = {{32, LANGUAGES_AT}, {36, 8},        {40, STRINGS_AT},
                                         {44, STRINGS},      {48, PAGES_AT}, {52, 12},
                                         {56, DATA_AT},      {60, 8}};
    for (size_t i = 0; i < sizeof header / sizeof header[0]; ++i)
        put_be32(a + header[i][0], header[i][1]);
    put_be32(a + LANGUAGES_AT + 4, 3); /* three strings from 0 */
    memcpy(a + STRINGS_AT, "hi\0\"q\\\n\0\xe9\x7f\0", 12);
    put_be32(a + PAGES_AT + 4, 8);
}

/* Reads from a copy of exactly size bytes, so a sanitizer sees every overread. */
static int menu_read(const uint8_t *archive, size_t size, size_t language) {
    uint8_t *copy = malloc(size ? size : 1);
    CHECK(copy != nullptr);
    if (size)
        memcpy(copy, archive, size);
    InstTextTable table;
    const int rc = inst_text_menu_read(copy, size, language, &table);
    if (rc)
        CHECK(!table.rows && !table.strings && !table.row_count);
    inst_text_free(&table);
    free(copy);
    return rc;
}

static void menu_strings(void) {
    uint8_t a[ARCHIVE];
    archive_make(a);
    InstTextTable table;
    CHECK(inst_text_menu_read(a, ARCHIVE, 0, &table) == 0);
    CHECK(table.row_count == 3 && table.strings[0].size == 2);
    char *json = nullptr;
    size_t size = 0;
    CHECK(inst_text_json(&table, "en", &json, &size) == 0);
    static const char expected[] = "{\"language\":\"en\",\"strings\":[\n\"hi\","
                                   "\n\"\\\"q\\\\\\u000a\",\n\"\xc3\xa9\\u007f\"\n]}\n";
    CHECK(size == sizeof expected - 1 && !memcmp(json, expected, size));
    free(json);
    static const char *const bad[] = {nullptr, "",    "../en",       "en\"",
                                      "en-",   "-en", "toolongcode", "e n"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        CHECK(inst_text_json(&table, bad[i], &json, &size) == -1 && errno == EINVAL);
    inst_text_free(&table);
    CHECK(inst_text_json(&table, "en", &json, &size) == -1 && errno == EINVAL);
    CHECK(inst_text_json(nullptr, "en", &json, &size) == -1);
    inst_text_free(&table);
    inst_text_free(nullptr);

    CHECK(menu_read(a, ARCHIVE, 1) == -1 && errno == EILSEQ);
    CHECK(menu_read(a, ARCHIVE, SIZE_MAX) == -1);
    for (size_t n = 0; n < STRINGS_AT + STRINGS; ++n)
        CHECK(menu_read(a, n, 0) == -1);
    CHECK(inst_text_menu_read(nullptr, ARCHIVE, 0, &table) == -1);
}

static void damaged_archive(void) {
    uint8_t a[ARCHIVE];
    static const struct {
        size_t at;
        uint32_t value;
    } damage[] = {
        {32, 83},         /* a block inside the header */
        {32, UINT32_MAX}, /* a block past the archive */
        {36, 0},          /* no language */
        {36, 7},          /* a cut language entry */
        {36, UINT32_MAX},
        {40, ARCHIVE + 1},
        {44, UINT32_MAX},
        {LANGUAGES_AT, STRINGS}, /* the language starts at the end */
        {LANGUAGES_AT + 4, 0},   /* no string */
        {LANGUAGES_AT + 4, UINT32_MAX},
        {LANGUAGES_AT + 4, 2}, /* more than padding follows the counted strings */
        {LANGUAGES_AT + 4, 9}, /* the padding gives eight strings, the block ends before nine */
    };
    for (size_t i = 0; i < sizeof damage / sizeof damage[0]; ++i) {
        archive_make(a);
        put_be32(a + damage[i].at, damage[i].value);
        CHECK(menu_read(a, ARCHIVE, 0) == -1);
    }
    archive_make(a);
    memset(a + STRINGS_AT, 'x', STRINGS); /* no NUL before the end */
    CHECK(menu_read(a, ARCHIVE, 0) == -1 && errno == EILSEQ);
}

static void pages(void) {
    uint8_t a[ARCHIVE];
    archive_make(a);
    size_t count = 0;
    InstMenuPage page = {0};
    CHECK(inst_text_page_count(a, ARCHIVE, &count) == 0 && count == 1);
    CHECK(inst_text_page(a, ARCHIVE, 0, &page) == 0 && page.at == DATA_AT && page.size == 8);
    CHECK(inst_text_page(a, ARCHIVE, 1, &page) == -1);
    CHECK(inst_text_page(a, ARCHIVE, SIZE_MAX, &page) == -1);
    static const uint32_t damage[][2] = {{PAGES_AT + 4, 0},
                                         {PAGES_AT + 4, 9},
                                         {PAGES_AT + 4, UINT32_MAX},
                                         {PAGES_AT, 9},
                                         {PAGES_AT, UINT32_MAX}};
    for (size_t i = 0; i < sizeof damage / sizeof damage[0]; ++i) {
        archive_make(a);
        put_be32(a + damage[i][0], damage[i][1]);
        CHECK(inst_text_page(a, ARCHIVE, 0, &page) == -1);
    }
    archive_make(a);
    put_be32(a + 52, 11);
    CHECK(inst_text_page_count(a, ARCHIVE, &count) == -1);
    put_be32(a + 52, 0);
    CHECK(inst_text_page_count(a, ARCHIVE, &count) == -1);
}

static uint32_t address(size_t at) {
    return 0x80000400u + (uint32_t)(at - 0x1000);
}

static const InstTextFacts k_facts = {"us", TABLE, ROWS, 1, 0x1800, 2};

/* Row 0 names one string, row 1 a list of entries strings. */
static void rom_make(uint8_t *rom, size_t entries) {
    memset(rom, 0, ROM);
    memcpy(rom + 0x1100, "one", 4);
    memcpy(rom + 0x1800, "AaBb", sizeof "AaBb");
    put_be32(rom + TABLE, address(0x1100));
    put_be32(rom + TABLE + 4, address(0x3000));
    for (size_t i = 0; i < entries; ++i)
        put_be32(rom + 0x3000 + 4 * i, address(0x1100));
}

static int messages(const uint8_t *rom, size_t size, const InstTextFacts *facts, size_t language) {
    uint8_t *copy = malloc(size ? size : 1);
    CHECK(copy != nullptr);
    if (size)
        memcpy(copy, rom, size);
    InstTextTable table;
    const int rc = inst_text_messages_read(copy, size, facts, language, &table);
    if (rc)
        CHECK(!table.rows && !table.strings && !table.row_count);
    inst_text_free(&table);
    free(copy);
    return rc;
}

static void message_table(void) {
    static uint8_t rom[ROM];
    rom_make(rom, 2);
    InstTextTable table;
    CHECK(inst_text_messages_read(rom, ROM, &k_facts, 0, &table) == 0);
    CHECK(table.row_count == 2 && !table.rows[0].list && table.rows[1].list);
    CHECK(table.rows[1].count == 2 && table.string_count == 3);
    inst_text_free(&table);

    rom_make(rom, 1024); /* the longest list */
    CHECK(messages(rom, ROM, &k_facts, 0) == 0);
    rom_make(rom, 1025);
    CHECK(messages(rom, ROM, &k_facts, 0) == -1 && errno == EILSEQ);

    rom_make(rom, 2);
    CHECK(messages(rom, ROM, &k_facts, 1) == -1);
    CHECK(messages(rom, 0, &k_facts, 0) == -1);
    CHECK(messages(rom, 0x1000, &k_facts, 0) == -1);
    CHECK(messages(rom, TABLE + 4, &k_facts, 0) == -1);
    CHECK(messages(rom, 0x3006, &k_facts, 0) == -1); /* the list is cut mid word */
    CHECK(messages(rom, ROM, nullptr, 0) == -1);
    InstTextFacts facts = k_facts;
    facts.message_rows = 0;
    CHECK(messages(rom, ROM, &facts, 0) == -1);
    facts = k_facts;
    facts.languages = 0;
    CHECK(messages(rom, ROM, &facts, 0) == -1);

    static const uint32_t outside[] = {0, 0x800003ffu, 0x80100400u, UINT32_MAX};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        rom_make(rom, 2);
        put_be32(rom + TABLE, outside[i]);
        CHECK(messages(rom, ROM, &k_facts, 0) == -1);
        if (outside[i]) { /* a zero ends a list */
            rom_make(rom, 2);
            put_be32(rom + 0x3004, outside[i]);
            CHECK(messages(rom, ROM, &k_facts, 0) == -1);
        }
    }
    rom_make(rom, 2);
    memset(rom + 0x7000, 'x', ROM - 0x7000);
    put_be32(rom + TABLE, address(0x7000)); /* a string the ROM never ends */
    CHECK(messages(rom, ROM, &k_facts, 0) == -1);
}

static void names(void) {
    char out[64];
    CHECK(inst_text_path(out, sizeof out, INST_TEXT_MENU, "en") == 0);
    CHECK(!strcmp(out, "data/text/menu_en.json"));
    CHECK(inst_text_path(out, 22, INST_TEXT_MENU, "en") == -1);
    CHECK(inst_text_page_path(out, sizeof out, 7) == 0 && !strcmp(out, "data/ui/pages/07.bin"));
    CHECK(inst_text_page_path(out, sizeof out, SIZE_MAX) == 0);
    CHECK(inst_text_page_path(out, 0, 0) == -1);
    CHECK(inst_text_facts("us") && inst_text_facts("de"));
    CHECK(!inst_text_facts(nullptr) && !inst_text_facts("") && !inst_text_facts("US"));
}

static int g_writes, g_fail_at;

static int capture(const char *path, const uint8_t *bytes, size_t size) {
    CHECK(!strncmp(path, "stage/data/", 11) && !strstr(path, "..") && (bytes || !size));
    if (++g_writes == g_fail_at) {
        errno = ENOSPC;
        return -1;
    }
    return 0;
}

static void export_all(void) {
    static uint8_t rom[ROM];
    uint8_t a[ARCHIVE];
    archive_make(a);
    rom_make(rom, 2);
    g_writes = g_fail_at = 0;
    CHECK(inst_text_export("stage", &k_facts, rom, ROM, a, ARCHIVE, capture) == 0);
    CHECK(g_writes == 4); /* menu, messages, HUD pairs, one page */
    for (int fail = 1; fail <= 4; ++fail) {
        g_writes = 0;
        g_fail_at = fail;
        CHECK(inst_text_export("stage", &k_facts, rom, ROM, a, ARCHIVE, capture) == -1);
        CHECK(g_writes == fail);
    }
    g_writes = g_fail_at = 0;
    InstTextFacts facts = k_facts;
    facts.hud_pair_count = ROM;
    CHECK(inst_text_export("stage", &facts, rom, ROM, a, ARCHIVE, capture) == -1);
    facts = k_facts;
    facts.hud_pairs = SIZE_MAX;
    CHECK(inst_text_export("stage", &facts, rom, ROM, a, ARCHIVE, capture) == -1);
    facts = k_facts;
    facts.cart = "zz"; /* a cart with no language code */
    CHECK(inst_text_export("stage", &facts, rom, ROM, a, ARCHIVE, capture) == -1);
    CHECK(inst_text_export(nullptr, &k_facts, rom, ROM, a, ARCHIVE, capture) == -1);
    CHECK(inst_text_export("stage", &k_facts, rom, ROM, a, 83, capture) == -1);
    char stage[5000];
    memset(stage, 'a', sizeof stage - 1);
    stage[sizeof stage - 1] = 0;
    g_writes = 0;
    CHECK(inst_text_export(stage, &k_facts, rom, ROM, a, ARCHIVE, capture) == -1);
    CHECK(g_writes == 0 && errno == ENAMETOOLONG);
}

int main(void) {
    menu_strings();
    damaged_archive();
    pages();
    message_table();
    names();
    export_all();
    puts("packaging edges text: PASS");
    return 0;
}
