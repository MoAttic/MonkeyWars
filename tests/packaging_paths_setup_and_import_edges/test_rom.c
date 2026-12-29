/* SPDX-License-Identifier: GPL-3.0-or-later */
/* inst_rom.c and inst_import.c refusals: unreadable, truncated, corrupt and unrecognized
 * cartridges, and imports that fail without leaving a partial pack or scratch folder. usage:
 * test_rom WORK_DIR */
#include "packaging/native/inst_import.h"
#include "packaging/native/inst_zip.h"
#include "support.h"

#include <errno.h>

static uint8_t image[ROM_BYTES];
static InstDump dumps[1];
static const InstGame game = {.game = "monkeywars",
                              .game_id = "ragewars",
                              .title = "Synthetic Game",
                              .product = "MonkeyWars",
                              .dumps = dumps,
                              .dump_count = 1};

static InstRomClass load(const char *path, const char *expect) {
    InstRom rom;
    memset(&rom, 0xA5, sizeof rom);
    const InstRomClass kind = inst_rom_load(&rom, &game, path);
    CHECK(rom.kind == kind);
    CHECK(!expect || strstr(rom.message, expect) != NULL);
    inst_rom_free(&rom);
    CHECK(rom.bytes == NULL && rom.size == 0);
    inst_rom_free(&rom); /* a second teardown is harmless */
    return kind;
}

static const char *fixture(const char *name, const void *bytes, size_t size) {
    const char *path = path_of("%s/%s", work, name);
    spill(path, bytes, size);
    return path;
}

static int failing_stat(int fd, struct stat *st) {
    (void)fd, (void)st;
    errno = EIO;
    return -1;
}

static const char *zip_of(const char *name, const char *const *names, size_t count) {
    const char *path = path_of("%s/%s", work, name);
    char err[128] = "";
    InstZipWriter *writer = inst_zip_writer_create(path, err, sizeof err);
    CHECK(writer != NULL);
    for (size_t i = 0; i < count; ++i)
        CHECK(inst_zip_writer_add(writer, names[i], image, sizeof image) == 0);
    CHECK(inst_zip_writer_finish(writer, err, sizeof err) == 0);
    return path;
}

static void refused_roms(void) {
    CHECK(load(path_of("%s/absent.z64", work), "Could not read") == INST_ROM_IO);
    CHECK(load(work, "regular file") == INST_ROM_IO);
    const char *pipe_path = path_of("%s/pipe.z64", work);
    CHECK(mkfifo(pipe_path, 0600) == 0);
    CHECK(load(pipe_path, "regular file") == INST_ROM_IO);
    const char *huge = fixture("huge.z64", "", 0);
    CHECK(truncate(huge, (off_t)INST_ROM_LIMIT + 1) == 0);
    CHECK(load(huge, "too large") == INST_ROM_TOO_LARGE);

    CHECK(load(fixture("empty.z64", "", 0), "not a Nintendo 64 ROM") == INST_ROM_NOT_ROM);
    CHECK(load(fixture("short.z64", image, 0x3F), "Unknown ROM short.z64") == INST_ROM_NOT_ROM);
    uint8_t swapped[ROM_BYTES];
    rom_to_v64(swapped, image, sizeof image);
    CHECK(load(fixture("odd.v64", swapped, sizeof swapped - 1), "size does not fit") ==
          INST_ROM_NOT_ROM);
    CHECK(load(fixture("good.v64", swapped, sizeof swapped), NULL) == INST_ROM_SUPPORTED);
    CHECK(load(fixture("cut.z64", image, sizeof image / 2), "truncated") == INST_ROM_BAD_DUMP);
    uint8_t other[ROM_BYTES];
    rom_fill(other, sizeof other, "NABE", 9);
    CHECK(load(fixture("other.z64", other, sizeof other), "it is not Synthetic Game") ==
          INST_ROM_OTHER_GAME);

    CHECK(load(fixture("seven.z64", "7z\xBC\xAF----", 8), "compressed archive") ==
          INST_ROM_ARCHIVE);
    static const uint8_t empty_zip[22] = {'P', 'K', 5, 6};
    CHECK(load(fixture("empty.zip", empty_zip, sizeof empty_zip), "holds no files") ==
          INST_ROM_ARCHIVE);
    CHECK(load(fixture("broken.zip", "PK\3\4junk", 8), "damaged zip") == INST_ROM_ARCHIVE);
    static const char *const two[] = {"a.z64", "b.z64"};
    CHECK(load(zip_of("two.zip", two, 2), "holds 2 files") == INST_ROM_ARCHIVE);
    static const char *const one[] = {"__MACOSX/a", "rom.z64"};
    CHECK(load(zip_of("one.zip", one, 2), NULL) == INST_ROM_SUPPORTED);

    InstRom rom;
    CHECK(inst_rom_test_load(&rom, &game, fixture("good.z64", image, sizeof image), failing_stat) ==
          INST_ROM_IO);
    CHECK(rom.bytes == NULL);
    inst_rom_free(&rom);
    inst_rom_free(NULL);
}

