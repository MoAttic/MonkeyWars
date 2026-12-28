/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The text and menu page export over a synthetic archive and boot segment, and the ROM inbox over a
 * temporary user folder. */
#include "harness.h"

#include "packaging/native/inst_inbox.h"
#include "packaging/native/inst_text.h"

#include <errno.h>
#include <ftw.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* ---- text ---- */

enum { LANGUAGES = 2, PAGES = 2, ROM_BYTES = 0x1400, MESSAGES = 0x1100, PAIRS = 0x1300 };

static const char english[] = "Hello\0Caf\xe9 \"x\" \\ \x01\x7f\0\0\0";
static const char french[] = "Salut\0\0";

/* The archive: header, language index, strings, page directory, page data. */
static Bytes archive_of(void) {
    Bytes out = {0};
    add_zeros(&out, 84);
    const size_t index = out.size;
    add32(&out, 0);
    add32(&out, 2);
    add32(&out, sizeof english - 1);
    add32(&out, 1);
    const size_t strings = out.size;
    add(&out, english, sizeof english - 1);
    add(&out, french, sizeof french - 1);
    const size_t strings_end = out.size;
    const size_t directory = out.size;
    for (unsigned i = 0; i < PAGES; ++i) {
        add32(&out, 4 * i);
        add32(&out, 4);
        add32(&out, 0);
    }
    const size_t data = out.size;
    add32(&out, 0x01020304u);
    add32(&out, 0x05060708u);
    const size_t blocks[4][2] = {{index, (size_t)8 * LANGUAGES},
                                 {strings, strings_end - strings},
                                 {directory, (size_t)12 * PAGES},
                                 {data, 8}};
    for (size_t i = 0; i < 4; ++i) {
        set32(out.data + 4 * (8 + 2 * i), (uint32_t)blocks[i][0]);
        set32(out.data + 4 * (9 + 2 * i), (uint32_t)blocks[i][1]);
    }
    return out;
}

static uint32_t resident(size_t at) {
    return 0x80000400u + (uint32_t)(at - 0x1000);
}

/* A boot segment with three message rows in two languages, the middle one a list, and two pairs. */
static uint8_t *rom_of(void) {
    uint8_t *rom = calloc(ROM_BYTES, 1);
    CHECK(rom);
    memcpy(rom + 0x1200, "one", 4);
    memcpy(rom + 0x1210, "two", 4);
    memcpy(rom + 0x1220, "three", 6);
    set32(rom + 0x1240, resident(0x1210));
    set32(rom + 0x1244, resident(0x1220));
    const size_t rows[3] = {0x1200, 0x1240, 0x1220};
    for (size_t i = 0; i < 6; ++i)
        set32(rom + MESSAGES + 4 * i, resident(rows[i / 2]));
    static const uint8_t pairs[] = {'A', 1, 'B', 2};
    memcpy(rom + PAIRS, pairs, sizeof pairs);
    return rom;
}

static int text_write(const char *path, const uint8_t *bytes, size_t size) {
    CHECK(!strncmp(path, "stage/", 6));
    fold_text(path);
    fold_number(size);
    fold(bytes, size);
    return 0;
}

static void fold_table(const InstTextTable *table) {
    fold_number(table->row_count);
    for (size_t i = 0; i < table->row_count; ++i) {
        fold_number(table->rows[i].first);
        fold_number(table->rows[i].count);
        fold_number(table->rows[i].list);
    }
    for (size_t i = 0; i < table->string_count; ++i) {
        fold_number(table->strings[i].at);
        fold(table->strings[i].bytes, table->strings[i].size);
    }
}

