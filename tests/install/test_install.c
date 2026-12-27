/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Installer module: byte order, identity, MANIFEST, user tree, extraction and the startup check, on
 * the generated fixtures (tests/install/make_fixtures.c) and the fixture dump rows of the test variant.
 */
#include "../test_check.h"
#include "../test_text.h"
#include "qcommon/com_sha256.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_cart_plan.h"
#include "packaging/native/inst_icon.h"
#include "packaging/native/inst_shimmy.h"
#include "shimmy/desktop.h"
#include "shimmy/uninstall.h"
#include "packaging/native/inst_sha1.h"
#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_version.h"
#include "packaging/native/inst_title.h"
#include "packaging/native/inst_zip.h"
#include <dirent.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
static const char *fixtures, *work;

static char *path(const char *dir, const char *name) {
    static char buf[8][INST_PATH];
    static int slot;
    char *out = buf[slot++ % 8];
    size_t a = strlen(dir), b = strlen(name);
    Test_Check(a + b + 2 <= INST_PATH, "test path fits");
    memmove(out, dir, a + 1); /* dir may be an earlier result */
    out[a] = 0x2f;            /* path separator over its NUL */
    memcpy(out + a + 1, name, b + 1);
    return out;
}

static uint8_t *slurp(const char *file, size_t *size) {
    FILE *f = fopen(file, "rb");
    Test_Check(f != NULL, file);
    Test_Check(!fseek(f, 0, SEEK_END), "fixture seek");
    const long end = ftell(f);
    if (end < 0 || fseek(f, 0, SEEK_SET))
        abort();
    *size = (size_t)end;
    uint8_t *bytes = calloc(*size + 1, 1); /* one spare zero byte NUL-terminates for text checks */
    if (!bytes || fread(bytes, 1, *size, f) != *size)
        abort();
    Test_Check(!fclose(f), "fixture close");
    return bytes;
}

static void spit(const char *file, const char *text) {
    FILE *f = fopen(file, "wb");
    Test_Check(f && fputs(text, f) >= 0 && !fclose(f), file);
}

static InstRomClass load(const char *kind, InstRom *rom) {
    char name[64];
    Test_Text(name, sizeof name, "%s.z64", kind);
    return inst_rom_load(rom, &inst_game, path(fixtures, name));
}

static void byte_order(void) {
    InstRom good, v64, n64;
    Test_Check(load("good", &good) == INST_ROM_SUPPORTED, "z64 fixture is supported");
    Test_Check(load("v64", &v64) == INST_ROM_SUPPORTED, "v64 fixture is supported");
    Test_Check(load("n64", &n64) == INST_ROM_SUPPORTED, "n64 fixture is supported");
    Test_Check(good.order == INST_ORDER_Z64 && v64.order == INST_ORDER_V64 &&
                   n64.order == INST_ORDER_N64,
               "byte orders detected");
    Test_Check(good.size == v64.size && !memcmp(good.bytes, v64.bytes, good.size) &&
                   !memcmp(good.bytes, n64.bytes, good.size),
               "normalised images are identical");
    Test_Check(!strcmp(good.sha256, v64.sha256) && !strcmp(good.sha256, n64.sha256) &&
                   !strcmp(good.dump->id, "fake-good"),
               "one hash for every order");
    uint8_t odd[0x41] = {0x37, 0x80, 0x40, 0x12};
    InstOrder order;
    Test_Check(inst_normalise(odd, sizeof odd, &order) == -2, "odd v64 size refused");
    uint8_t three[0x42] = {0x40, 0x12, 0x37, 0x80};
    Test_Check(inst_normalise(three, sizeof three, &order) == -2, "n64 size not a word multiple");
    inst_rom_free(&good);
    inst_rom_free(&v64);
    inst_rom_free(&n64);
}

static void zipped(void) {
    InstRom good, zip, stored;
    Test_Check(load("good", &good) == INST_ROM_SUPPORTED, "good fixture");
    Test_Check(load("zip", &zip) == INST_ROM_SUPPORTED, "a deflated zip holding one ROM is supported");
    Test_Check(load("zipstored", &stored) == INST_ROM_SUPPORTED, "a stored zip holding one ROM is supported");
    Test_Check(zip.size == good.size && !memcmp(zip.bytes, good.bytes, good.size) &&
                   !memcmp(stored.bytes, good.bytes, good.size) && !strcmp(zip.sha256, good.sha256) &&
                   !strcmp(zip.dump->id, "fake-good"),
               "the unzipped image is the ROM");
    inst_rom_free(&good);
    inst_rom_free(&zip);
    inst_rom_free(&stored);
}

#if defined(__linux__)
static int high_inode(int fd, struct stat *st) {
    if (fstat(fd, st))
        return -1;
    st->st_ino = UINT64_C(0x100000001);
    return 0;
}

static int high_size(int fd, struct stat *st) {
    if (high_inode(fd, st))
        return -1;
    st->st_size = INT64_C(4294967297);
    return 0;
}

static void large_file_metadata(void) {
    _Static_assert(sizeof(((struct stat *)0)->st_ino) >= 8, "needs 64-bit inode numbers");
    _Static_assert(sizeof(((struct stat *)0)->st_size) >= 8, "needs 64-bit file sizes");
    InstRom rom;
    const char *good = path(fixtures, "good.z64");
    Test_Check(inst_rom_test_load(&rom, &inst_game, good, high_inode) == INST_ROM_SUPPORTED,
               "a valid ROM with an inode greater than 32 bits is accepted");
    inst_rom_free(&rom);
    Test_Check(inst_rom_test_load(&rom, &inst_game, good, high_size) == INST_ROM_TOO_LARGE &&
                   strstr(rom.message, "4294967297"),
               "a 64-bit size is rejected at its full size");
    inst_rom_free(&rom);

    const char *fifo = path(work, "rom-pipe");
    Test_Check(mkfifo(fifo, 0600) == 0, "create a FIFO without a writer");
    Test_Check(inst_rom_load(&rom, &inst_game, fifo) == INST_ROM_IO &&
                   strstr(rom.message, "--rom needs a regular file"),
               "refuse a FIFO without waiting for a writer");
    inst_rom_free(&rom);
    Test_Check(unlink(fifo) == 0, "remove FIFO fixture");
}
#endif