static void refused_imports(void) {
    const char *dir = folder(path_of("%s/import", work));
    const char *pk3 = path_of("%s/out.pk3", dir);
    const InstPackSlice good[] = {
        {"audio", 0x100, 0x100}, {"graphics", 0x200, 0x100}, {"world", 0x300, 0x100}};
    const InstPackSlice past[] = {
        {"audio", 0x100, 0x100}, {"graphics", 0x200, 0x100}, {"world", 0x300, ROM_BYTES}};
    InstDump facts = dumps[0];
    facts.id = "us-rev1"; /* the text facts of the importer are looked up by cartridge id */
    InstRom rom = {
        .kind = INST_ROM_SUPPORTED, .bytes = image, .size = sizeof image, .dump = &facts};
    const InstImportManifest none = {0}, index = {.text = "{}", .size = 2};
    InstImportCounts counts;
    char err[512];

    errno = 0;
    CHECK(inst_import_media_pk3(NULL, image, good, 3, &none, pk3, NULL, NULL, &counts, err,
                                sizeof err) == -1);
    CHECK(errno == EINVAL && !strcmp(err, "invalid ROM slices"));
    CHECK(inst_import_media_pk3(&rom, image, good, 2, &none, pk3, NULL, NULL, NULL, err,
                                sizeof err) == -1);
    CHECK(inst_import_media_pk3(&rom, image, past, 3, &none, pk3, NULL, NULL, NULL, err,
                                sizeof err) == -1);
    CHECK(inst_import_media_pk3(&rom, NULL, good, 3, &none, pk3, NULL, NULL, NULL, NULL, 0) ==
          -1);

    static char deep[INST_PATH];
    memset(deep, 'p', sizeof deep - 3);
    errno = 0;
    CHECK(inst_import_media_pk3(&rom, image, good, 3, &none, deep, NULL, NULL, NULL, err,
                                sizeof err) == -1);
    CHECK(errno == ENAMETOOLONG);

    CHECK(inst_import_media_pk3(&rom, image, good, 3, &none, path_of("%s/no/parent.pk3", dir),
                                NULL, NULL, NULL, err, sizeof err) == -1);
    CHECK(strstr(err, "cannot create scratch dir") != NULL);
    CHECK(entries(dir) == 0);

    const char *occupied = folder(path_of("%s/occupied.pk3", dir));
    CHECK(inst_import_media_pk3(&rom, image, good, 3, &none, occupied, NULL, NULL, NULL, err,
                                sizeof err) == -1);
    CHECK(strstr(err, "cannot create pk3") != NULL);
    CHECK(entries(dir) == 1 && entries(occupied) == 0);
    CHECK(rmdir(occupied) == 0);

    for (int round = 0; round < 2;
         ++round) { /* garbage sections, twice over the same output path */
        errno = 0;
        CHECK(inst_import_media_pk3(&rom, image, good, 3, &index, pk3, NULL, NULL, &counts, err,
                                    sizeof err) == -1);
        CHECK(errno == EILSEQ && strstr(err, "ROM extraction failed") != NULL);
        CHECK(counts.sounds == 0 && counts.songs == 0);
        CHECK(entries(dir) == 0); /* no pack, no temporary, no scratch folder */
    }

    errno = 0;
    CHECK(inst_import_audio(&rom, good, 3, dir, &counts) == -1 && errno == EILSEQ);
    CHECK(inst_import_audio(&rom, good, 3, NULL, NULL) == -1 && errno == EINVAL);
    CHECK(inst_import_audio(&rom, good + 1, 2, dir, NULL) == -1 && errno == EINVAL);
    CHECK(entries(dir) == 0);
}

static void expect_invalid(const char *path, const char *reason, size_t problems) {
    char err[512] = "";
    InstImportCounts counts = {0};
    errno = 0;
    CHECK(inst_import_validate_pk3(path, NULL, NULL, &counts, err, sizeof err) == -1);
    CHECK(errno == EBADMSG && strstr(err, reason) != NULL && counts.problems == problems);
}

static void refused_packs(void) {
    expect_invalid(path_of("%s/absent.pk3", work), "cannot open pk3", 0);
    expect_invalid(fixture("garbage.pk3", image, sizeof image), "cannot open pk3", 0);
    static const char *const retained[] = {"rom.z64"};
    expect_invalid(zip_of("retained.pk3", retained, 1), "must not retain rom.z64", 0);
    static const char *const unknown[] = {"secret.exe", "textures/ui/noise.png"};
    expect_invalid(zip_of("unknown.pk3", unknown, 2), "2 pack entries failed validation", 2);
    CHECK(inst_import_classify_path(NULL) == 0 && inst_import_classify_path("../pack.json") == 0);
    inst_zip_writer_abort(NULL);
    inst_zip_close(NULL);
}

int main(int argc, char **argv) {
    work_open(argc, argv, "rom");
    static RomHashes hashes;
    rom_fill(image, sizeof image, "NRWE", 1);
    dumps[0] = rom_dump("fake", image, sizeof image, true, &hashes);
    refused_roms();
    refused_imports();
    refused_packs();
    work_close();
    return 0;
}
