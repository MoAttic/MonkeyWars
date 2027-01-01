// SPDX-License-Identifier: GPL-3.0-or-later
/* The inbox of inst_inbox.h over a generated user folder: scanning, rejection, Controller Paks and
 * a whole install of a made up 4 KiB "ROM". Every drop in has its own stem. */
#include <fcntl.h>

#include "packaging/native/inst.h"
#include "packaging/native/inst_inbox.h"
#include "packaging/native/inst_sha1.h"
#include "qcommon/com_sha256.h"

#include "../test_text.h"
#include "fixtures.h"

enum { PAK = 32768, DEX = PAK + 4160, TINY_ROM = 4096 };

static char g_work[FIXTURE_PATH];
static uint8_t g_blank[DEX + 1];

static void user_folder(char user[FIXTURE_PATH], const char *name) {
    join_path(user, g_work, name);
    CHECK(inst_user_prepare(user) == 0);
}

static void drop(const char *user, const char *rel, const void *data, size_t size) {
    char path[FIXTURE_PATH];
    join_path(path, user, rel);
    write_file(path, data, size);
}

static bool has(const char *user, const char *rel) {
    char path[FIXTURE_PATH];
    join_path(path, user, rel);
    return exists(path);
}

static const InstInboxRejected *rejection(const InstInboxResult *r, const char *name) {
    for (size_t i = 0; i < r->rejected_count; ++i)
        if (!strcmp(r->rejected[i].filename, name))
            return &r->rejected[i];
    return nullptr;
}

static void rom_bytes(uint8_t rom[TINY_ROM], const char *cart) {
    memset(rom, 0, TINY_ROM);
    put_be32(rom, 0x80371240u);
    memcpy(rom + 0x20, "EDGE TEST", sizeof "EDGE TEST");
    memcpy(rom + 0x3b, cart, 4);
}

static void scanning(const InstPackImporter *importer) {
    char user[FIXTURE_PATH], path[FIXTURE_PATH];
    join_path(user, g_work, "absent");
    CHECK(!inst_inbox_has_pending(user, nullptr, importer, 1));
    CHECK(!inst_inbox_has_pending(nullptr, nullptr, importer, 1) && !inst_inbox_has_pending("", nullptr, importer, 1));
    static char longest[INST_PATH + 8];
    memset(longest, 'u', sizeof longest - 1);
    CHECK(!inst_inbox_has_pending(longest, nullptr, importer, 1));

    user_folder(user, "scan");
    static const char *const ignored[] = {"roms/.hidden.z64", "roms/notes.txt", "roms/.z64",
                                          "roms/z64",         "roms/save.sav",  "roms/a.z64.part"};
    for (size_t i = 0; i < sizeof ignored / sizeof ignored[0]; ++i)
        drop(user, ignored[i], "x", 1);
    join_path(path, user, "roms/folder.z64");
    CHECK(mkdir(path, 0755) == 0);
    join_path(path, user, "roms/dangling.z64");
    CHECK(symlink("nowhere", path) == 0);
    CHECK(!inst_inbox_has_pending(user, nullptr, importer, 1));
    CHECK(inst_inbox_pending_roms(user, nullptr, importer, 1) == 0);
    drop(user, "roms/save.mpk", g_blank, PAK);
    CHECK(inst_inbox_has_pending(user, nullptr, importer, 1) && inst_inbox_pending_roms(user, nullptr, importer, 1) == 0);
    drop(user, "roms/upper.ZIP", "x", 1);
    drop(user, "roms/lower.z64", "x", 1);
    CHECK(inst_inbox_has_pending(user, nullptr, importer, 1) && inst_inbox_pending_roms(user, nullptr, importer, 1) == 2);
}