static void identity(void) {
    static const struct {
        const char *kind;
        InstRomClass expect;
        const char *text;
    } cases[] = {
        {"pal", INST_ROM_BAD_DUMP, "Unknown ROM pal.z64."},
        {"truncated", INST_ROM_BAD_DUMP, "does not match any known good dump"},
        {"other-game", INST_ROM_OTHER_GAME, "found 'SOME OTHER GAME'"},
        {"badzip", INST_ROM_ARCHIVE, "damaged zip archive"},
        {"zipmulti", INST_ROM_ARCHIVE, "holds 2 files"},
        {"zipempty", INST_ROM_ARCHIVE, "holds no files"},
        {"zipnested", INST_ROM_ARCHIVE, "holds another archive"},
        {"zipcrc", INST_ROM_ARCHIVE, "Could not unpack the ROM from the zip"},
        {"noise", INST_ROM_NOT_ROM, "not a Nintendo 64 ROM"},
        {"oversize", INST_ROM_TOO_LARGE, "too large"},
        {"missing", INST_ROM_IO, "Could not read"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        InstRom rom;
        InstRomClass got = load(cases[i].kind, &rom);
        if (got != cases[i].expect || !strstr(rom.message, cases[i].text))
            (void)fprintf(stderr, "%s: class %d message %s\n",cases[i].kind, (int)got, rom.message);
        Test_Check(got == cases[i].expect && strstr(rom.message, cases[i].text), cases[i].kind);
        inst_rom_free(&rom);
    }
    InstRom pal;
    load("pal", &pal);
    Test_Check(strstr(pal.message, "Europe") != NULL &&
                   strstr(pal.message, "does not match any known good dump") != NULL,
               "a named refusal retains the region and identification detail");
    inst_rom_free(&pal);
    /* a recognised dump the port does not run: an unsupported row with the fixture's hash */
    size_t size;
    uint8_t *bytes = slurp(path(fixtures, "good.z64"), &size);
    char sha[65], sha1[41];
    Com_SHA256(bytes, size, sha);
    inst_sha1(bytes, size, sha1);
    InstDump rows[2] = {{"us-rev1", "USA v1.1", "NRWE", 1, "0", "0", 8, true},
                        {"eu", "Europe", "NRWP", 0, sha, sha1, (uint32_t)size, false}};
    InstGame game = inst_game;
    game.dumps = rows;
    game.dump_count = 2;
    InstRom rom;
    Test_Check(inst_rom_identify(&rom, &game, bytes, size) == INST_ROM_UNSUPPORTED &&
                   strstr(rom.message, "supports only the USA v1.1 release"),
               "recognised but unsupported");
    inst_rom_free(&rom);
    rows[1].sha256 = "0";
    bytes = slurp(path(fixtures, "good.z64"), &size);
    Test_Check(inst_rom_identify(&rom, &game, bytes, size) == INST_ROM_BAD_DUMP,
               "catalogue SHA-1 still requires matching SHA-256");
    inst_rom_free(&rom);
}

static void sha1_known_answers(void) {
    char digest[41];
    inst_sha1("", 0, digest);
    Test_Check(strcmp(digest, "da39a3ee5e6b4b0d3255bfef95601890afd80709") == 0,
               "SHA-1 of empty input");
    inst_sha1("abc", 3, digest);
    Test_Check(strcmp(digest, "a9993e364706816aba3e25717850c26c9cd0d89d") == 0,
               "SHA-1 of abc");
}

/* SHA-256 fed in parts gives the digest of the joined bytes, whatever the cut: a pack member is checked this way without
 * sitting in memory whole. */
static void sha256_in_parts(void) {
    char digest[65];
    Com_SHA256("abc", 3, digest);
    Test_Check(strcmp(digest, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0,
               "SHA-256 of abc");
    uint8_t bytes[300];
    for (size_t i = 0; i < sizeof bytes; ++i)
        bytes[i] = (uint8_t)(i * 7 + 3);
    char whole[65];
    Com_SHA256(bytes, sizeof bytes, whole);
    const size_t cuts[] = {1, 55, 56, 63, 64, 65, 120, 128, 299};
    for (size_t c = 0; c < sizeof cuts / sizeof cuts[0]; ++c) {
        ComSHA256 state;
        Com_SHA256Begin(&state);
        Com_SHA256Update(&state, bytes, cuts[c]);
        Com_SHA256Update(&state, bytes + cuts[c], 0);
        Com_SHA256Update(&state, bytes + cuts[c], sizeof bytes - cuts[c]);
        Com_SHA256End(&state, digest);
        Test_Check(strcmp(digest, whole) == 0, "SHA-256 in two parts equals one pass");
    }
    ComSHA256 state;
    Com_SHA256Begin(&state);
    for (size_t i = 0; i < sizeof bytes; ++i)
        Com_SHA256Update(&state, bytes + i, 1);
    Com_SHA256End(&state, digest);
    Test_Check(strcmp(digest, whole) == 0, "SHA-256 a byte at a time equals one pass");
}

/* The .pk3 the game reads is gated by the same pack version at the start of its pack line. A pack holding only pack.json
 * stops at the version when it is old, and gets as far as the media check when it is current. */
static void old_pk3_refused(const InstGame *game) {
    static const struct {
        const char *line;
        InstAssetsStatus want;
        const char *what;
    } cases[] = {
        {"2026-12-23T00:00:00Z monkeywars 1.1.0", INST_ASSETS_OLDER, "a pk3 with no pack version is refused as older"},
        {"ragewars-us-rev1-pack-5 2026-12-23T00:00:00Z monkeywars 1.1.0", INST_ASSETS_OLDER,
         "a pack-5 pk3 is refused as older"},
        {"ragewars-us-rev1-pack-7 2026-12-23T00:00:00Z monkeywars 1.1.0", INST_ASSETS_DAMAGED,
         "a pack-7 pk3 passes the version and is checked for its media"},
    };
    static InstManifest manifest;
    char pk3[INST_PATH], text[1024], error[256];
    Test_Text(pk3, sizeof pk3, "%s", path(work, "version.pk3"));
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        manifest = (InstManifest){.format = INST_FORMAT};
        Test_Text(manifest.game, sizeof manifest.game, "%s", game->game);
        Test_Text(manifest.dump, sizeof manifest.dump, "%s", game->dumps->id);
        Test_Text(manifest.dump_sha256, sizeof manifest.dump_sha256, "%s", game->dumps->sha256);
        Test_Text(manifest.extracted, sizeof manifest.extracted, "%s", cases[i].line);
        const size_t length = inst_manifest_format(&manifest, text, sizeof text);
        InstZipWriter *writer = inst_zip_writer_create(pk3, error, sizeof error);
        Test_Check(length && writer && !inst_zip_writer_add(writer, INST_PACK_FILE, text, length) &&
                       !inst_zip_writer_finish(writer, error, sizeof error),
                   "write the version fixture");
        Test_Check(inst_assets_verify_pk3(game, pk3, NULL, error, sizeof error) == cases[i].want, cases[i].what);
        Test_Check(!remove(pk3), "drop the version fixture");
    }
}

/* A .pk3 with the given pack line and every file a playable pack must hold. */
static void media_pk3(const InstGame *game, const char *pk3, int format, const char *line) {
    static const char *const required[] = {
        "data/catalog.json", "data/audio/cues.json", "audio/music/0052.mid", "data/music/0052.json",
        "textures/ui/0000.png", "fonts/menu_font.png", "fonts/prompt_font.png", "fonts/hud_font.png",
        "data/ui/buttons/atlas.json", "data/ui_menu_font.bin", "data/ui_prompt_font.bin",
        "data/ui_hud_font_widths.bin", "textures/ui/focus_bar.png", "textures/ui/cursor.png",
        "textures/ui/cursor_hover.png", "textures/ui/logo.png", "textures/ui/rock.png",
        "textures/ui/rock_inset.png", "textures/ui/whoosh_00.png", "textures/world/index.txt",
        "levels/0000/level.json",
    };
    static InstManifest manifest;
    char text[1024], error[256];
    manifest = (InstManifest){.format = format};
    Test_Text(manifest.game, sizeof manifest.game, "%s", game->game);
    Test_Text(manifest.dump, sizeof manifest.dump, "%s", game->dumps->id);
    Test_Text(manifest.dump_sha256, sizeof manifest.dump_sha256, "%s", game->dumps->sha256);
    Test_Text(manifest.extracted, sizeof manifest.extracted, "%s", line);
    const size_t length = inst_manifest_format(&manifest, text, sizeof text);
    InstZipWriter *writer = inst_zip_writer_create(pk3, error, sizeof error);
    Test_Check(length && writer && !inst_zip_writer_add(writer, INST_PACK_FILE, text, length), "start a media pack");
    for (size_t i = 0; i < sizeof required / sizeof required[0]; ++i)
        Test_Check(!inst_zip_writer_add(writer, required[i], "x", 1), required[i]);
    Test_Check(!inst_zip_writer_finish(writer, error, sizeof error), error);
}

/* An older pack this build still reads plays on, a newer format is never extracted over and every other pack is
 * extracted again. RAGE_INSTALL_READS_SINCE stands for a later bump that keeps pack-5 readable. */
static void older_pack_fallback(const InstGame *real) {
    InstGame game = *real;
    game.dump_count = 1;
    char user[INST_PATH], pk3[INST_PATH], leaf[256];
    Test_Text(user, sizeof user, "%s", path(work, "fallback"));
    Test_Check(!inst_user_prepare_game(user, game.game_id), "fallback user tree");
    Test_Text(leaf, sizeof leaf, "games/%s/%s.pk3", game.game_id, game.dumps->id);
    Test_Text(pk3, sizeof pk3, "%s", path(user, leaf));
    InstAssets a;

    Test_Check(!inst_assets_pack_kept(&game, user, game.dumps->id), "no pack is not kept");
    media_pk3(&game, pk3, INST_FORMAT, "ragewars-us-rev1-pack-5 2026-12-23T00:00:00Z monkeywars 1.1.0");
    Test_Check(inst_assets_check(&a, &game, user, NULL) == INST_ASSETS_OLDER && !a.runnable,
               "a pack the readers refuse does not play");
    Test_Check(!inst_assets_pack_kept(&game, user, game.dumps->id), "an older pack is extracted again");
#ifdef _WIN32
    Test_Check(!_putenv_s("RAGE_INSTALL_READS_SINCE", "5"), "readers that take pack-5");
#else
    Test_Check(!setenv("RAGE_INSTALL_READS_SINCE", "5", 1), "readers that take pack-5");
#endif
    Test_Check(inst_assets_check(&a, &game, user, NULL) == INST_ASSETS_OLDER && a.runnable &&
                   !strcmp(a.cart, pk3) && a.dump == game.dumps,
               "an older pack the readers take plays");
    Test_Check(!inst_assets_pack_kept(&game, user, game.dumps->id), "a playable older pack is still extracted again");
    media_pk3(&game, pk3, INST_FORMAT, "ragewars-us-rev1-pack-4 2026-12-23T00:00:00Z monkeywars 1.1.0");
    Test_Check(inst_assets_check(&a, &game, user, NULL) == INST_ASSETS_OLDER && !a.runnable,
               "a pack before the floor does not play");
#ifdef _WIN32
    Test_Check(!_putenv_s("RAGE_INSTALL_READS_SINCE", ""), "restore the floor");
#else
    Test_Check(!unsetenv("RAGE_INSTALL_READS_SINCE"), "restore the floor");
#endif

    media_pk3(&game, pk3, INST_FORMAT, "ragewars-us-rev1-pack-6 2026-12-23T00:00:00Z monkeywars 1.1.0");
    Test_Check(inst_assets_check(&a, &game, user, NULL) == INST_ASSETS_OLDER && a.runnable,
               "a pack-6 pack, whose models lack the fills, plays on");
    media_pk3(&game, pk3, INST_FORMAT, "ragewars-us-rev1-pack-7 2026-12-23T00:00:00Z monkeywars 1.1.0");
    Test_Check(inst_assets_check(&a, &game, user, NULL) == INST_ASSETS_OK && !a.runnable, "the current pack is current");
    Test_Check(inst_assets_pack_kept(&game, user, game.dumps->id), "a current pack is kept");
    media_pk3(&game, pk3, INST_FORMAT + 1, "ragewars-us-rev1-pack-9 2026-12-23T00:00:00Z monkeywars 9.0.0");
    Test_Check(inst_assets_check(&a, &game, user, NULL) == INST_ASSETS_NEWER && !a.runnable, "a newer format");
    Test_Check(inst_assets_pack_kept(&game, user, game.dumps->id), "a newer format is never extracted over");
    Test_Check(!remove(pk3), "drop the fallback pack");
}

/* The pack line and the pack format gate a .pk3, on a game whose one dump carries the v1.1 recipe. */
static void pk3_versions(void) {
    InstRom rom;
    Test_Check(load("good", &rom) == INST_ROM_SUPPORTED, "fixture cart");
    InstDump dump = *rom.dump;
    dump.id = "us-rev1";
    InstGame game = inst_game;
    game.dumps = &dump;
    game.dump_count = 1;
    old_pk3_refused(&game);
    older_pack_fallback(&game);
    inst_rom_free(&rom);
}

#ifdef RAGE_INSTALL_TEST
/* The game reads its character selection rows and pak profile frame ids from the
 * original US v1.1 tables. The multilingual archive must carry each one exactly once. */
static void eu_x_baked_menu_ids(void) {
    static const struct {
        size_t offset;
        uint16_t page, before, after, kind;
    } widgets[] = {
#include "packaging/native/inst_eu_x_widgets.inc"
    };
    static const uint16_t characters[4][9] = {
        {146, 127, 198, 173, 175, 177, 196, 195, 194},
        {134, 126, 169, 148, 150, 152, 168, 167, 166},
        {141, 124, 199, 179, 181, 183, 185, 186, 187},
        {140, 125, 170, 156, 155, 154, 158, 159, 157},
    };
    for (unsigned player = 0; player < 4; player++) {
        for (unsigned word = 0; word < 9; word++) {
            unsigned found = 0;
            for (size_t i = 0; i < sizeof widgets / sizeof widgets[0]; i++)
                found += widgets[i].page == 7 && widgets[i].after == characters[player][word];
            char name[96];
            Test_Text(name, sizeof name, "character selection player %u word %u resolves once", player, word);
            Test_Check(found == 1, name);
        }
    }
    /* Every id the game looks up on each page, with the number of widgets that carry it
     * in the original US v1.1 archive. The multilingual map must reproduce each count. */
    static const struct {
        uint16_t page, id, count;
    } lookups[] = {
#include "eu_x_menu_lookups.inc"
    };
    for (size_t row = 0; row < sizeof lookups / sizeof lookups[0]; row++) {
        unsigned found = 0;
        for (size_t i = 0; i < sizeof widgets / sizeof widgets[0]; i++)
            found += widgets[i].page == lookups[row].page && widgets[i].after == lookups[row].id;
        char name[96];
        Test_Text(name, sizeof name, "page %u id %u resolves %u times", (unsigned)lookups[row].page,
                 (unsigned)lookups[row].id, (unsigned)lookups[row].count);
        Test_Check(found == lookups[row].count, name);
    }
    static const uint16_t frame[] = {674, 763};
    for (size_t id = 0; id < sizeof frame / sizeof frame[0]; id++) {
        unsigned found = 0;
        for (size_t i = 0; i < sizeof widgets / sizeof widgets[0]; i++)
            found += widgets[i].page == 19 && widgets[i].after == frame[id] && widgets[i].kind == 1;
        char name[96];
        Test_Text(name, sizeof name, "pak profile frame %u resolves once", (unsigned)frame[id]);
        Test_Check(found == 1, name);
    }
    /* Every repeated EU-X id on the pak profile page must map to the same US role across
     * all four player panels, and the idle panel root/hide/text roles must each appear four times. */
    bool p19_consistent = true;
    unsigned p19_root = 0, p19_hide = 0, p19_text = 0;
    for (size_t i = 0; i < sizeof widgets / sizeof widgets[0]; i++) {
        if (widgets[i].page != 19)
            continue;
        p19_root += widgets[i].before == 721 && widgets[i].after == 705 && widgets[i].kind == 1;
        p19_hide += widgets[i].before == 722 && widgets[i].after == 708 && widgets[i].kind == 1;
        p19_text += widgets[i].before == 723 && widgets[i].after == 709 && widgets[i].kind == 4;
        for (size_t j = i + 1; j < sizeof widgets / sizeof widgets[0]; j++) {
            if (widgets[j].page == 19 && widgets[j].before == widgets[i].before &&
                widgets[j].after != widgets[i].after)
                p19_consistent = false;
        }
    }
    Test_Check(p19_consistent, "pak profile page maps each EU-X id consistently across player panels");
    Test_Check(p19_root == 4 && p19_hide == 4 && p19_text == 4,
               "pak profile idle panel root, hide and text roles resolve for all four players");
    bool p4_keeps_language = true;
    for (size_t i = 0; i < sizeof widgets / sizeof widgets[0]; i++) {
        if (widgets[i].page == 4 && (widgets[i].before == 93 || widgets[i].before == 94))
            p4_keeps_language = false;
    }
    Test_Check(p4_keeps_language, "options page keeps original EU-X language row id 93 for native removal");
}
#endif

static void cart_plan(void) {
    const InstDump *us = inst_dump_by_id(&inst_game, "us");
    const InstDump *de = inst_dump_by_id(&inst_game, "de");
    const InstDump *eux = inst_dump_by_id(&inst_game, "eu-x");
    Test_Check(us && de && eux, "production catalogue rows");
    const char *const ids[] = {"us", "de", "eu", "eu-x", "us-rev1"};
    for (unsigned mask = 1; mask < 32; ++mask) {
        InstCartSelection set[5];
        size_t count = 0;
        for (size_t i = 0; i < sizeof ids / sizeof ids[0]; ++i)
            if (mask & (1u << i))
                set[count++] = (InstCartSelection){inst_dump_by_id(&inst_game, ids[i]), NULL};
        Test_Check(inst_cart_frag_tag_fix(set, count) == (mask != 1),
                   "any fix provider makes the Frag Tag setting editable");
    }
    /* All 31 sets: the base, the censored models and the language row follow the set alone. */
    static const char *const order[] = {"us-rev1", "us", "eu-x", "eu", "de"};
    for (unsigned mask = 1; mask < 32; ++mask) {
        InstCartSelection set[5];
        size_t count = 0;
        for (size_t i = 0; i < sizeof ids / sizeof ids[0]; ++i)
            if (mask & (1u << i))
                set[count++] = (InstCartSelection){inst_dump_by_id(&inst_game, ids[i]), NULL};
        const InstDump *first = NULL;
        for (size_t i = 0; i < sizeof order / sizeof order[0] && !first; ++i)
            for (size_t j = 0; j < count; ++j)
                if (!strcmp(set[j].dump->id, order[i]))
                    first = set[j].dump;
        Test_Check(first && inst_cart_base(set, count, NULL) == first && inst_cart_base(set, count, "") == first,
                   "with no choice the base is the first cart in the default order");
        Test_Check(inst_cart_base(set, count, "no-such-cart") == first,
                   "an unknown base choice falls back to the default");
        bool has_de = false;
        for (size_t j = 0; j < count; ++j) {
            has_de = has_de || !strcmp(set[j].dump->id, "de");
            Test_Check(inst_cart_base(set, count, set[j].dump->id) == set[j].dump,
                       "a base choice present in the set is the base");
        }
        for (size_t i = 0; i < sizeof order / sizeof order[0]; ++i) {
            bool present = false;
            for (size_t j = 0; j < count; ++j)
                present = present || !strcmp(set[j].dump->id, order[i]);
            Test_Check(present || inst_cart_base(set, count, order[i]) == first,
                       "a base choice outside the set falls back to the default");
        }
        Test_Check(inst_cart_censored_models(set, count) == has_de, "the censored models follow the de cart alone");
    }
    Test_Check(inst_cart_base(NULL, 0, "us") == NULL && !inst_cart_censored_models(NULL, 0),
               "an empty set has no base and no censored models");
    const InstCartSelection installed[] = {{us, NULL}, {de, NULL}};
    const InstCartSelection added[] = {{eux, "pal.rom"}, {eux, "duplicate.rom"}};
    const char *remove_us[] = {"us"};
    InstCartSelection target[8];
    InstCartPlan plan = {.target = target};
    char error[256];
    Test_Check(inst_cart_plan(&inst_game, installed, 2, added, 2, remove_us, 1, &plan,
                              error, sizeof error),
               "swap one cart while retaining the other");
    Test_Check(plan.count == 2 && plan.next_start == INST_CART_START_GAME &&
                   !plan.confirm_pack_removal &&
                   target[0].dump == eux && target[0].source == added[0].source &&
                   target[1].dump == de && !target[1].source,
               "deduplicate additions and retain the verified pack");

    const char *remove_all[] = {"us", "de"};
    Test_Check(inst_cart_plan(&inst_game, installed, 2, NULL, 0, remove_all, 2, &plan,
                              error, sizeof error) && plan.count == 0 &&
                   plan.confirm_pack_removal && plan.next_start == INST_CART_START_PICKER,
               "removing the last cart requires confirmation and routes startup to cartridge selection");
    Test_Check(inst_cart_plan(&inst_game, NULL, 0, NULL, 0, NULL, 0, &plan,
                              error, sizeof error) && plan.count == 0 &&
                   !plan.confirm_pack_removal && plan.next_start == INST_CART_START_PICKER,
               "a fresh start opens cartridge selection without a removal confirmation");

    const char *absent[] = {"eu"};
    Test_Check(!inst_cart_plan(&inst_game, installed, 2, added, 2, absent, 1, &plan,
                               error, sizeof error) && plan.count == 0 && strstr(error, "eu"),
               "a request to remove an absent cart fails before staging");
}

#if defined(__linux__) && !defined(__ANDROID__)
static void program_base(void) {
    char install[INST_PATH], base[INST_PATH];
    Test_Text(install, sizeof install, "%s", path(work, "Program Files/MonkeyWars"));
    Test_Check(!inst_program_base(base, sizeof base, install, false) && access(base, F_OK),
               "probing a program does not create its asset tree");
    Test_Check(!inst_program_base(base, sizeof base, install, true) &&
                   !strcmp(base, path(install, "base")), "setup creates the program base");
    Test_Check(access(path(base, "saves"), F_OK) && access(path(install, "config"), F_OK),
               "no user data in the program tree");
    Test_Check(inst_program_base(base, 3, install, true) != 0, "reject a truncated base path");
}

/* A rompack of the player stays byte for byte through a prepare of the user tree and Shimmy's silent Keep User Data
 * uninstall. The profile folders are in the work folder, so no real shortcut or user folder is touched. */
static void player_packs_kept(void) {
    static const char body[] = "the player's rompack";
    char home[INST_PATH], install[INST_PATH], user[INST_PATH], folder[INST_PATH], pack[INST_PATH];
    Test_Text(home, sizeof home, "%s", path(work, "uninstall-home"));
    Test_Text(install, sizeof install, "%s", path(work, "uninstall-program"));
    Test_Check(!mkdir(home, 0755) && !mkdir(install, 0755), "uninstall folders");
    spit(path(install, inst_game.game), "game binary"); /* Shimmy's uninstaller takes a folder holding the game */
    Test_Check(!setenv("HOME", home, 1) && !setenv("XDG_DATA_HOME", path(home, "share"), 1) &&
                   !setenv("XDG_STATE_HOME", path(home, "state"), 1),
               "profile folders in the work folder");
    Test_Check(!mkdir(path(home, "share"), 0755), "data home");
    Test_Text(user, sizeof user, "%s", path(path(home, "share"), "monkeywars"));
    Test_Check(!inst_user_prepare(user), "user tree");
    Test_Text(folder, sizeof folder, "%s", path(user, "packs/turok1"));
    Test_Check(!mkdir(folder, 0755), "pack folder");
    Test_Text(pack, sizeof pack, "%s", path(folder, "turok1.rompack"));
    spit(pack, body);
    Test_Check(!inst_user_prepare(user), "a second prepare");
    char *argv[] = {"monkeywars", "--uninstall", "--silent", "--keep-user-data", "--install-dir", install, NULL};
    Test_Check(shimmy_uninstall_main(inst_shimmy_game(), 6, argv) == 0, "Shimmy's uninstaller succeeds");
    Test_Check(access(install, F_OK), "uninstall removes the program folder");
    size_t size;
    uint8_t *kept = slurp(pack, &size);
    Test_Check(size == sizeof body - 1 && !memcmp(kept, body, size), "the rompack is byte for byte the same");
    free(kept);
}

/* The title image: a synthetic archive header, table record, palette and picture. */
static void title_image(void) {
    enum { SIZE = 0x300000, ARCHIVE = 0x200000, IMAGES = 0x10000 };
    uint8_t *rom = calloc(1, SIZE);
    Test_Check(rom != NULL, "memory");
    uint8_t *header = rom + ARCHIVE;
    header[3] = 0x54;                     /* word 0: the texture table */
    header[4 * 16 + 1] = (unsigned)IMAGES >> 16U; /* word 16: the image block */
    uint8_t *record = header + 0x54;
    record[9] = 8, record[11] = 20, record[13] = 16, record[15] = 2; /* 8 bit, 20x16, 2 colours */
    record[26] = 0x04;                    /* palette at 0x400 */
    uint8_t *block = rom + ARCHIVE + IMAGES;
    block[0x400] = 0xF8, block[0x401] = 0x01; /* red */
    block[0x402] = 0x07, block[0x403] = 0xC1; /* green */
    for (size_t i = 0; i < (size_t)20 * 16; ++i)
        block[i] = (uint8_t)(i % 2);
    int w = 0, h = 0;
    uint8_t *rgba = inst_title_decode(rom, SIZE, &w, &h);
    Test_Check(rgba && w == 20 && h == 16, "the title picture decodes with its size");
    Test_Check(rgba[0] == 255 && rgba[1] == 0 && rgba[2] == 0 && rgba[3] == 255, "index 0 is the first palette colour");
    Test_Check(rgba[4] == 0 && rgba[5] == 255 && rgba[6] == 0 && rgba[7] == 255, "index 1 is the second palette colour");
    free(rgba);
    record[9] = 16; /* a 16 bit texture is no title picture */
    Test_Check(!inst_title_decode(rom, SIZE, &w, &h), "a record that is not 8 bit colour indexed is refused");
    record[9] = 8;
    record[11] = 0, record[13] = 0;
    Test_Check(!inst_title_decode(rom, SIZE, &w, &h), "a picture of no size is refused");
    Test_Check(!inst_title_decode(rom, ARCHIVE + 8, &w, &h), "a ROM too short for the archive header is refused");
    memset(rom, 0, SIZE);
    Test_Check(!inst_title_decode(rom, SIZE, &w, &h), "a ROM with no archive is refused");
    free(rom);
}
#endif

static void manifest(void) {
    InstManifest m;
    const char *text = "{\n  \"format\": 2,\n  \"game\": \"monkeywars\",\n  \"dump\": {\"id\": \"us-rev1\", \"sha256\": "
                       "\"5dfbae59e4a3860b740ccbb28f33aad624315e30bfca6d60abd62d12a89e0089\"},\n"
                       "  \"source_order\": \"v64\",\n  \"extracted\": \"2026-10-20T13:05:00Z monkeywars 0.2.0 1b52dd3\",\n"
                       "  \"files\": [\n    {\"path\": \"rom.z64\", \"size\": 8388608, \"sha256\": "
                       "\"5dfbae59e4a3860b740ccbb28f33aad624315e30bfca6d60abd62d12a89e0089\"}\n  ]\n}\n";
    Test_Check(!inst_manifest_parse(text, &m) && m.format == INST_FORMAT && m.file_count == 1 &&
                   m.files[0].size == 8388608 && !strcmp(m.source_order, "v64") &&
                   !strcmp(m.extracted, "2026-10-20T13:05:00Z monkeywars 0.2.0 1b52dd3"),
               "design example parses");
    char out[2048];
    Test_Check(inst_manifest_format(&m, out, sizeof out) && !strcmp(out, text), "round trip");
    Test_Check(!inst_manifest_parse("{\"format\": 99, \"anything\": at all}", &m) && m.format == 99,
               "newer format is reported, not parsed");
    Test_Check(!inst_manifest_parse("{\"format\": 1, \"anything\": at all}", &m) && m.format == 1 &&!m.file_count,
               "other format is reported, not parsed");
    static const char *const bad[] = {
        "",
        "game monkeywars\n",
        "{\"format\": 2, \"game\": \"monkeywars\"}",
        "{\"format\": 2, \"game\": \"monkeywars\", \"dump\": {\"id\": \"x\"}}",
        "{\"format\": 2, \"mystery\": 1}",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
        Test_Check(inst_manifest_parse(bad[i], &m) == -1, "malformed pack.json refused");
    Test_Check(inst_safe_path("archives/a.z64") && !inst_safe_path("a/../b") &&
                   !inst_safe_path("a//b") && !inst_safe_path("./a") && !inst_safe_path("a/") &&
                   !inst_safe_path("a\\b"),
               "path rules");
}

static void user_tree(void) {
    char out[INST_PATH];
    char prog[INST_PATH];
    Test_Text(prog, sizeof prog, "%s", path(work, "prog"));
    mkdir(prog, 0755);
    Test_Check(!inst_user_dir(out, sizeof out, "/x/y/", "/pref/") && !strcmp(out, "/x/y"), "--user-dir wins");
    Test_Check(!inst_user_dir(out, sizeof out, "C:\\Users\\mo\\AppData\\Roaming\\monkeywars\\", "/pref/") &&
                   !strcmp(out, "C:\\Users\\mo\\AppData\\Roaming\\monkeywars"),
               "--user-dir trims trailing Windows backslash");
    Test_Check(!inst_user_dir(out, sizeof out, "C:\\Users\\mo\\AppData\\Roaming\\monkeywars\"", "/pref/") &&
                   !strcmp(out, "C:\\Users\\mo\\AppData\\Roaming\\monkeywars"),
               "--user-dir strips stray trailing quote from legacy Windows shortcut");
    Test_Check(!inst_user_dir(out, sizeof out, "C:\\", "/pref/") && !strcmp(out, "C:\\"),
               "--user-dir keeps Windows drive root");
    Test_Check(!inst_user_dir(out, sizeof out, "\\\\server\\share\\monkeywars\\", "/pref/") &&
                   !strcmp(out, "\\\\server\\share\\monkeywars"),
               "--user-dir keeps UNC prefix and trims trailing backslash");
    Test_Check(!inst_user_dir(out, sizeof out, NULL, "C:\\Users\\mo\\AppData\\Local\\monkeywars\\") &&
                   !strcmp(out, "C:\\Users\\mo\\AppData\\Local\\monkeywars"),
               "the resolved folder trims trailing Windows backslash");
    Test_Check(inst_user_dir(out, sizeof out, NULL, NULL) == -1, "nothing to resolve");
    char err[512] = "";
    Test_Check(!inst_shimmy_user_dir("/x/y/", out, sizeof out, err, sizeof err) && !strcmp(out, "/x/y"),
               "inst_shimmy_user_dir takes --user-dir over the install mode");

    /* RECOMPLAUNCHER_DATA routes user data and crashes cleanly when --user-dir is omitted,
     * and --user-dir still takes precedence over RECOMPLAUNCHER_DATA. */
    {
        const char *prev_rl = getenv("RECOMPLAUNCHER_DATA");
        char saved_rl[INST_PATH] = "";
        if (prev_rl)
            Test_Text(saved_rl, sizeof saved_rl, "%s", prev_rl);
#ifdef _WIN32
        _putenv_s("RECOMPLAUNCHER_DATA", "C:\\Launcher\\MonkeyWars\\data\\");
#else
        setenv("RECOMPLAUNCHER_DATA", "/launcher/monkeywars/data/", 1);
#endif
        Test_Check(!inst_shimmy_user_dir(NULL, out, sizeof out, err, sizeof err) &&
#ifdef _WIN32
                       !strcmp(out, "C:\\Launcher\\MonkeyWars\\data"),
#else
                       !strcmp(out, "/launcher/monkeywars/data"),
#endif
                   "inst_shimmy_user_dir routes to RECOMPLAUNCHER_DATA when --user-dir is absent");
        Test_Check(!inst_shimmy_user_dir("/cli/override/", out, sizeof out, err, sizeof err) &&
                       !strcmp(out, "/cli/override"),
                   "--user-dir overrides RECOMPLAUNCHER_DATA");
        ShimmyPaths rl_paths;
        Test_Check(inst_shimmy_paths(NULL, &rl_paths, err, sizeof err) &&
#ifdef _WIN32
                       !strcmp(rl_paths.user_dir, "C:\\Launcher\\MonkeyWars\\data") &&
                       !strcmp(rl_paths.crash_dir, "C:\\Launcher\\MonkeyWars\\data/crashes"),
#else
                       !strcmp(rl_paths.user_dir, "/launcher/monkeywars/data") &&
                       !strcmp(rl_paths.crash_dir, "/launcher/monkeywars/data/crashes"),
#endif
                   "inst_shimmy_paths routes user_dir and crash_dir into RECOMPLAUNCHER_DATA");
        Test_Check(inst_shimmy_paths("/cli/override", &rl_paths, err, sizeof err) &&
                       !strcmp(rl_paths.user_dir, "/cli/override") &&
                       !strcmp(rl_paths.crash_dir, "/cli/override/crashes"),
                   "inst_shimmy_paths prefers --user-dir over RECOMPLAUNCHER_DATA");
#ifdef _WIN32
        _putenv_s("RECOMPLAUNCHER_DATA", prev_rl ? saved_rl : "");
#else
        if (prev_rl)
            setenv("RECOMPLAUNCHER_DATA", saved_rl, 1);
        else
            unsetenv("RECOMPLAUNCHER_DATA");
#endif
    }

    /* Shimmy's install modes for this game: Standard folders under OS profile, Portable keeps everything in user/. */
    const ShimmyPathEnv env = {
        .home = "/home/player",
        .xdg_data_home = "/data",
        .xdg_state_home = "/state",
        .local_app_data = "C:\\Users\\player\\AppData\\Local",
    };
    ShimmyPaths paths;
#ifdef _WIN32
    char exp_user[INST_PATH], exp_crash[INST_PATH];
    snprintf(exp_user, sizeof exp_user, "%s\\user", prog);
    snprintf(exp_crash, sizeof exp_crash, "%s\\user\\crashes", prog);
    Test_Check(shimmy_paths_resolve_with(inst_shimmy_game(), prog, &env, &paths, err, sizeof err) &&
                   paths.mode == SHIMMY_INSTALL_STANDARD &&
                   !strcmp(paths.user_dir, "C:\\Users\\player\\AppData\\Local\\monkeywars") &&
                   !strcmp(paths.crash_dir, "C:\\Users\\player\\AppData\\Local\\monkeywars\\crashes"),
               "Standard install keeps user data and crash reports under LOCALAPPDATA");
    spit(path(prog, "portable.txt"), "");
    Test_Check(shimmy_paths_resolve_with(inst_shimmy_game(), prog, &env, &paths, err, sizeof err) &&
                   paths.mode == SHIMMY_INSTALL_PORTABLE && !strcmp(paths.user_dir, exp_user) &&
                   !strcmp(paths.crash_dir, exp_crash),
               "portable.txt keeps user data and crash reports in <prog>\\user");
#else
    Test_Check(shimmy_paths_resolve_with(inst_shimmy_game(), prog, &env, &paths, err, sizeof err) &&
                   paths.mode == SHIMMY_INSTALL_STANDARD && !strcmp(paths.user_dir, "/data/monkeywars") &&
                   !strcmp(paths.crash_dir, "/data/monkeywars/crashes"),
               "Standard install keeps user data and crash reports in the XDG data folder");
    spit(path(prog, "portable.txt"), "");
    Test_Check(shimmy_paths_resolve_with(inst_shimmy_game(), prog, &env, &paths, err, sizeof err) &&
                   paths.mode == SHIMMY_INSTALL_PORTABLE && !strcmp(paths.user_dir, path(prog, "user")) &&
                   !strcmp(paths.crash_dir, path(prog, "user/crashes")),
               "portable.txt keeps user data and crash reports in <prog>/user");
#endif
    char user[INST_PATH];
    Test_Text(user, sizeof user, "%s", path(work, "deep/user/tree"));
    Test_Check(!inst_user_prepare(user) && !access(path(user, "saves"), F_OK) &&
                   !access(path(user, "config"), F_OK) && !access(path(user, "logs"), F_OK) &&
                   !access(path(user, "cache"), F_OK),
               "user tree created including cache");
    char logs[INST_PATH];
    Test_Text(logs, sizeof logs, "%s", path(user, "logs"));
    for (int i = 0; i < 8; i++) {
        inst_log_rotate(logs, "game", 5);
        spit(path(logs, "game.log"), "x");
    }
    Test_Check(!access(path(logs, "game.5.log"), F_OK) && access(path(logs, "game.6.log"), F_OK),
               "logs rotate and keep 5");
}

/* Retired legacy base/ layouts report older version until a fresh .pk3 is extracted. */
static void legacy(void) {
    char user[INST_PATH], dir[INST_PATH];
    Test_Text(user, sizeof user, "%s", path(work, "legacy"));
    Test_Check(!inst_user_prepare(user), "legacy user tree");
    InstRom rom;
    Test_Check(load("good", &rom) == INST_ROM_SUPPORTED, "good fixture");
    char err[512] = "";
    Test_Text(dir, sizeof dir, "%s", path(user, "base"));
    Test_Check(!mkdir(dir, 0755), "legacy base directory");
    InstAssets a;
    /* A legacy <user>/base/pack.json with no .pk3 reports older format. */
    const char *older = "{\"format\": 1, \"game\": \"monkeywars\"}\n";
    spit(path(dir, "pack.json"), older);
    Test_Check(inst_assets_check(&a, &inst_game, user, NULL) == INST_ASSETS_OLDER &&
                   strstr(a.message, "older"),
               "a retired base/pack.json asks for the ROM again");
    size_t size;
    uint8_t *kept = slurp(path(dir, "pack.json"), &size);
    Test_Check(!strcmp((char *)kept, older), "the older pack.json is untouched");
    free(kept);
    /* A text MANIFEST in place of pack.json is also detected as the earlier layout. */
    Test_Check(!remove(path(dir, "pack.json")), "remove pack.json");
    spit(path(dir, "MANIFEST"), "monkeywars-assets 1\ngame x\n");
    Test_Check(inst_assets_check(&a, &inst_game, user, NULL) == INST_ASSETS_OLDER &&
                   !access(path(dir, "MANIFEST"), F_OK) && access(path(dir, "pack.json"), F_OK),
               "a text MANIFEST asks for the ROM again and is not converted");
    /* An older assets/ tree is left alone once a current .pk3 exists. */
    Test_Check(!mkdir(path(user, "assets"), 0755), "an assets tree of an earlier build");
    spit(path(user, "assets/MANIFEST"), "monkeywars-assets 1\ngame x\n");
    Test_Check(!inst_assets_extract_pk3(&inst_game, user, &rom, NULL, NULL, NULL, NULL, 0, err, sizeof err), err);
    Test_Check(inst_assets_check(&a, &inst_game, user, NULL) == INST_ASSETS_OK && !a.repaired &&
                   !access(path(user, "assets/MANIFEST"), F_OK),
               "a fresh .pk3 extraction is current and leaves older assets/ alone");
    inst_rom_free(&rom);
}

static void assets(void) {
    char user[INST_PATH];
    Test_Text(user, sizeof user, "%s", path(work, "user"));
    Test_Check(!inst_user_prepare(user), "user tree");
    InstAssets a;
    Test_Check(inst_assets_check(&a, &inst_game, user, NULL) == INST_ASSETS_MISSING,
               "starts missing");
    InstRom rom;
    Test_Check(load("v64", &rom) == INST_ROM_SUPPORTED, "v64 fixture");
    char err[512] = "";
    InstProgress progress = {0};
    Test_Check(!inst_assets_extract_pk3(&inst_game, user, &rom, &progress, NULL, NULL, NULL, 0, err, sizeof err), err);
    Test_Check(atomic_load(&progress.done) == rom.size, "progress counts every byte");
    Test_Check(inst_assets_check(&a, &inst_game, user, NULL) == INST_ASSETS_OK && !a.repaired &&
                   !strcmp(a.dump->id, "fake-good") && strstr(a.cart, "/games/ragewars/fake-good.pk3"),
               "extracted .pk3 pack verifies");
    size_t size;
    uint8_t *pk3_bytes = slurp(a.cart, &size);
    Test_Check(pk3_bytes != NULL && size > 64, "pk3 written");
    const char *needle = "\"source_order\": \"v64\"";
    const size_t nlen = strlen(needle);
    bool found_order = false;
    for (size_t off = 0; pk3_bytes && off + nlen <= size; ++off) {
        if (!memcmp(pk3_bytes + off, needle, nlen)) {
            found_order = true;
            break;
        }
    }
    Test_Check(found_order, "source order recorded");
    free(pk3_bytes);
    /* damage: one flipped byte inside payload fails CRC verification, which a launch does not run */
    FILE *f = fopen(a.cart, "r+b");
    Test_Check(f && !fseek(f, 60, SEEK_SET), "open pk3");
    const int c = fgetc(f);
    Test_Check(c != EOF && !fseek(f, 60, SEEK_SET), "read the byte to damage");
    Test_Check(fputc((int)((unsigned)c ^ 1U), f) != EOF && !fclose(f), "damage pk3");
    Test_Check(inst_assets_check(&a, &inst_game, user, NULL) == INST_ASSETS_OK, "a launch reads no payload");
    Test_Check(inst_assets_verify_pk3(&inst_game, a.cart, NULL, err, sizeof err) == INST_ASSETS_DAMAGED,
               "damage found");
    /* predistributed: a valid .pk3 under <prog>/games/<game> serves a user tree with no packs */
    char prog[INST_PATH], empty_user[INST_PATH];
    Test_Text(prog, sizeof prog, "%s", path(work, "prog2"));
    Test_Text(empty_user, sizeof empty_user, "%s", path(work, "empty_user"));
    Test_Check(!inst_user_prepare(prog) && !inst_user_prepare(empty_user), "prog and empty user trees");
    Test_Check(!inst_assets_extract_pk3(&inst_game, prog, &rom, NULL, NULL, NULL, NULL, 0, err, sizeof err), err);
    Test_Check(inst_assets_check(&a, &inst_game, empty_user, prog) == INST_ASSETS_OK && a.predistributed,
               "predistributed .pk3 assets");
    /* re-extract repairs damaged pack and cleans stale temp files */
    Test_Check(!inst_assets_extract_pk3(&inst_game, user, &rom, NULL, NULL, NULL, NULL, 0, err, sizeof err), err);
    Test_Check(inst_assets_check(&a, &inst_game, user, NULL) == INST_ASSETS_OK,
               "re-extracted .pk3 pack verifies");
    /* only a supported dump extracts */
    InstRom pal;
    load("pal", &pal);
    Test_Check(inst_assets_extract_pk3(&inst_game, user, &pal, NULL, NULL, NULL, NULL, 0, err, sizeof err) == -1,
               "unsupported ROM is not extracted");
    inst_rom_free(&pal);
    inst_rom_free(&rom);
}

static void all_variants_all_byte_orders(void) {
    static const struct {
        const char *id;
        const char *label;
        const char *cart;
        int revision;
    } variants[] = {
        {"us-rev1", "USA v1.1", "NRWE", 1},
        {"us", "USA v1.0", "NRWE", 0},
        {"eu", "Europe", "NRWP", 0},
        {"eu-x", "Europe multi-language", "NRWX", 0},
        {"de", "Germany", "NRWD", 0},
    };
    enum { VARIANT_COUNT = 5, SYNTH_SIZE = 4096 };
    for (size_t i = 0; i < VARIANT_COUNT; ++i) {
        const InstDump *dump = inst_dump_by_id(&inst_game, variants[i].id);
        Test_Check(dump != NULL && dump->supported,
                   "manifest supports all five Rage Wars revisions");
        Test_Check(strcmp(dump->cart, variants[i].cart) == 0 &&
                       dump->revision == variants[i].revision && dump->size == 8388608u,
                   "manifest header code, revision, and size match each Rage Wars release");
    }

    uint8_t canonical[VARIANT_COUNT][SYNTH_SIZE];
    char sha256s[VARIANT_COUNT][65];
    char sha1s[VARIANT_COUNT][41];
    InstDump synth_dumps[VARIANT_COUNT];
    for (size_t i = 0; i < VARIANT_COUNT; ++i) {
        for (size_t b = 0; b < SYNTH_SIZE; ++b)
            canonical[i][b] = (uint8_t)((b * 37u + i * 53u + 11u) & 0xffu);
        canonical[i][0] = 0x80;
        canonical[i][1] = 0x37;
        canonical[i][2] = 0x12;
        canonical[i][3] = 0x40;
        memset(canonical[i] + 0x20, ' ', 20);
        memcpy(canonical[i] + 0x20, "TUROK: RAGE WARS", 16);
        memcpy(canonical[i] + 0x3B, variants[i].cart, 4);
        canonical[i][0x3F] = (uint8_t)variants[i].revision;
        Com_SHA256(canonical[i], SYNTH_SIZE, sha256s[i]);
        inst_sha1(canonical[i], SYNTH_SIZE, sha1s[i]);
        synth_dumps[i] = (InstDump){
            variants[i].id, variants[i].label, variants[i].cart, variants[i].revision,
            sha256s[i],     sha1s[i],          SYNTH_SIZE,       true,
        };
    }
    InstGame game = inst_game;
    game.dumps = synth_dumps;
    game.dump_count = VARIANT_COUNT;

    for (size_t i = 0; i < VARIANT_COUNT; ++i) {
        for (int ord = 0; ord < 3; ++ord) {
            uint8_t *buf = malloc(SYNTH_SIZE);
            Test_Check(buf != NULL, "allocate synthetic variant buffer");
            memcpy(buf, canonical[i], SYNTH_SIZE);
            if (ord == INST_ORDER_V64) {
                for (size_t k = 0; k < SYNTH_SIZE; k += 2) {
                    uint8_t t = buf[k];
                    buf[k] = buf[k + 1];
                    buf[k + 1] = t;
                }
            } else if (ord == INST_ORDER_N64) {
                for (size_t k = 0; k < SYNTH_SIZE; k += 4) {
                    uint8_t a = buf[k], b = buf[k + 1];
                    buf[k] = buf[k + 3];
                    buf[k + 1] = buf[k + 2];
                    buf[k + 2] = b;
                    buf[k + 3] = a;
                }
            }
            InstRom rom;
            Test_Check(inst_rom_identify(&rom, &game, buf, SYNTH_SIZE) == INST_ROM_SUPPORTED,
                       "variant detected and accepted in every byte order");
            Test_Check(rom.order == (InstOrder)ord, "byte order recorded accurately");
            Test_Check(rom.dump == &synth_dumps[i], "exact revision matched");
            Test_Check(strcmp(rom.sha256, sha256s[i]) == 0 &&
                           memcmp(rom.bytes, canonical[i], SYNTH_SIZE) == 0,
                       "normalized bytes and SHA-256 match canonical z64");
            inst_rom_free(&rom);
        }
    }

    /* Corrupt, truncated, non-Rage-Wars, archive, and undersized inputs across byte orders. */
    uint8_t *corrupt_v64 = malloc(SYNTH_SIZE);
    Test_Check(corrupt_v64 != NULL, "allocate corrupt v64 buffer");
    memcpy(corrupt_v64, canonical[3], SYNTH_SIZE);
    corrupt_v64[100] ^= 0x55U;
    for (size_t k = 0; k < SYNTH_SIZE; k += 2) {
        uint8_t t = corrupt_v64[k];
        corrupt_v64[k] = corrupt_v64[k + 1];
        corrupt_v64[k + 1] = t;
    }
    InstRom rom;
    Test_Check(inst_rom_identify(&rom, &game, corrupt_v64, SYNTH_SIZE) == INST_ROM_BAD_DUMP &&
                   strstr(rom.message, "Europe") && strstr(rom.message, "does not match any known good dump"),
               "corrupt v64 eu-x ROM rejected with clear message");
    inst_rom_free(&rom);

    uint8_t *trunc_n64 = malloc(256);
    Test_Check(trunc_n64 != NULL, "allocate truncated n64 buffer");
    memcpy(trunc_n64, canonical[4], 256);
    for (size_t k = 0; k < 256; k += 4) {
        uint8_t a = trunc_n64[k], b = trunc_n64[k + 1];
        trunc_n64[k] = trunc_n64[k + 3];
        trunc_n64[k + 1] = trunc_n64[k + 2];
        trunc_n64[k + 2] = b;
        trunc_n64[k + 3] = a;
    }
    Test_Check(inst_rom_identify(&rom, &game, trunc_n64, 256) == INST_ROM_BAD_DUMP &&
                   strstr(rom.message, "Germany") && strstr(rom.message, "truncated") &&
                   strstr(rom.message, "does not match any known good dump"),
               "truncated n64 German ROM reports truncation");
    inst_rom_free(&rom);

    uint8_t *other_n64 = malloc(256);
    Test_Check(other_n64 != NULL, "allocate other game n64 buffer");
    memset(other_n64, 0, 256);
    other_n64[0] = 0x80;
    other_n64[1] = 0x37;
    other_n64[2] = 0x12;
    other_n64[3] = 0x40;
    static const char other_title[] = "SUPER MARIO 64      "; /* the header field is 20 bytes with no NUL */
    for (size_t k = 0; k + 1 < sizeof other_title; ++k)
        other_n64[0x20 + k] = (uint8_t)other_title[k];
    static const uint8_t other_code[4] = {'N', 'S', 'M', 'E'};
    memcpy(other_n64 + 0x3B, other_code, sizeof other_code);
    for (size_t k = 0; k < 256; k += 4) {
        uint8_t a = other_n64[k], b = other_n64[k + 1];
        other_n64[k] = other_n64[k + 3];
        other_n64[k + 1] = other_n64[k + 2];
        other_n64[k + 2] = b;
        other_n64[k + 3] = a;
    }
    Test_Check(inst_rom_identify(&rom, &game, other_n64, 256) == INST_ROM_OTHER_GAME &&
                   strstr(rom.message, "SUPER MARIO 64"),
               "non Rage Wars n64 ROM rejected as another game");
    inst_rom_free(&rom);

    uint8_t *sevenz = malloc(16);
    Test_Check(sevenz != NULL, "allocate 7z header buffer");
    static const uint8_t seven_magic[16] = {'7', 'z', 0xBC, 0xAF, 0x27, 0x1C}; /* the rest is zero */
    memcpy(sevenz, seven_magic, sizeof seven_magic);
    Test_Check(inst_rom_identify(&rom, &game, sevenz, 16) == INST_ROM_ARCHIVE &&
                   strstr(rom.message, "compressed archive"),
               "7z archive rejected with clear message");
    inst_rom_free(&rom);

    uint8_t *tiny = malloc(16);
    Test_Check(tiny != NULL, "allocate tiny buffer");
    memset(tiny, 0, 16);
    Test_Check(inst_rom_identify(&rom, &game, tiny, 16) == INST_ROM_NOT_ROM &&
                   strstr(rom.message, "not a Nintendo 64 ROM"),
               "tiny file rejected as not an N64 ROM");
    inst_rom_free(&rom);
}

static void put_be16_test(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8U);
    p[1] = (uint8_t)(v & 0xFFu);
}

static void put_be32_test(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24U);
    p[1] = (uint8_t)((v >> 16U) & 0xFFu);
    p[2] = (uint8_t)((v >> 8U) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t get_be32_test(const uint8_t *p) {
    return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U) | ((uint32_t)p[2] << 8U) | p[3];
}

static uint16_t get_le16_test(const uint8_t *p) {
    return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8U));
}