static void text_tests(void) {
    Bytes archive = archive_of();
    uint8_t *rom = rom_of();
    const InstTextFacts facts = {"eu", MESSAGES, 3, 2, PAIRS, 2};
    size_t count = 0;
    CHECK(!inst_text_menu_languages(archive.data, archive.size, &count) && count == LANGUAGES);
    CHECK(!inst_text_page_count(archive.data, archive.size, &count) && count == PAGES);
    InstTextTable table;
    char *json = nullptr;
    size_t size = 0;
    scribble_stack();
    CHECK(!inst_text_menu_read(archive.data, archive.size, 0, &table) && table.row_count == 2);
    CHECK(!inst_text_json(&table, "en", &json, &size));
    CHECK(!strcmp(json, "{\"language\":\"en\",\"strings\":[\n\"Hello\",\n"
                        "\"Caf\xc3\xa9 \\\"x\\\" \\\\ \\u0001\\u007f\"\n]}\n"));
    fold(json, size);
    free(json);
    CHECK(inst_text_json(&table, "../en", &json, &size) == -1 && errno == EINVAL);
    inst_text_free(&table);
    CHECK(inst_text_json(&table, "en", &json, &size) == -1);
    CHECK(inst_text_menu_read(archive.data, archive.size, LANGUAGES, &table) == -1);

    CHECK(!inst_text_messages_read(rom, ROM_BYTES, &facts, 1, &table));
    CHECK(table.row_count == 3 && table.string_count == 4 && table.rows[1].list &&
          table.rows[1].count == 2);
    fold_table(&table);
    CHECK(!inst_text_json(&table, "fr", &json, &size));
    CHECK(strstr(json, "[\"two\",\"three\"]"));
    fold(json, size);
    free(json);
    inst_text_free(&table);
    CHECK(inst_text_messages_read(rom, ROM_BYTES, &facts, 2, &table) == -1 && errno == EILSEQ);
    for (size_t n = 0; n <= 0x1248; n += n < 0x10f0 ? 0x10f0 : 1) {
        uint8_t *cut = exact_copy(rom, n);
        const int rc = inst_text_messages_read(cut, n, &facts, 0, &table);
        CHECK(n >= 0x1226 || rc == -1);
        fold_number((uint64_t)rc);
        if (!rc) {
            fold_table(&table);
            inst_text_free(&table);
        }
        free(cut);
    }
    set32(rom + MESSAGES, 0x80000000u);
    CHECK(inst_text_messages_read(rom, ROM_BYTES, &facts, 0, &table) == -1 && errno == EILSEQ);
    set32(rom + MESSAGES, resident(0x1200));

    CHECK(
        !inst_text_export("stage", &facts, rom, ROM_BYTES, archive.data, archive.size, text_write));
    CHECK(inst_text_export(nullptr, &facts, rom, ROM_BYTES, archive.data, archive.size,
                           text_write) == -1 &&
          errno == EINVAL);

    const size_t strings_end = 84 + 8 * LANGUAGES + sizeof english - 1 + sizeof french - 1;
    for (size_t n = 0; n < archive.size; ++n) {
        uint8_t *cut = exact_copy(archive.data, n);
        const int rc = inst_text_menu_read(cut, n, 0, &table);
        CHECK(n >= strings_end || rc == -1);
        if (!rc)
            inst_text_free(&table);
        InstMenuPage page;
        CHECK(inst_text_page(cut, n, 1, &page) == -1);
        free(cut);
    }
    for (size_t at = 0; at < archive.size; ++at) {
        uint8_t *bad = exact_copy(archive.data, archive.size);
        bad[at] = (uint8_t)(0xFFu - bad[at]);
        for (size_t l = 0; l < LANGUAGES; ++l) {
            const int rc = inst_text_menu_read(bad, archive.size, l, &table);
            fold_number((uint64_t)rc);
            if (!rc) {
                fold_table(&table);
                inst_text_free(&table);
            }
        }
        InstMenuPage page;
        if (!inst_text_page(bad, archive.size, 1, &page)) {
            CHECK(page.at <= archive.size && page.size <= archive.size - page.at);
            fold(bad + page.at, page.size);
        }
        free(bad);
    }

    static const char *const carts[] = {"us-rev1", "us", "eu", "eu-x", "de"};
    for (size_t i = 0; i < sizeof carts / sizeof *carts; ++i) {
        const InstTextFacts *found = inst_text_facts(carts[i]);
        CHECK(found && !strcmp(found->cart, carts[i]) &&
              found->message_rows == INST_TEXT_MESSAGE_ROWS);
        fold_number(found->messages);
    }
    CHECK(!inst_text_facts("jp") && !inst_text_facts(nullptr));
    char path[64];
    CHECK(!inst_text_path(path, sizeof path, INST_TEXT_MENU, "en") &&
          !strcmp(path, "data/text/menu_en.json"));
    CHECK(!inst_text_path(path, sizeof path, INST_TEXT_MESSAGES, "de") &&
          !strcmp(path, "data/text/messages_de.json"));
    CHECK(!inst_text_page_path(path, sizeof path, 4) && !strcmp(path, "data/ui/pages/04.bin"));
    CHECK(inst_text_path(path, 8, INST_TEXT_MENU, "en") == -1 &&
          inst_text_page_path(path, 8, 0) == -1);
    free(rom);
    bytes_free(&archive);
}