static void validation(void) {
    char user[FIXTURE_PATH], path[FIXTURE_PATH], why[256];
    user_folder(user, "validate");
    join_path(path, user, "p");
    static uint8_t dex[DEX];
    memcpy(dex, "123-456-STD", sizeof "123-456-STD");
    bool is_dex = true;
    write_file(path, g_blank, PAK);
    CHECK(inst_inbox_validate_cpak(path, &is_dex, nullptr, 0) && !is_dex);
    write_file(path, dex, DEX);
    CHECK(inst_inbox_validate_cpak(path, &is_dex, nullptr, 0) && is_dex);
    static const size_t sizes[] = {0, 1, PAK - 1, PAK + 1, DEX - 1, DEX + 1};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        write_file(path, g_blank, sizes[i]);
        why[0] = 0;
        CHECK(!inst_inbox_validate_cpak(path, &is_dex, why, sizeof why) && why[0] && !is_dex);
    }
    write_file(path, g_blank, DEX); /* the size of a DexDrive file without its header */
    CHECK(!inst_inbox_validate_cpak(path, &is_dex, why, sizeof why));
    CHECK(!inst_inbox_validate_cpak(user, nullptr, why, sizeof why));
    CHECK(!inst_inbox_validate_cpak("", nullptr, why, sizeof why));
    CHECK(!inst_inbox_validate_cpak(nullptr, nullptr, nullptr, 0));

    CHECK(inst_inbox_import_cpak(user, path, nullptr, 0, why, sizeof why) == -1);
    CHECK(inst_inbox_import_cpak("", path, nullptr, 0, why, sizeof why) == -1);
    CHECK(inst_inbox_import_cpak(user, nullptr, nullptr, 0, nullptr, 0) == -1);
}

static void staging(void) {
    char user[FIXTURE_PATH], source[FIXTURE_PATH], staged[FIXTURE_PATH], want[FIXTURE_PATH],
        why[256];
    user_folder(user, "stage");
    join_path(source, g_work, "outside.noext");
    write_file(source, "data", 4);
    CHECK(inst_inbox_stage_rom(user, source, staged, sizeof staged, why, sizeof why) == 0);
    join_path(want, user, "roms/outside.noext.rom"); /* an unknown name is made a candidate */
    CHECK(!strcmp(staged, want) && exists(want) && exists(source));
    CHECK(inst_inbox_stage_rom(user, want, staged, sizeof staged, why, sizeof why) == 0);
    CHECK(!strcmp(staged, want));
    join_path(source, g_work, "missing.z64");
    why[0] = 0;
    CHECK(inst_inbox_stage_rom(user, source, staged, sizeof staged, why, sizeof why) == -1 &&
          why[0]);
    CHECK(!has(user, "roms/missing.z64"));
    why[0] = 0;
    CHECK(inst_inbox_stage_rom(user, g_work, nullptr, 0, why, sizeof why) == -1 && why[0]);
    CHECK(inst_inbox_stage_rom("", source, nullptr, 0, why, sizeof why) == -1);
    CHECK(inst_inbox_stage_rom(user, "", nullptr, 0, nullptr, 0) == -1);
    join_path(source, g_work, "outside.noext"); /* the user folder is a file */
    CHECK(inst_inbox_stage_rom(source, source, nullptr, 0, why, sizeof why) == -1);
}

static void arguments(const InstPackImporter *importer) {
    static InstInboxResult r;
    CHECK(inst_inbox_process(nullptr, nullptr, importer, 1, nullptr, nullptr, &r) == -1 && r.io_error);
    CHECK(inst_inbox_process("", nullptr, importer, 1, nullptr, nullptr, &r) == -1);
    CHECK(inst_inbox_process(g_work, nullptr, nullptr, 1, nullptr, nullptr, &r) == -1);
    CHECK(inst_inbox_process(g_work, nullptr, importer, 0, nullptr, nullptr, nullptr) == -1);
    char path[FIXTURE_PATH];
    join_path(path, g_work, "a-file");
    write_file(path, "x", 1);
    CHECK(inst_inbox_process(path, nullptr, importer, 1, nullptr, nullptr, &r) == -1 && r.error[0]);
    char user[FIXTURE_PATH];
    user_folder(user, "empty");
    CHECK(inst_inbox_process(user, nullptr, importer, 1, nullptr, nullptr, &r) == 0);
    CHECK(!r.candidates_found && !r.io_error && !has(user, "roms/rejected"));
}

static int g_calls;
static float g_last;
static char g_first[256], g_text[256];