static uint32_t get_le32_test(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8U) | ((uint32_t)p[2] << 16U) | ((uint32_t)p[3] << 24U);
}

/* Builds a valid RNC2 literal-only stream wrapping src[0..src_len). */
static uint8_t *make_rnc2_stream(const uint8_t *src, size_t src_len, size_t *out_len) {
    const size_t flag_bytes = 1u + (src_len > 6u ? (src_len - 6u + 7u) / 8u : 0u);
    const size_t packed_len = flag_bytes + src_len;
    uint8_t *buf = calloc(1, 18u + packed_len);
    Test_Check(buf != NULL, "allocate rnc2 buffer");
    size_t pos = 18u, i = 0;
    buf[pos++] = 0x00; /* 2 lock/key bits + 6 literal bits */
    for (size_t k = 0; k < 6u && i < src_len; ++k)
        buf[pos++] = src[i++];
    while (i < src_len) {
        buf[pos++] = 0x00; /* 8 literal bits */
        for (size_t k = 0; k < 8u && i < src_len; ++k)
            buf[pos++] = src[i++];
    }
    const size_t actual_packed = pos - 18u;
    buf[0] = 'R';
    buf[1] = 'N';
    buf[2] = 'C';
    buf[3] = 2;
    put_be32_test(buf + 4, (uint32_t)src_len);
    put_be32_test(buf + 8, (uint32_t)actual_packed);
    put_be16_test(buf + 12, inst_rnc_crc16(src, src_len));
    put_be16_test(buf + 14, inst_rnc_crc16(buf + 18, actual_packed));
    buf[17] = 1;
    *out_len = pos;
    return buf;
}