/* ---- the inbox ---- */

static char root[128], user[160];

static const char *under(const char *tail) {
    static char path[4][512];
    static unsigned next;
    char *out = path[next++ % 4];
    CHECK(snprintf(out, sizeof path[0], "%s/%s", root, tail) < (int)sizeof path[0]);
    return out;
}

static void write_file(const char *path, const void *bytes, size_t size) {
    FILE *file = fopen(path, "wb");
    CHECK(file && fwrite(bytes, 1, size, file) == size && !fclose(file));
}

static bool exists(const char *path) {
    struct stat st;
    return !lstat(path, &st);
}

static int remove_one(const char *path, const struct stat *st, int kind, struct FTW *walk) {
    (void)st;
    (void)kind;
    (void)walk;
    return remove(path);
}

static int no_leftovers(const char *path, const struct stat *st, int kind, struct FTW *walk) {
    (void)st;
    (void)kind;
    (void)walk;
    CHECK(!strstr(path, ".tmp."));
    return 0;
}

static bool fake_identify(const char *path, char *edition_id, size_t edition_cap,
                          char *edition_label, size_t label_cap, char *err, size_t err_cap,
                          void *ctx) {
    (void)ctx;
    const char *name = strrchr(path, '/');
    if (name && !strncmp(name + 1, "good", 4)) {
        CHECK(snprintf(edition_id, edition_cap, "syn") > 0);
        CHECK(snprintf(edition_label, label_cap, "Synthetic") > 0);
        return true;
    }
    CHECK(snprintf(err, err_cap, "not synthetic") > 0);
    return false;
}

typedef struct {
    int extract, verify;
} Outcome;

static int fake_extract(const char *src_path, const char *user_dir, InstImportProgressFn progress,
                        void *progress_ctx, char *out_pk3_path, size_t out_pk3_cap, char *err,
                        size_t err_cap, void *ctx) {
    const Outcome *outcome = ctx;
    CHECK(exists(src_path));
    if (outcome->extract) {
        CHECK(snprintf(err, err_cap, "synthetic extraction failure") > 0);
        return outcome->extract;
    }
    if (progress)
        progress(0.5f, "halfway", progress_ctx);
    CHECK(snprintf(out_pk3_path, out_pk3_cap, "%s/games/synthetic/syn.pk3", user_dir) <
          (int)out_pk3_cap);
    write_file(out_pk3_path, "PK", 2);
    return 0;
}

static int fake_verify(const char *pk3_path, char *edition_id, size_t edition_cap, char *err,
                       size_t err_cap, void *ctx) {
    const Outcome *outcome = ctx;
    CHECK(exists(pk3_path));
    if (outcome->verify) {
        CHECK(snprintf(err, err_cap, "synthetic verification failure") > 0);
        return -1;
    }
    CHECK(snprintf(edition_id, edition_cap, "syn-verified") > 0);
    return 0;
}

static bool fake_keeps(const char *user_dir, const char *edition_id, void *ctx) {
    (void)edition_id;
    (void)ctx;
    char pk3[INST_PATH];
    CHECK(snprintf(pk3, sizeof pk3, "%s/games/synthetic/syn.pk3", user_dir) < (int)sizeof pk3);
    return exists(pk3);
}

static void fold_progress(float fraction, const char *stage, void *ctx) {
    ++*(unsigned *)ctx;
    fold(&fraction, sizeof fraction);
    fold_text(stage);
}

static void fold_result(int rc, const InstInboxResult *result) {
    fold_number((uint64_t)rc);
    fold_number(result->candidates_found);
    fold_number(result->installed_count);
    fold_number(result->current_count);
    fold_number(result->cpak_installed_count);
    fold_number(result->rejected_count);
    fold_number(result->io_error);
    for (size_t i = 0; i < result->installed_count; ++i) {
        fold_text(result->installed[i].game_id);
        fold_text(result->installed[i].edition_id);
        fold_text(result->installed[i].edition_label);
    }
    for (size_t i = 0; i < result->rejected_count; ++i) {
        fold_text(result->rejected[i].filename);
        fold_text(result->rejected[i].reason);
    }
}