/* With a result as its context it also holds the pack to be counted before it is told. */
static void progress(float fraction, const char *stage, void *ctx) {
    const InstInboxResult *seen = ctx;
    CHECK(stage && fraction >= g_last && fraction <= 1.0f);
    if (seen && !strncmp(stage, "Checking edge.pk3  ", 19))
        CHECK(seen->installed_count == 1 && exists(seen->installed[0].pk3_path) && !strcmp(seen->working, "edge"));
    if (!g_calls)
        Test_Text(g_first, sizeof g_first, "%s", stage);
    Test_Text(g_text, sizeof g_text, "%s", stage);
    g_last = fraction;
    ++g_calls;
}

static void controller_paks(const InstPackImporter *importer) {
    char user[FIXTURE_PATH];
    static InstInboxResult r;
    static uint8_t dex[DEX];
    memcpy(dex, "123-456-STD", sizeof "123-456-STD");
    user_folder(user, "paks");
    drop(user, "roms/alpha.pak", g_blank, PAK);
    drop(user, "roms/bravo.DEX", dex, DEX);
    drop(user, "roms/charlie" INST_DEX_DRIVE_EXT, g_blank, PAK);
    drop(user, "roms/delta.mpk", "", 0);
    drop(user, "roms/echo.pak", g_blank, PAK + 1);
    drop(user, "roms/foxtrot.dex", g_blank, DEX);
    g_calls = 0;
    g_last = 0;
    CHECK(inst_inbox_process(user, nullptr, importer, 1, progress, nullptr, &r) == 0);
    CHECK(r.candidates_found == 6 && r.cpak_installed_count == 3 && r.rejected_count == 3);
    CHECK(!r.installed_count && !r.io_error && g_calls == 6);
    CHECK(has(user, "saves/alpha.mpk") && has(user, "saves/bravo.mpk"));
    CHECK(has(user, "saves/charlie.mpk") && !has(user, "saves/delta.mpk"));
    CHECK(!has(user, "roms/alpha.pak") && !has(user, "roms/charlie" INST_DEX_DRIVE_EXT));
    CHECK(has(user, "roms/delta.mpk") && has(user, "roms/echo.pak") && has(user, "roms/foxtrot.dex"));
    CHECK(!has(user, "roms/rejected"));
    CHECK(rejection(&r, "delta.mpk") && rejection(&r, "delta.mpk")->reason[0]);
    CHECK(!inst_inbox_has_pending(user, nullptr, importer, 1));

    /* a second bad file of a name is looked at again, and it alone */
    drop(user, "roms/delta.mpk", "second", 6);
    CHECK(inst_inbox_process(user, nullptr, importer, 1, nullptr, nullptr, &r) == 0);
    CHECK(r.rejected_count == 1 && rejection(&r, "delta.mpk") && has(user, "roms/delta.mpk"));
}

static void rejected_roms(const InstPackImporter *importer) {
    char user[FIXTURE_PATH], name[64];
    static InstInboxResult r;
    static uint8_t rom[TINY_ROM];
    static Zip z;
    user_folder(user, "reject");
    drop(user, "roms/empty.z64", "", 0);
    drop(user, "roms/noise.bin",
         "not a rom at all, only words that fill more than one header's sixty four bytes", 79);
    rom_bytes(rom, "NZZE");
    drop(user, "roms/other.z64", rom, TINY_ROM);
    rom_bytes(rom, "NEDE");
    rom[100] = 1;
    drop(user, "roms/patched.z64", rom, TINY_ROM);
    drop(user, "roms/odd.v64",
         "\x37\x80\x40\x12 an odd count of bytes after a byte swapped mark, past sixty four...",
         71);
    drop(user, "roms/broken.zip", "PK\3\4 and nothing else", 21);
    zip_make(&z, nullptr, 0);
    drop(user, "roms/nothing.zip", z.bytes, z.size);
    static const ZipMember two[] = {{"a.z64", "a", 1, 0, 0}, {"a.z64", "b", 1, 0, 0}};
    zip_make(&z, two, 2);
    drop(user, "roms/twins.zip", z.bytes, z.size);
    static const ZipMember climb = {"../../climbed.z64", "junk", 4, 0, 0};
    zip_make(&z, &climb, 1);
    drop(user, "roms/climb.zip", z.bytes, z.size);
    char path[FIXTURE_PATH];
    join_path(path, user, "roms/huge.rom");
    int fd = open(path, O_WRONLY | O_CREAT, 0644);
    CHECK(fd >= 0 && ftruncate(fd, (off_t)INST_ROM_LIMIT + 1) == 0 && close(fd) == 0); /* sparse */

    CHECK(inst_inbox_process(user, nullptr, importer, 1, nullptr, nullptr, &r) == 0);
    CHECK(r.candidates_found == 10 && r.rejected_count == 10 && !r.installed_count && !r.io_error);
    for (size_t i = 0; i < r.rejected_count; ++i) {
        Test_Text(name, sizeof name, "roms/%s", r.rejected[i].filename);
        CHECK(r.rejected[i].reason[0] && has(user, name));
    }
    const InstInboxRejected *huge = rejection(&r, "huge.rom");
    const InstInboxRejected *twins = rejection(&r, "twins.zip");
    if (!huge || !twins)
        abort();
    CHECK(strstr(huge->reason, "too large") && strstr(twins->reason, "2 files"));
    CHECK(!has(user, "climbed.z64") && !has(g_work, "climbed.z64"));
}