/* Builds a valid RNC1 literal-only stream for an exact power-of-two length (64 bytes). */
static uint8_t *make_rnc1_64(const uint8_t src[64], size_t *out_len) {
    uint8_t bits[16] = {0};
    size_t bit_pos = 0;
    /* Helper lambda-free bit append (LSB first). */
    const struct { uint32_t val; int n; } seq[] = {
        {0, 2},   /* lock/key */
        {8, 5},   /* table 0: 8 symbols */
        {0, 4}, {0, 4}, {0, 4}, {0, 4}, {0, 4}, {0, 4}, {0, 4}, {1, 4}, /* sym 7 has len 1 */
        {0, 5},   /* table 1: empty */
        {0, 5},   /* table 2: empty */
        {1, 16},  /* 1 run */
        {0, 1},   /* sym 7 code */
        {0, 6},   /* extra bits -> (1<<6)|0 = 64 */
    };
    for (size_t s = 0; s < sizeof seq / sizeof seq[0]; ++s) {
        for (int b = 0; b < seq[s].n; ++b) {
            if ((seq[s].val >> (unsigned)b) & 1u)
                bits[bit_pos >> 3U] |= (uint8_t)(1u << (bit_pos & 7u));
            ++bit_pos;
        }
    }
    /* rnc1 reads 16-bit LE words on demand: 72 bits consumes 5 words = 10 bytes before raw literals. */
    const size_t head_bytes = ((bit_pos + 15u) / 16u) * 2u;
    const size_t packed_len = head_bytes + 64u;
    uint8_t *buf = calloc(1, 18u + packed_len);
    Test_Check(buf != NULL, "allocate rnc1 buffer");
    memcpy(buf + 18u, bits, head_bytes);
    memcpy(buf + 18u + head_bytes, src, 64u);
    buf[0] = 'R';
    buf[1] = 'N';
    buf[2] = 'C';
    buf[3] = 1;
    put_be32_test(buf + 4, 64u);
    put_be32_test(buf + 8, (uint32_t)packed_len);
    put_be16_test(buf + 12, inst_rnc_crc16(src, 64u));
    put_be16_test(buf + 14, inst_rnc_crc16(buf + 18u, packed_len));
    buf[17] = 1;
    *out_len = 18u + packed_len;
    return buf;
}