static void cpak_tests(void) {
    enum { RAW = 32768, DEX = 36928 };
    uint8_t *pak = calloc(DEX, 1);
    CHECK(pak);
    char err[256] = "";
    bool dex = true;
    write_file(under("raw.mpk"), pak, RAW);
    CHECK(inst_inbox_validate_cpak(under("raw.mpk"), &dex, err, sizeof err) && !dex);
    memcpy(pak, "123-456-STD", sizeof "123-456-STD");
    write_file(under("note.n64"), pak, DEX);
    CHECK(inst_inbox_validate_cpak(under("note.n64"), &dex, err, sizeof err) && dex);
    pak[0] = 'x';
    write_file(under("bad.dex"), pak, DEX);
    CHECK(!inst_inbox_validate_cpak(under("bad.dex"), &dex, err, sizeof err) && !dex);
    fold_text(err);
    static const size_t sizes[] = {0, RAW - 1, RAW + 1, DEX - 1, DEX + 1};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        uint8_t *big = calloc(DEX + 1, 1);
        CHECK(big);
        write_file(under("odd.pak"), big, sizes[i]);
        free(big);
        CHECK(!inst_inbox_validate_cpak(under("odd.pak"), &dex, err, sizeof err));
        fold_text(err);
    }
    CHECK(!mkfifo(under("pipe.mpk"), 0600));
    CHECK(!inst_inbox_validate_cpak(under("pipe.mpk"), &dex, err, sizeof err));
    CHECK(!inst_inbox_validate_cpak(under("missing.mpk"), &dex, err, sizeof err));
    CHECK(!inst_inbox_validate_cpak(root, &dex, err, sizeof err));
    CHECK(!inst_inbox_validate_cpak(nullptr, &dex, err, sizeof err));

    char saved[INST_PATH] = "";
    CHECK(!inst_inbox_import_cpak(user, under("note.n64"), saved, sizeof saved, err, sizeof err));
    CHECK(!strcmp(saved + strlen(user), "/saves/note.mpk") && exists(saved));
    CHECK(exists(under("note.n64")));
    CHECK(!inst_inbox_import_cpak(user, saved, nullptr, 0, err, sizeof err));
    CHECK(inst_inbox_import_cpak(user, under("pipe.mpk"), saved, sizeof saved, err, sizeof err) ==
          -1);
    CHECK(inst_inbox_import_cpak(user, under("bad.dex"), saved, sizeof saved, err, sizeof err) ==
          -1);
    CHECK(inst_inbox_import_cpak("", under("raw.mpk"), saved, sizeof saved, err, sizeof err) == -1);
    free(pak);
}

static void stage_tests(void) {
    char staged[INST_PATH] = "", again[INST_PATH] = "", err[256] = "";
    write_file(under("outside.z64"), "not a rom", 9);
    write_file(under("noext"), "junk", 4);
    CHECK(
        !inst_inbox_stage_rom(user, under("outside.z64"), staged, sizeof staged, err, sizeof err));
    CHECK(!strcmp(staged + strlen(user), "/roms/outside.z64") && exists(staged));
    CHECK(exists(under("outside.z64")));
    CHECK(!inst_inbox_stage_rom(user, staged, again, sizeof again, err, sizeof err));
    CHECK(!strcmp(staged, again));
    CHECK(!inst_inbox_stage_rom(user, under("noext"), staged, sizeof staged, err, sizeof err));
    CHECK(!strcmp(staged + strlen(user), "/roms/noext.rom"));
    CHECK(inst_inbox_stage_rom(user, under("missing.z64"), staged, sizeof staged, err,
                               sizeof err) == -1 &&
          !strncmp(err, "cannot open ", 12));
    CHECK(inst_inbox_stage_rom(nullptr, under("noext"), staged, sizeof staged, err, sizeof err) ==
          -1);
    CHECK(inst_inbox_stage_rom(user, "", staged, sizeof staged, err, sizeof err) == -1);
}