static void more_than_reported(const InstPackImporter *importer) {
    char user[FIXTURE_PATH], name[64];
    static InstInboxResult r;
    user_folder(user, "many");
    const int files = INST_INBOX_MAX_ITEMS + 3;
    for (int i = 0; i < files; ++i) {
        Test_Text(name, sizeof name, "roms/junk%02d.z64", i);
        drop(user, name, "junk", 4);
    }
    CHECK(inst_inbox_process(user, nullptr, importer, 1, nullptr, nullptr, &r) == 0);
    CHECK(r.candidates_found == (size_t)files && r.rejected_count == INST_INBOX_MAX_ITEMS);
    CHECK(!inst_inbox_has_pending(user, nullptr, importer, 1) && has(user, "roms/junk34.z64"));
    CHECK(!inst_inbox_finds_rom(user, nullptr, importer, 1) && !inst_inbox_finds_rom(nullptr, nullptr, importer, 1));
}

static void install(const InstPackImporter *importer, const uint8_t rom[TINY_ROM]) {
    char user[FIXTURE_PATH];
    static InstInboxResult r;
    user_folder(user, "install");
    drop(user, "roms/save.mpk", g_blank, PAK);
    CHECK(!inst_inbox_finds_rom(user, nullptr, importer, 1) && has(user, "roms/save.mpk"));
    char save[FIXTURE_PATH];
    join_path(save, user, "roms/save.mpk");
    CHECK(unlink(save) == 0);
    drop(user, "roms/good.z64", rom, TINY_ROM);
    CHECK(inst_inbox_finds_rom(user, nullptr, importer, 1));
    g_calls = 0;
    g_last = 0;
    CHECK(inst_inbox_process(user, nullptr, importer, 1, progress, &r, &r) == 0);
    CHECK(r.installed_count == 1 && !r.rejected_count && !r.io_error && g_calls > 0);
    CHECK(!strcmp(g_first, "Reading good.z64  (0 / 1)") && !strcmp(g_text, "Checking edge.pk3  (1 / 1)") && g_last == 1.0f);
    CHECK(!strcmp(r.installed[0].edition_id, "edge") && !strcmp(r.installed[0].game_id, "edges"));
    CHECK(has(user, "games/edges/edge.pk3") && has(user, "roms/good.z64"));
    CHECK(has(user, "config/packs/edges/edge.files") && !inst_inbox_finds_rom(user, nullptr, importer, 1));

    static Zip z; /* the same cartridge, zipped beside a macOS dropping */
    const ZipMember members[] = {{"__MACOSX/._good.z64", "x", 1, 0, 0},
                                 {"good.z64", rom, TINY_ROM, 0, 0}};
    zip_make(&z, members, 2);
    drop(user, "roms/zipped.zip", z.bytes, z.size);
    CHECK(inst_inbox_process(user, nullptr, importer, 1, nullptr, nullptr, &r) == 0);
    CHECK(!r.installed_count && r.current_count == 2 && has(user, "roms/zipped.zip"));
    char path[FIXTURE_PATH]; /* with the pack and the plain ROM gone, the zip alone makes it */
    join_path(path, user, "roms/good.z64");
    CHECK(unlink(path) == 0);
    join_path(path, user, "games/edges/edge.pk3");
    CHECK(unlink(path) == 0);
    CHECK(inst_inbox_process(user, nullptr, importer, 1, nullptr, nullptr, &r) == 0);
    CHECK(r.installed_count == 1 && has(user, "roms/zipped.zip") && has(user, "games/edges/edge.pk3"));

    /* A ROM in the extra folder the player keeps installs from there and stays where it is. */
    char extra[FIXTURE_PATH];
    user_folder(user, "extra");
    join_path(extra, g_work, "library");
    CHECK(mkdir(extra, 0755) == 0);
    join_path(path, extra, "good.z64");
    write_file(path, rom, TINY_ROM);
    CHECK(inst_inbox_has_pending(user, extra, importer, 1) && inst_inbox_pending_roms(user, extra, importer, 1) == 1);
    CHECK(inst_inbox_process(user, extra, importer, 1, nullptr, nullptr, &r) == 0);
    CHECK(r.installed_count == 1 && has(user, "games/edges/edge.pk3") && !has(user, "roms/good.z64"));
    CHECK(exists(path) && !inst_inbox_has_pending(user, extra, importer, 1));
    CHECK(inst_inbox_pending_roms(user, extra, importer, 1) == 0);
}