/* Builds a synthetic OnScreenImageTableView sprite bundle (2x1 tiles of 8x8 -> 16x8, cropped to 14x8). */
static uint8_t *make_synthetic_sprite_bundle(size_t *out_len) {
    /* Header: 8 bytes; 1 entry: 8 bytes; GridHead at offset 16: 8 bytes; 2 blocks of 8x8 ColourGrid:
     * each block = 8 + 2*64 + 32 = 168 bytes. Total = 24 + 336 = 360 bytes. */
    const size_t total = 24u + 2u * (8u + 128u + 32u);
    uint8_t *b = calloc(1, total);
    Test_Check(b != NULL, "allocate sprite bundle");
    put_be16_test(b + 0, 1u);   /* 1 frame */
    put_be32_test(b + 8, 16u);  /* entry 0 grid offset */
    b[12] = 0;                  /* tag 0: RGBA5551 + I4 opacity */
    put_be16_test(b + 16, 2u);  /* columns */
    put_be16_test(b + 18, 1u);  /* rows */
    put_be16_test(b + 20, 14u); /* ImageSet width (cropped from 16) */
    put_be16_test(b + 22, 8u);  /* ImageSet height */

    /* Tile 0 (left 8x8): pure red (0xF801), opacity nibble 0xF (255) on even pixels, 0x8 (136) on odd. */
    uint8_t *t0 = b + 24u;
    put_be32_test(t0 + 0, 8u);
    put_be32_test(t0 + 4, 8u);
    for (size_t p = 0; p < 64u; ++p)
        put_be16_test(t0 + 8u + p * 2u, 0xF801u);
    memset(t0 + 8u + 128u, 0xF8, 32u);
    uint8_t *mask = t0 + 8u + 128u;
    mask[0] = mask[4] = 0;
    mask[13] = 0x05; /* Enclosed pupil beside translucent brown fur. */
    put_be16_test(t0 + 8u + (size_t)27 * 2, 0x9187u);

    /* Tile 1 (right 8x8): pure green (0x07C1), opacity nibble 0xF (255) everywhere. */
    uint8_t *t1 = t0 + 168u;
    put_be32_test(t1 + 0, 8u);
    put_be32_test(t1 + 4, 8u);
    for (size_t p = 0; p < 64u; ++p)
        put_be16_test(t1 + 8u + p * 2u, 0x07C1u);
    memset(t1 + 8u + 128u, 0xFF, 32u);

    *out_len = total;
    return b;
}