/* The real Rage Wars importer refuses junk, which is set aside and never deleted. */
static void refusal_tests(void) {
    const MoTechPackImporter real = inst_ragewars_importer(&inst_game);
    CHECK(!strcmp(real.game_id, inst_game.game_id) && real.identify && real.extract_pk3);
    InstInboxResult *result = malloc(sizeof *result);
    CHECK(result);
    unsigned ticks = 0;
    CHECK(!mkfifo(under("user/roms/trap.z64"), 0600));
    write_file(under("user/roms/bad.mpk"), "short", 5);
    scribble_stack();
    int rc = inst_inbox_process(user, nullptr, &real, 1, fold_progress, &ticks, result);
    fold_result(rc, result);
    CHECK(!rc && result->candidates_found == 3 && result->rejected_count == 3);
    CHECK(exists(under("user/roms/rejected/outside.z64")));
    CHECK(exists(under("user/roms/rejected/noext.rom")));
    CHECK(exists(under("user/roms/rejected/bad.mpk")));
    CHECK(!exists(under("user/roms/outside.z64")) && !inst_inbox_has_pending(user, nullptr, &real, 1));
    CHECK(exists(under("user/roms/trap.z64")));
    /* a second file of the same name does not replace the first */
    write_file(under("user/roms/bad.mpk"), "other", 5);
    CHECK(inst_inbox_has_pending(user, nullptr, &real, 1));
    rc = inst_inbox_process(user, nullptr, &real, 1, nullptr, nullptr, result);
    fold_result(rc, result);
    CHECK(!rc && exists(under("user/roms/rejected/bad.mpk.1")));

    CHECK(inst_inbox_process(user, nullptr, nullptr, 0, nullptr, nullptr, result) == -1 && result->io_error);
    CHECK(inst_inbox_process("", nullptr, &real, 1, nullptr, nullptr, nullptr) == -1);
    free(result);
}

static void install_tests(void) {
    Outcome outcome = {0};
    const MoTechPackImporter fake = {.game_id = "synthetic",
                                     .display_name = "Synthetic Game",
                                     .identify = fake_identify,
                                     .extract_pk3 = fake_extract,
                                     .verify_pk3 = fake_verify,
                                     .keeps_pack = fake_keeps,
                                     .version = "1.0.0",
                                     .ctx = &outcome};
    InstInboxResult *result = malloc(sizeof *result);
    CHECK(result);
    uint8_t *pak = calloc(32768, 1);
    CHECK(pak);
    write_file(under("user/roms/good.z64"), "synthetic", 9);
    write_file(under("user/roms/save.n64"), pak, 32768);

    outcome.extract = -1;
    int rc = inst_inbox_process(user, nullptr, &fake, 1, nullptr, nullptr, result);
    fold_result(rc, result);
    CHECK(rc == -1 && result->io_error && exists(under("user/roms/good.z64")));
    CHECK(!strcmp(result->error, "synthetic extraction failure"));

    outcome = (Outcome){.verify = 1};
    rc = inst_inbox_process(user, nullptr, &fake, 1, nullptr, nullptr, result);
    fold_result(rc, result);
    CHECK(rc == -1 && exists(under("user/roms/good.z64")));
    CHECK(!exists(under("user/games/synthetic/syn.pk3")));

    outcome = (Outcome){0};
    unsigned ticks = 0;
    write_file(under("user/roms/save.n64"), pak, 32768);
    scribble_stack();
    rc = inst_inbox_process(user, nullptr, &fake, 1, fold_progress, &ticks, result);
    fold_result(rc, result);
    CHECK(!rc && result->installed_count == 1 && result->cpak_installed_count == 1 && ticks == 4);
    CHECK(!strcmp(result->installed[0].edition_id, "syn-verified") && !strcmp(result->working, "syn"));
    CHECK(exists(under("user/roms/good.z64")) && !exists(under("user/roms/save.n64")));
    CHECK(exists(under("user/saves/save.mpk")) && exists(under("user/games/synthetic/syn.pk3")));
    free(pak);
    free(result);
}

static void inbox_tests(void) {
    const char *tmp = getenv("TMPDIR");
    CHECK(snprintf(root, sizeof root, "%s/rw-inbox-XXXXXX", tmp && tmp[0] ? tmp : "/tmp") <
          (int)sizeof root);
    CHECK(mkdtemp(root));
    CHECK(snprintf(user, sizeof user, "%s/user", root) < (int)sizeof user);
    const MoTechPackImporter real = inst_ragewars_importer(&inst_game);
    CHECK(!inst_inbox_has_pending(user, nullptr, &real, 1) &&
          !inst_inbox_has_pending(nullptr, nullptr, &real, 1));
    cpak_tests();
    stage_tests();
    refusal_tests();
    install_tests();
    CHECK(!nftw(root, no_leftovers, 8, FTW_PHYS));
    CHECK(!nftw(root, remove_one, 8, FTW_DEPTH | FTW_PHYS));
    CHECK(!exists(root));
}

void suite_text_inbox(void) {
    text_tests();
    inbox_tests();
}
