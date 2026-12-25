/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The setup callbacks of inst_shimmy.c: media validation, the ROM inbox stage and binary placement,
 * over synthetic cartridges. This file supplies inst_game, so its dump rows are the hashes of the
 * cartridges made here. usage: test_desktop WORK_DIR */
#include "packaging/native/inst_layout.h"
#include "packaging/native/inst_shimmy.h"
#include "support.h"

static InstDump dumps[3];
const InstGame inst_game = {.game = "monkeywars",
                            .game_id = "ragewars",
                            .title = "Synthetic Game",
                            .product = "MonkeyWars",
                            .package = "monkeywars",
                            .user_dir = "MonkeyWars",
                            .version = "monkeywars 0.0.0 test",
                            .dumps = dumps,
                            .dump_count = sizeof dumps / sizeof dumps[0]};

static uint8_t first[ROM_BYTES], second[ROM_BYTES], unlaid[ROM_BYTES];

static void make_cartridges(void) {
    static RomHashes hashes[3];
    rom_fill(first, sizeof first, "NRWE", 1);
    rom_fill(second, sizeof second, "NRWP", 2);
    rom_fill(unlaid, sizeof unlaid, "NRWE", 3);
    dumps[0] = rom_dump("us-rev1", first, sizeof first, true, &hashes[0]);
    dumps[1] = rom_dump("eu", second, sizeof second, false, &hashes[1]);
    dumps[2] = rom_dump("no-recipe", unlaid, sizeof unlaid, true, &hashes[2]);
}

static bool validate(const char *path, char *key, char *err) {
    char label[64] = "";
    return inst_shimmy_validate_media(path, key, 64, label, sizeof label, err, 1024, NULL);
}

static void media_validation(void) {
    char key[64] = "", err[1024] = "";
    const char *good = path_of("%s/first.z64", work);
    spill(good, first, sizeof first);
    CHECK(validate(good, key, err) && !strcmp(key, "us-rev1"));
    const char *other = path_of("%s/second.z64", work);
    spill(other, second, sizeof second);
    CHECK(validate(other, key, err) && !strcmp(key, "eu"));

    const char *no_recipe = path_of("%s/unlaid.z64", work);
    spill(no_recipe, unlaid, sizeof unlaid);
    CHECK(!validate(no_recipe, key, err));
    CHECK(!strcmp(err, "unlaid.z64 is not a supported ROM. Select a different version."));

    CHECK(!validate(path_of("%s/absent.z64", work), key, err));
    CHECK(strstr(err, "absent.z64 is not a supported ROM. Could not read") != NULL);

    const char *cut = path_of("%s/cut.z64", work);
    spill(cut, first, sizeof first / 2);
    CHECK(!validate(cut, key, err) && strstr(err, "truncated") != NULL);

    const char *corrupt = path_of("%s/corrupt.z64", work);
    uint8_t flipped[ROM_BYTES];
    memcpy(flipped, first, sizeof flipped);
    flipped[0x100] ^= 1u;
    spill(corrupt, flipped, sizeof flipped);
    CHECK(!validate(corrupt, key, err) &&
          strstr(err, "does not match any known good dump") != NULL);

    const char *text = path_of("%s/notes.z64", work);
    spill_text(
        text,
        "not a cartridge at all, only words that fill more than sixty four bytes of a file\n");
    CHECK(!validate(text, key, err) && strstr(err, "not a Nintendo 64 ROM") != NULL);
}

static int progress_calls, progress_last;

static void progress(int percent, const char *stage, void *context) {
    (void)context;
    CHECK(stage != NULL && percent >= progress_last && percent <= 100);
    progress_last = percent;
    progress_calls++;
}

static bool lay(const char *const *paths, size_t count, const char *stage, char *err) {
    err[0] = '\0';
    progress_calls = progress_last = 0;
    return inst_shimmy_extract_media_set(paths, count, stage, progress, NULL, err, 1024, NULL);
}