static void sprite_507_extraction(void) {
    /* 1. RNC1 compressed 64-byte intensity sprite bundle (tag 1, 8x8 -> 8 + 8 + 8 + 8 + 32 = 64 bytes). */
    uint8_t raw_i4[64] = {0};
    put_be16_test(raw_i4 + 0, 1u);
    put_be32_test(raw_i4 + 8, 16u);
    raw_i4[12] = 1; /* tag 1: I4 intensity */
    put_be16_test(raw_i4 + 16, 1u);
    put_be16_test(raw_i4 + 18, 1u);
    put_be16_test(raw_i4 + 20, 8u);
    put_be16_test(raw_i4 + 22, 8u);
    put_be32_test(raw_i4 + 24, 8u);
    put_be32_test(raw_i4 + 28, 8u);
    memset(raw_i4 + 32, 0xA5, 32u);
    size_t rnc1_len = 0;
    uint8_t *rnc1 = make_rnc1_64(raw_i4, &rnc1_len);
    int w = 0, h = 0;
    uint8_t *i4_rgba = inst_sprite_decode_bundle(rnc1, rnc1_len, 0, &w, &h);
    Test_Check(i4_rgba && w == 8 && h == 8, "RNC1 intensity sprite bundle decodes");
    Test_Check(i4_rgba[0] == 255 && i4_rgba[3] == 0xAu * 17u && i4_rgba[7] == 0x5u * 17u,
               "RNC1 intensity nibbles map cleanly to alpha");
    free(i4_rgba);
    rnc1[18] ^= 0xFFu; /* corrupt packed CRC */
    Test_Check(!inst_sprite_decode_bundle(rnc1, rnc1_len, 0, &w, &h),
               "corrupt RNC1 stream is refused");
    free(rnc1);

    /* 2. Full ROM navigation across all three audio table offsets (US/EU, DE, EU-X) with RNC2 child 17 & sprite 507. */
    static const size_t tables[3] = {0x28B244u, 0x28BB00u, 0x290384u};
    size_t bundle_len = 0;
    uint8_t *bundle = make_synthetic_sprite_bundle(&bundle_len);
    size_t packed_bundle_len = 0;
    uint8_t *packed_bundle = make_rnc2_stream(bundle, bundle_len, &packed_bundle_len);

    /* Child 17: graphicsetTypes leaf { stride=4, count=3, ids={100, 507, 902} }. */
    uint8_t types_raw[20] = {0};
    put_be32_test(types_raw + 0, 4u);
    put_be32_test(types_raw + 4, 3u);
    put_be32_test(types_raw + 8, 100u);
    put_be32_test(types_raw + 12, INST_SPRITE_FRAG_TAG_MONKEY);
    put_be32_test(types_raw + 16, 902u);
    size_t packed_types_len = 0;
    uint8_t *packed_types = make_rnc2_stream(types_raw, sizeof types_raw, &packed_types_len);

    enum { ROM_SIZE = 0x320000, BANK = 0x300000 };
    uint8_t *rom = calloc(1, ROM_SIZE);
    Test_Check(rom != NULL, "allocate synthetic sprite ROM");
    for (size_t t = 0; t < 3; ++t) {
        memset(rom, 0, ROM_SIZE);
        put_be32_test(rom + tables[t] + 24u, (uint32_t)BANK);
        /* World bank directory: 18 entries (indices 0..17). */
        uint8_t *bank = rom + BANK;
        put_be32_test(bank + 0, 18u);
        const uint32_t dir16_off = 0x100u;
        /* dir16 has 3 sprite entries (0, 1=507, 2). */
        const uint32_t dir16_size = 0x100u + (uint32_t)packed_bundle_len + 4u;
        const uint32_t child17_off = dir16_off + dir16_size;
        /* Add 1 trailing alignment pad byte to child 17 just like real us-rev1 ROMs. */
        const uint32_t child17_end = child17_off + (uint32_t)packed_types_len + 1u;
        for (uint32_t idx = 0; idx <= 16u; ++idx)
            put_be32_test(bank + (size_t)4 * (1u + idx), dir16_off);
        put_be32_test(bank + (size_t)4 * 18, child17_off);
        put_be32_test(bank + (size_t)4 * 19, child17_end);

        /* Populate dir16: sprite 1 holds the RNC2-compressed sprite 507 bundle. */
        uint8_t *d16 = bank + dir16_off;
        put_be32_test(d16 + 0, 3u);
        put_be32_test(d16 + 4, 0x40u);
        put_be32_test(d16 + 8, 0x50u);
        put_be32_test(d16 + 12, 0x50u + (uint32_t)packed_bundle_len + 2u);
        put_be32_test(d16 + 16, 0x50u + (uint32_t)packed_bundle_len + 4u);
        memcpy(d16 + 0x50u, packed_bundle, packed_bundle_len);

        /* Populate child 17. */
        memcpy(bank + child17_off, packed_types, packed_types_len);

        w = h = 0;
        uint8_t *rgba = inst_sprite_decode(rom, ROM_SIZE, INST_SPRITE_FRAG_TAG_MONKEY, 0, &w, &h);
        Test_Check(rgba && w == 14 && h == 8, "sprite 507 extracts from ROM resource bank");
        Test_Check(!rgba[3] && !rgba[4 * (w + 1) + 3], "connected exterior stays clear");
        const uint8_t *eye = rgba + (size_t)4 * (3 * w + 2);
        Test_Check(!eye[0] && !eye[1] && !eye[2] && eye[3] == 255, "opaque black pupil");
        Test_Check(eye[4] == 49 && eye[5] == 16 && eye[6] == 8 && eye[7] == 255,
                   "opaque fur over black");
        uint8_t *large = inst_icon_scale_rgba(rgba, w, h, 28);
        Test_Check(large && !memcmp(large + (size_t)4 * (12 * 28 + 5), eye, 8), "crisp enlarged pixels");
        free(large);
        /* Right tile pixel (8,0): green, alpha 255. */
        Test_Check(rgba[8 * 4 + 0] == 0 && rgba[8 * 4 + 1] == 255 && rgba[8 * 4 + 2] == 0 &&
                       rgba[8 * 4 + 3] == 255,
                   "tile 1 green pixel color and opacity");
        free(rgba);
        /* Unknown sprite id returns NULL. */
        Test_Check(!inst_sprite_decode(rom, ROM_SIZE, 9999u, 0, &w, &h),
                   "missing sprite id returns NULL");
    }
    free(rom);
    free(packed_types);
    free(packed_bundle);
    free(bundle);
}

