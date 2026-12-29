/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The same refusals and installs in two fresh folders, with the stack, the heap and every out
 * parameter poisoned with 0xA5 and then 0x5A: statuses and messages must match. usage:
 * test_determinism WORK_DIR */
#include "packaging/native/inst_import.h"
#include "packaging/native/inst_inbox.h"
#include "support.h"

#include <errno.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

static uint8_t plain[ROM_BYTES];
static InstDump dumps[1];
static const InstGame game = {.game = "monkeywars",
                              .game_id = "ragewars",
                              .title = "Synthetic Game",
                              .product = "MonkeyWars",
                              .version = "monkeywars 0.0.0 test",
                              .dumps = dumps,
                              .dump_count = 1};

typedef struct {
    char text[16384];
    size_t length;
    char root[INST_PATH];
    int poison;
} Transcript;

__attribute__((noinline)) static void poison_stack(int byte) {
    volatile uint8_t pad[96 * 1024];
    for (size_t i = 0; i < sizeof pad; ++i)
        pad[i] = (uint8_t)byte;
}

/* One line of the run, with the run's own folder written as $ so both runs compare. */
static void note(Transcript *t, const char *what, long long value, const char *message) {
    char clean[1024];
    size_t n = 0;
    const size_t root = strlen(t->root);
    for (const char *p = message; *p && n + 1 < sizeof clean;) {
        if (!strncmp(p, t->root, root)) {
            clean[n++] = '$';
            p += root;
        } else {
            clean[n++] = *p++;
        }
    }
    clean[n] = '\0';
    const int wrote = snprintf(t->text + t->length, sizeof t->text - t->length, "%s %lld %s\n",
                               what, value, clean);
    CHECK(wrote > 0 && (size_t)wrote < sizeof t->text - t->length);
    t->length += (size_t)wrote;
    poison_stack(t->poison);
}

static void rom_step(Transcript *t, const char *name, const void *bytes, size_t size) {
    const char *path = path_of("%s/%s", t->root, name);
    spill(path, bytes, size);
    InstRom rom;
    memset(&rom, t->poison, sizeof rom);
    poison_stack(t->poison);
    const InstRomClass kind = inst_rom_load(&rom, &game, path);
    note(t, name, kind, rom.message);
    note(t, "size", (long long)rom.size, kind == INST_ROM_SUPPORTED ? rom.sha256 : "");
    inst_rom_free(&rom);
}

static void run(Transcript *t) {
#ifdef __GLIBC__
    (void)mallopt(M_PERTURB, t->poison);
#endif
    char user[INST_PATH], err[512];
    memset(user, t->poison, sizeof user);
    note(t, "user_dir", inst_user_dir(user, sizeof user, path_of("%s/user//", t->root), NULL),
         user);
    note(t, "prepare", inst_user_prepare_game(user, "ragewars"), "");

    uint8_t swapped[ROM_BYTES];
    rom_to_v64(swapped, plain, sizeof plain);
    rom_step(t, "good.v64", swapped, sizeof swapped);
    rom_step(t, "cut.z64", plain, sizeof plain / 2);
    rom_step(t, "words.z64", "only words", 10);
    rom_step(t, "broken.zip", "PK\3\4junk", 8);

    static InstAssets assets;
    memset(&assets, t->poison, sizeof assets);
    poison_stack(t->poison);
    note(t, "check", inst_assets_check(&assets, &game, user, NULL), assets.message);

    InstRom rom;
    memset(&rom, t->poison, sizeof rom);
    CHECK(inst_rom_load(&rom, &game, path_of("%s/good.v64", t->root)) == INST_ROM_SUPPORTED);
    memset(err, t->poison, sizeof err);
    const int extracted = inst_assets_extract_pk3(&game, user, &rom, NULL, NULL, NULL, NULL, 0, err, sizeof err);
    note(t, "extract", extracted, extracted ? err : "");

    static const InstPackSlice slices[] = {
        {"audio", 0x100, 0x100}, {"graphics", 0x200, 0x100}, {"world", 0x300, 0x100}};
    InstDump facts = dumps[0];
    facts.id = "us-rev1";
    rom.dump = &facts;
    const InstImportManifest none = {0};
    InstImportCounts counts;
    memset(&counts, t->poison, sizeof counts);
    memset(err, t->poison, sizeof err);
    errno = 0;
    note(t, "import",
         inst_import_media_pk3(&rom, rom.bytes, slices, 3, &none,
                               path_of("%s/refused.pk3", t->root), NULL, NULL, &counts, err,
                               sizeof err),
         err);
    note(t, "errno", errno, "");
    note(t, "sounds", (long long)counts.sounds, "");
    note(t, "songs", (long long)counts.songs, "");
    note(t, "images", (long long)counts.images, "");
    note(t, "problems", (long long)counts.problems, "");
    inst_rom_free(&rom);

    spill_text(path_of("%s/roms/junk.z64", user), "junk");
    spill(path_of("%s/roms/plain.z64", user), plain, sizeof plain);
    static InstInboxResult result;
    memset(&result, t->poison, sizeof result);
    const MoTechPackImporter importer = inst_ragewars_importer(&game);
    poison_stack(t->poison);
    note(t, "inbox", inst_inbox_process(user, NULL, &importer, 1, NULL, NULL, &result), "");
    note(t, "found", (long long)result.candidates_found, "");
    /* The pack was extracted above, so the inbox keeps it. */
    CHECK(result.rejected_count == 1 && !result.installed_count && result.current_count == 1);
    note(t, "rejected", (long long)result.rejected_count, result.rejected[0].reason);
    note(t, "rejected_path", 0, result.rejected[0].rejected_path);
    note(t, "current", (long long)result.current_count, "");

    memset(&assets, t->poison, sizeof assets);
    poison_stack(t->poison);
    note(t, "check_installed", inst_assets_check(&assets, &game, user, NULL), assets.message);
    note(t, "cart", assets.predistributed, assets.cart);
    spill_text(path_of("%s/games/ragewars/plain.pk3", user), "cut");
    memset(&assets, t->poison, sizeof assets);
    poison_stack(t->poison);
    note(t, "check_damaged", inst_assets_check(&assets, &game, user, NULL), assets.message);
}

int main(int argc, char **argv) {
    work_open(argc, argv, "determinism");
    static RomHashes hashes;
    rom_fill(plain, sizeof plain, "NRWE", 1);
    dumps[0] = rom_dump("plain", plain, sizeof plain, true, &hashes);

    static Transcript runs[2];
    runs[0].poison = 0xA5;
    runs[1].poison = 0x5A;
    for (size_t i = 0; i < 2; ++i) {
        CHECK(snprintf(runs[i].root, sizeof runs[i].root, "%s/run%zu", work, i) <
              (int)sizeof runs[i].root);
        (void)folder(runs[i].root);
        run(&runs[i]);
    }
    if (strcmp(runs[0].text, runs[1].text) != 0)
        (void)fprintf(stderr, "--- 0xA5\n%s--- 0x5A\n%s", runs[0].text, runs[1].text);
    CHECK(strcmp(runs[0].text, runs[1].text) == 0);
    work_close();
    return 0;
}