static void media_set(void) {
    char err[1024];
    uint8_t swapped[ROM_BYTES];
    rom_to_v64(swapped, first, sizeof first);
    const char *swapped_path = path_of("%s/first.v64", work);
    spill(swapped_path, swapped, sizeof swapped);

    const char *paths[INST_LAYOUT_LIMIT + 1];
    for (size_t i = 0; i <= INST_LAYOUT_LIMIT; ++i)
        paths[i] = path_of("%s/first.z64", work);
    paths[0] = swapped_path;
    paths[2] = path_of("%s/second.z64", work);

    const char *stage = path_of("%s/stage", work);
    CHECK(lay(paths, 3, stage, err));
    CHECK(progress_calls == 3 && progress_last == 100);
    CHECK(entries(path_of("%s/roms", stage)) == 2);
    CHECK(holds(path_of("%s/roms/us-rev1.z64", stage), first,
                sizeof first)); /* normalised from v64 */
    CHECK(holds(path_of("%s/roms/eu.z64", stage), second, sizeof second));
    CHECK(lay(paths, 3, stage, err)); /* laid again over itself */
    CHECK(entries(path_of("%s/roms", stage)) == 2);

    CHECK(!lay(paths, 0, stage, err) && strstr(err, "Choose between") != NULL);
    CHECK(!lay(paths, INST_LAYOUT_LIMIT + 1, stage, err) && strstr(err, "Choose between") != NULL);

    paths[1] = path_of("%s/corrupt.z64", work);
    const char *partial = path_of("%s/partial", work);
    CHECK(!lay(paths, 3, partial, err) && strstr(err, "corrupt.z64") != NULL);
    CHECK(entries(path_of("%s/roms", partial)) ==
          1); /* what was laid before the refusal, whole and no temporary */
    CHECK(holds(path_of("%s/roms/us-rev1.z64", partial), first, sizeof first));

    const char *file = path_of("%s/stage_is_a_file", work);
    spill_text(file, "x");
    CHECK(!lay(paths, 1, file, err) && err[0] != '\0');

    static char deep[INST_PATH + 32];
    memset(deep, 'd', sizeof deep - 1);
    CHECK(!lay(paths, 1, deep, err) && strstr(err, "Cannot prepare the ROM inbox") != NULL);

    const char *taken = path_of("%s/taken", work);
    folder(taken);
    folder(path_of("%s/roms", taken));
    folder(path_of("%s/roms/us-rev1.z64", taken));
    CHECK(!lay(paths, 1, taken, err) && strstr(err, "Cannot write") != NULL);
    CHECK(entries(path_of("%s/roms", taken)) == 1);
}

static const uint8_t program[] = "synthetic program bytes";
static const uint8_t settings[] = "seta synthetic 1\n";
static const uint8_t driver[] = "synthetic driver";

static bool install(const InstShimmyPayload *payload, const char *dir, char *err) {
    static const ShimmyGameDescriptor desc = {.id = "monkeywars", .executable_name = "monkeywars"};
    err[0] = '\0';
    return inst_shimmy_install_binary(&desc, dir, "us-rev1", err, 1024, (void *)payload);
}

static void binary_placement(void) {
    char err[1024];
    const InstShimmyFile software[] = {{"driver.so", driver, sizeof driver}};
    InstShimmyPayload payload = {.game = program,
                                 .game_size = sizeof program,
                                 .defaults = settings,
                                 .defaults_size = sizeof settings,
                                 .software = software,
                                 .software_count = 1};
    const char *dir = folder(path_of("%s/install", work));
    CHECK(!install(NULL, dir, err) && strstr(err, "carries no game program") != NULL);
    InstShimmyPayload empty = payload;
    empty.game_size = 0;
    CHECK(!install(&empty, dir, err));
    CHECK(entries(dir) == 0);

    CHECK(install(&payload, dir, err));
    CHECK(holds(path_of("%s/monkeywars", dir), program, sizeof program));
    CHECK(holds(path_of("%s/default.cfg", dir), settings, sizeof settings));
    CHECK(holds(path_of("%s/software/driver.so", dir), driver, sizeof driver));
    struct stat st;
    CHECK(stat(path_of("%s/monkeywars", dir), &st) == 0 && ((unsigned)st.st_mode & 0777U) == 0755U);
    CHECK(stat(path_of("%s/default.cfg", dir), &st) == 0 && ((unsigned)st.st_mode & 0111U) == 0U);
    CHECK(install(&payload, dir, err)); /* an upgrade over itself */
    CHECK(entries(dir) == 3 && entries(path_of("%s/software", dir)) == 1);

    CHECK(!install(&payload, path_of("%s/no_such_folder", work), err) &&
          strstr(err, "Cannot write") != NULL);
    CHECK(!exists(path_of("%s/no_such_folder", work)));

    static char component[301];
    memset(component, 'd', sizeof component - 1);
    CHECK(!install(&payload, path_of("%s/%s", work, component), err) &&
          strstr(err, "Cannot write") != NULL);
    CHECK(!install(&payload, "", err) && err[0] != '\0');

    const char *blocked = folder(path_of("%s/blocked", work));
    spill_text(path_of("%s/software", blocked), "x");
    CHECK(!install(&payload, blocked, err) && err[0] != '\0');
    CHECK(holds(path_of("%s/software", blocked), "x", 1));

    static char name[INST_PATH];
    memset(name, 'n', sizeof name - 1);
    const InstShimmyFile oversized[] = {{name, driver, sizeof driver}};
    payload.software = oversized;
    CHECK(!install(&payload, dir, err) && strstr(err, "Install folder path too long") != NULL);

    payload.defaults = NULL;
    payload.software_count = 0;
    const char *bare = folder(path_of("%s/bare", work));
    CHECK(install(&payload, bare, err) && entries(bare) == 1);
}

int main(int argc, char **argv) {
    work_open(argc, argv, "desktop");
    make_cartridges();
    media_validation();
    media_set();
    binary_placement();
    work_close();
    return 0;
}