static void icon_generation(void) {
    /* Synthetic 20x10 RGBA sprite (non-square to test aspect-preserving centering). */
    uint8_t src[20 * 10 * 4];
    for (int y = 0; y < 10; ++y) {
        for (int x = 0; x < 20; ++x) {
            uint8_t *p = src + (size_t)(y * 20 + x) * 4u;
            p[0] = (uint8_t)(x < 10 ? 220 : 40);
            p[1] = 120;
            p[2] = (uint8_t)(x < 10 ? 30 : 210);
            p[3] = 255;
        }
    }
    uint8_t *scaled = inst_icon_scale_rgba(src, 20, 10, 32);
    Test_Check(scaled != NULL, "scale RGBA to 32x32");
    /* Top and bottom letterbox rows are transparent; center row is opaque. */
    Test_Check(scaled[3] == 0, "top padding row is transparent");
    Test_Check(scaled[(16 * 32 + 4) * 4 + 3] == 255 && scaled[(16 * 32 + 4) * 4 + 0] > 180,
               "center-left pixel preserves color and opacity");
    Test_Check(scaled[(16 * 32 + 27) * 4 + 3] == 255 && scaled[(16 * 32 + 27) * 4 + 2] > 180,
               "center-right pixel preserves color and opacity");
    free(scaled);

    /* PNG encoding + file write. */
    size_t png_len = 0;
    uint8_t *png = inst_icon_encode_png(src, 20, 10, 20 * 4, &png_len);
    static const uint8_t png_sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    Test_Check(png && png_len > 33 && !memcmp(png, png_sig, 8) &&
                   !memcmp(png + 12, "IHDR", 4) && get_be32_test(png + 16) == 20u &&
                   get_be32_test(png + 20) == 10u && png[24] == 8 && png[25] == 6,
               "PNG encoder emits valid RGBA8888 PNG");
    free(png);

    /* Multi-size Windows .ico encoding (16, 32, 48, 64 DIB + 256 PNG). */
    size_t ico_len = 0;
    uint8_t *ico = inst_icon_encode_ico(src, 20, 10, &ico_len);
    Test_Check(ico && ico_len > 6 + 5 * 16, "ICO encodes");
    Test_Check(get_le16_test(ico + 0) == 0u && get_le16_test(ico + 2) == 1u &&
                   get_le16_test(ico + 4) == 5u,
               "ICO header has 5 icon entries");
    static const uint8_t dims[5] = {16, 32, 48, 64, 0};
    for (size_t i = 0; i < 5; ++i) {
        const uint8_t *e = ico + 6u + i * 16u;
        const uint32_t bytes_in_res = get_le32_test(e + 8);
        const uint32_t img_off = get_le32_test(e + 12);
        Test_Check(e[0] == dims[i] && e[1] == dims[i] && get_le16_test(e + 6) == 32u,
                   "ICO entry matches canonical size and 32bpp");
        Test_Check(img_off + bytes_in_res <= ico_len, "ICO entry payload is in bounds");
        if (dims[i] == 0) {
            Test_Check(!memcmp(ico + img_off, png_sig, 8) &&
                           get_be32_test(ico + img_off + 16) == 256u,
                       "256x256 ICO entry embeds valid PNG");
        } else {
            Test_Check(get_le32_test(ico + img_off) == 40u &&
                           get_le32_test(ico + img_off + 4) == dims[i] &&
                           get_le32_test(ico + img_off + 8) == (uint32_t)dims[i] * 2u,
                       "DIB ICO entry has valid BITMAPINFOHEADER");
        }
    }
    free(ico);

    /* Windows PE RT_GROUP_ICON / RT_ICON builder. */
    InstPeIconGroup group;
    Test_Check(inst_icon_build_pe_group(src, 20, 10, &group), "PE icon group builds");
    Test_Check(group.count == 5 && group.group_length == 6u + 5u * 14u &&
                   get_le16_test(group.group_bytes + 4) == 5u,
               "PE group directory lists 5 RT_ICON entries");
    for (size_t i = 0; i < 5; ++i) {
        const uint8_t *ge = group.group_bytes + 6u + i * 14u;
        Test_Check(get_le16_test(ge + 12) == group.icons[i].id &&
                       get_le32_test(ge + 8) == group.icons[i].length,
                   "PE group entry matches RT_ICON id and length");
    }
    inst_icon_free_pe_group(&group);
}