/* An importer whose extraction fails: the dropped file stays where the player put it. */
static bool yes(const char *path, void **media, char *id, size_t id_cap, char *label, size_t label_cap, char *err,
                size_t err_cap, void *ctx) {
    (void)path, (void)media, (void)err, (void)err_cap, (void)ctx;
    Test_Text(id, id_cap, "fake");
    Test_Text(label, label_cap, "Fake");
    return true;
}

static int extract(const void *media, const char *user, InstImportProgressFn cb, void *cb_ctx,
                   char *out, size_t out_cap, char *err, size_t err_cap, void *ctx) {
    (void)media, (void)user, (void)cb, (void)cb_ctx, (void)out, (void)out_cap, (void)ctx;
    Test_Text(err, err_cap, "disk full");
    return -1;
}

static size_t alone(const char *id, void *ctx) {
    (void)id, (void)ctx;
    return 0;
}

static bool never_kept(const char *user, const char *id, void *ctx) {
    (void)user, (void)id, (void)ctx;
    return false;
}

static void failing_importer(void) {
    char user[FIXTURE_PATH];
    static InstInboxResult r;
    user_folder(user, "failing");
    drop(user, "roms/keep.z64", "keep", 4);
    const InstPackImporter fake = {.game_id = "fake",
                                     .display_name = "Fake",
                                     .identify = yes,
                                     .extract_pk3 = extract,
                                     .rank = alone,
                                     .keeps_pack = never_kept};
    CHECK(inst_inbox_process(user, nullptr, &fake, 1, nullptr, nullptr, &r) == -1);
    CHECK(r.io_error && !strcmp(r.error, "disk full") && has(user, "roms/keep.z64"));
    CHECK(!has(user, "games/fake/fake.pk3"));
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    remove_work(argv[1]);
    CHECK(mkdir(argv[1], 0755) == 0);
    Test_Text(g_work, sizeof g_work, "%s", argv[1]);

    static uint8_t rom[TINY_ROM];
    static char sha1[41], sha256[65];
    rom_bytes(rom, "NEDE");
    inst_sha1(rom, TINY_ROM, sha1);
    Com_SHA256(rom, TINY_ROM, sha256);
    static InstDump dump = {"edge", "Edge", "NEDE", 0, sha256, sha1, TINY_ROM, true};
    static const InstGame game = {.game = "edges",
                                  .game_id = "edges",
                                  .title = "Edges",
                                  .product = "Edges",
                                  .package = "edges",
                                  .user_dir = "edges",
                                  .version = "edges 1.0.0 g0",
                                  .dumps = &dump,
                                  .dump_count = 1};
    const InstPackImporter importer = inst_ragewars_importer(&game);
    CHECK(!strcmp(importer.game_id, "edges") && !strcmp(importer.display_name, "Edges"));
    CHECK(!strcmp(inst_ragewars_importer(nullptr).game_id, "ragewars"));

    scanning(&importer);
    validation();
    staging();
    arguments(&importer);
    controller_paks(&importer);
    rejected_roms(&importer);
    more_than_reported(&importer);
    install(&importer, rom);
    failing_importer();
    remove_work(g_work);
    puts("packaging edges inbox: PASS");
    return 0;
}