/* The setup callback Shimmy's wizard runs: the clean binary. */
static void shimmy_setup(void) {
    ShimmyGameDescriptor desc;
    inst_shimmy_describe(&inst_game, "1.2.3", &desc);
    Test_Check(!strcmp(shimmy_support_url(&desc), INST_SHIMMY_SUPPORT_URL) &&
                   !strcmp(INST_SHIMMY_SUPPORT_URL, "https://ko-fi.com/moalawi"),
               "the descriptor links the support page");
    Test_Check(!desc.install_binary, "the game's own descriptor carries no setup callback");
    const uint8_t game_bytes[] = "game-program";
    const uint8_t default_bytes[] = "seta r_mode 1\n";
    const InstShimmyPayload payload = {game_bytes, sizeof game_bytes - 1,
                                       default_bytes, sizeof default_bytes - 1};
    inst_shimmy_setup(&desc, &payload);
    Test_Check(desc.install_binary == inst_shimmy_install_binary && desc.userdata == &payload,
               "setup wires the install callback and the payload");

    char err[1024] = "";
    char dir[INST_PATH];
    Test_Text(dir, sizeof dir, "%s", path(work, "setup-install"));
    Test_Check(shimmy_desktop_mkdir_p(dir, err, sizeof err), err);
    char binary[INST_PATH];
    Test_Check(shimmy_desktop_clean_binary_path(&desc, dir, binary, sizeof binary), "clean binary path");
    spit(binary, "older program");
    Test_Check(inst_shimmy_install_binary(&desc, dir, err, sizeof err, (void *)&payload), err);
    size_t size = 0;
    uint8_t *bytes = slurp(binary, &size);
    Test_Check(size == payload.game_size && !memcmp(bytes, game_bytes, size), "the game replaces the older program");
    free(bytes);
    bytes = slurp(path(dir, "default.cfg"), &size);
    Test_Check(size == payload.defaults_size && !memcmp(bytes, default_bytes, size), "the default settings too");
    free(bytes);
    Test_Check(access(path(dir, "default.cfg.tmp"), F_OK) != 0, "no temporary file is left");
    Test_Check(access(path(dir, "software"), F_OK) != 0, "a fresh folder gets no software folder");
#ifndef _WIN32
    struct stat st;
    Test_Check(!stat(binary, &st) && (st.st_mode & 0111U) == 0111U, "the game is executable");
#endif

    /* An upgrade over a release that drew through OpenGL deletes every library that release laid. */
    char software_dir[INST_PATH];
    const int length = snprintf(software_dir, sizeof software_dir, "%s", path(dir, "software"));
    Test_Check(length >= 0 && length < (int)sizeof software_dir, "the software folder path fits");
    Test_Check(shimmy_desktop_mkdir_p(software_dir, err, sizeof err), err);
    Test_Check(inst_shimmy_superseded_count == 8, "six libraries beside the game and two in the software folder");
    for (size_t i = 0; i < inst_shimmy_superseded_count; ++i)
        spit(path(dir, inst_shimmy_superseded[i]), "older library");
    spit(path(dir, "players-own.dll"), "kept");
    Test_Check(inst_shimmy_install_binary(&desc, dir, err, sizeof err, (void *)&payload), err);
    for (size_t i = 0; i < inst_shimmy_superseded_count; ++i)
        Test_Check(access(path(dir, inst_shimmy_superseded[i]), F_OK) != 0, inst_shimmy_superseded[i]);
    Test_Check(access(path(dir, "software"), F_OK) != 0, "the emptied software folder goes too");
    Test_Check(access(path(dir, "players-own.dll"), F_OK) == 0, "another file beside the game stays");

    Test_Check(shimmy_desktop_mkdir_p(software_dir, err, sizeof err), err);
    spit(path(software_dir, "opengl32.dll"), "older library");
    spit(path(software_dir, "notes.txt"), "kept");
    Test_Check(inst_shimmy_install_binary(&desc, dir, err, sizeof err, (void *)&payload), err);
    Test_Check(access(path(software_dir, "opengl32.dll"), F_OK) != 0 &&
                   access(path(software_dir, "notes.txt"), F_OK) == 0,
               "a software folder holding the player's file keeps it and loses the old library");

    /* A library that cannot be deleted stops the install with its name: here a folder sits where the file was. */
    char stuck[INST_PATH];
    Test_Check(snprintf(stuck, sizeof stuck, "%s", path(dir, "opengl32.dll")) < (int)sizeof stuck,
               "the library path fits");
    Test_Check(shimmy_desktop_mkdir_p(stuck, err, sizeof err), err);
    spit(path(stuck, "inside"), "x");
    Test_Check(!inst_shimmy_install_binary(&desc, dir, err, sizeof err, (void *)&payload) &&
                   strstr(err, "Cannot delete the old file") && strstr(err, "opengl32.dll"),
               "a library that stays is an error");

    Test_Check(!inst_shimmy_install_binary(&desc, dir, err, sizeof err, NULL) && strstr(err, "no game program"),
               "a setup without a payload says so");
}

/* The Shimmy adapter: the descriptor comes from the install facts, versions carry tone, shortcuts stay clean. */
static void shimmy_adapter(void) {
    ShimmyGameDescriptor desc;
    inst_shimmy_describe(&inst_game, "1.2.3", &desc);
    Test_Check(!strcmp(desc.id, inst_game.package) && !strcmp(desc.title, inst_game.product) &&
                   !strcmp(desc.executable_name, inst_game.game) && !strcmp(desc.version, "1.2.3"),
               "descriptor names come from the install facts");
    Test_Check(desc.accent_rgb == INST_SHIMMY_ACCENT, "descriptor takes the brand accent");
    Test_Check(shimmy_path_is_preserved("saves/slot1.sav", desc.preserved_user_paths,
                                        desc.preserved_user_path_count) &&
                   shimmy_path_is_preserved("config/config.cfg", desc.preserved_user_paths,
                                            desc.preserved_user_path_count) &&
                   shimmy_path_is_preserved("packs/yard/yard.modpak", desc.preserved_user_paths,
                                            desc.preserved_user_path_count) &&
                   shimmy_path_is_preserved("downloads/yard/yard.modpak", desc.preserved_user_paths,
                                            desc.preserved_user_path_count) &&
                   shimmy_path_is_preserved("crashes/last.txt", desc.preserved_user_paths,
                                            desc.preserved_user_path_count) &&
                   !shimmy_path_is_preserved("cache/shader.bin", desc.preserved_user_paths,
                                             desc.preserved_user_path_count),
               "saves, config, packs, downloads and crashes are preserved, the cache is not");

    static const struct {
        const char *installed, *target;
        ShimmyVersionRelation relation;
        ShimmyTone tone;
    } rows[] = {
        {"", "1.0.0", SHIMMY_VER_FRESH, SHIMMY_TONE_POSITIVE},
        {"0.9.0", "1.0.0", SHIMMY_VER_UPGRADE, SHIMMY_TONE_POSITIVE},
        {"1.0.0~beta.1+4.gabc", "1.0.0", SHIMMY_VER_UPGRADE, SHIMMY_TONE_POSITIVE},
        {"1.0.0", "1.0.0", SHIMMY_VER_SAME, SHIMMY_TONE_NEUTRAL},
        {"2.0.0", "1.0.0", SHIMMY_VER_DOWNGRADE, SHIMMY_TONE_WARNING},
        {"unknown", "1.0.0", SHIMMY_VER_UNKNOWN, SHIMMY_TONE_NEUTRAL},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        const ShimmyVersionSummary s = inst_shimmy_compare(rows[i].installed, rows[i].target);
        Test_Check(s.relation == rows[i].relation && s.tone == rows[i].tone && s.label && s.label[0],
                   rows[i].installed);
    }

    char err[256];
    Test_Check(inst_shimmy_clean_shortcut("/home/player/Games/MonkeyWars/monkeywars", err, sizeof err),
               "plain binary path is a clean shortcut");
    Test_Check(!inst_shimmy_clean_shortcut("/opt/monkeywars --user-dir /tmp", err, sizeof err) &&
                   strstr(err, "shortcut refused") != NULL,
               "a shortcut with arguments is refused with its cure");
    Test_Check(!inst_shimmy_clean_shortcut("", err, sizeof err), "an empty shortcut target is refused");
}

static int remove_entry(const char *entry, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st, (void)flag, (void)ftw;
    return remove(entry);
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "usage: test_install FIXTURES WORK");
    fixtures = argv[1];
    work = argv[2];
    /* Every stage folder below is made new, so what an earlier run left goes first. */
    Test_Check(access(work, F_OK) != 0 || nftw(work, remove_entry, 16, FTW_DEPTH | FTW_PHYS) == 0, "empty the work directory");
    Test_Check(!inst_user_prepare(work), "work directory");
    byte_order();
    all_variants_all_byte_orders();
    zipped();
    sha1_known_answers();
    sha256_in_parts();
    identity();
    pk3_versions();
    cart_plan();
#if defined(__linux__) && !defined(__ANDROID__)
    program_base();
    player_packs_kept();
    title_image();
#endif
#ifdef RAGE_INSTALL_TEST
    eu_x_baked_menu_ids();
#endif
#if defined(__linux__)
    large_file_metadata();
#endif
    manifest();
    Test_Check(inst_version_compare("1.10.0", "1.9.9") > 0, "newer minor version");
    Test_Check(inst_version_compare("1.0.3", "1.0.3") == 0, "same version");
    Test_Check(inst_version_compare("1.0.3", "2.0.0") < 0, "older major version");
    Test_Check(inst_version_compare("1.0.3+10.ga", "1.0.3+9.gb") > 0, "newer build count");
    Test_Check(inst_version_compare("1.0.3+9.gb", "1.0.3+9.ga") == 0, "hash is unordered");
    Test_Check(inst_version_compare("1.0.3", "1.0.3+1.ga") < 0, "release before next build");
    Test_Check(inst_version_compare("1.0.3-rc.10", "1.0.3-rc.2") > 0, "numeric prerelease");
    Test_Check(inst_version_compare("1.0.3-beta.1", "1.0.3") < 0, "prerelease before final");
    Test_Check(!inst_version_compare("1.0.3", "unknown"), "unknown is neutral");
    Test_Check(inst_version_compare("1.0.0", "1.0.0~beta.1+12.gabc1234") > 0, "release above its Debian prerelease");
    Test_Check(inst_version_compare("1.0.0~beta.2", "1.0.0~beta.1+3.gabc") > 0, "Debian prereleases order");
    shimmy_adapter();
    sprite_507_extraction();
    icon_generation();
    shimmy_setup();
    user_tree();
    assets();
    legacy();
    puts("install module: ok");
    return 0;
}
