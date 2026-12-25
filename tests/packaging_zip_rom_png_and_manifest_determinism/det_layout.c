/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A pack of made-up slices, its pack.json and its verification (inst.h), then the packs folder of
 * inst_layout.h. A pack of the game's own recipe needs the real ROM, so only the refusals and the
 * clean up of inst_layout_apply run here. */
#include "det.h"
#include "packaging/native/inst_layout.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define IMAGE 4096u

static uint8_t image[IMAGE];
static const InstPackSlice slices[] = {
    {"head", 0, 1024}, {"body", 1024, 2000}, {"tail", 3500, 596}};

#define SLICES (sizeof slices / sizeof slices[0])

static InstPack *open_pack(const InstFile *files) {
    det_poison_stack();
    return inst_pack_open(det_path("stage"), slices, files, SLICES);
}

static void expect_damaged(const InstFile *files) {
    InstPack *pack = open_pack(files);
    CHECK(pack == NULL);
}

static void pack_of_slices(void) {
    static const InstDump dump = {"syn", "Synthetic", "NZZE", 0, "", "", IMAGE, true};
    for (size_t i = 0; i < IMAGE; ++i)
        image[i] = (uint8_t)(i * 29u + (i >> 7u));
    const InstRom rom = {.kind = INST_ROM_SUPPORTED, .bytes = image, .size = IMAGE, .dump = &dump};
    CHECK(mkdir(det_path("stage"), 0755) == 0);
    InstFile files[SLICES];
    memset(files, det_fill(), sizeof files);
    det_poison_stack();
    CHECK(inst_pack_extract_slices(&rom, det_path("stage"), slices, SLICES, files) == 0);

    InstManifest manifest;
    memset(&manifest, det_fill(), sizeof manifest);
    manifest = (InstManifest){.format = INST_FORMAT, .file_count = SLICES};
    memcpy(manifest.game, "syn", 4);
    memcpy(manifest.dump, "syn", 4);
    memset(manifest.dump_sha256, '0', 64);
    for (size_t i = 0; i < SLICES; ++i) {
        CHECK(strcmp(files[i].path, slices[i].name) == 0 && files[i].size == slices[i].size);
        memcpy(manifest.files[i].path, files[i].path, sizeof manifest.files[i].path);
        memcpy(manifest.files[i].sha256, files[i].sha256, sizeof manifest.files[i].sha256);
        manifest.files[i].size = files[i].size;
    }
    size_t length = 0;
    char *text = inst_manifest_text(&manifest, &length);
    CHECK(text != NULL);
    det_note("pack-manifest", text, length);
    free(text);

    InstPack *pack = open_pack(files);
    /* a desktop build reads it, but its setup lays split media packs, so this flat one is not
     * current */
    CHECK(pack != NULL && !inst_pack_current(pack));
    uint8_t got[IMAGE];
    memset(got, det_fill(), sizeof got);
    CHECK(inst_pack_read(pack, 0, got, 3024) == 0 && memcmp(got, image, 3024) == 0);
    det_note("pack-read", got, 3024);
    CHECK(inst_pack_read(pack, 3500, got, 596) == 0 && memcmp(got, image + 3500, 596) == 0);
    CHECK(inst_pack_read(pack, 3000, got, 600) == -1); /* across the gap */
    CHECK(inst_pack_read(pack, IMAGE, got, 1) == -1);
    CHECK(inst_pack_read(NULL, 0, got, 1) == -1);
    size_t offset = 0, size = 0;
    CHECK(inst_pack_range(pack, 1, &offset, &size) && offset == 1024 && size == 2000);
    CHECK(!inst_pack_range(pack, SLICES, &offset, &size));
    CHECK(inst_pack_world_ranges(pack, NULL, 0) == 0 && inst_pack_overlay_bytes(pack) == 0);
    CHECK(strcmp(inst_pack_dir(pack), det_path("stage")) == 0);
    inst_pack_close(pack);
    inst_pack_close(NULL);

    /* a changed, short, long and missing member, then a manifest that names another digest */
    static uint8_t body[2001];
    memcpy(body, image + 1024, 2000);
    body[1999] ^= 1u;
    det_write_file(det_path("stage/body"), body, 2000);
    expect_damaged(files);
    body[1999] ^= 1u;
    det_write_file(det_path("stage/body"), body, 1999);
    expect_damaged(files);
    det_write_file(det_path("stage/body"), body, 2001);
    expect_damaged(files);
    CHECK(unlink(det_path("stage/body")) == 0);
    expect_damaged(files);
    det_write_file(det_path("stage/body"), body, 2000);
    pack = open_pack(files);
    CHECK(pack != NULL);
    inst_pack_close(pack);
    files[2].sha256[0] = files[2].sha256[0] == '0' ? '1' : '0';
    expect_damaged(files);

    InstRom wrong = rom;
    wrong.size = IMAGE - 1;
    CHECK(inst_pack_extract_slices(&wrong, det_path("stage"), slices, SLICES, files) == -1);
    const InstPackSlice escape = {"../out", 0, 16};
    CHECK(inst_pack_extract_slices(&rom, det_path("stage"), &escape, 1, files) == -1);
    CHECK(!det_exists(det_path("out")));
}

static unsigned progress_calls;

static void progress(void *context, const InstDump *dump, size_t done, size_t total) {
    (void)context;
    (void)dump;
    CHECK(done <= total);
    ++progress_calls;
}

static void record(const char *text) {
    det_write_file(det_path("program/packs/ROMS"), text, strlen(text));
}

static void expect_record_refused(const char *folder, const char *text) {
    const InstDump *ids[1];
    size_t count = 9;
    record(text);
    errno = 0;
    CHECK(inst_layout_read(&inst_game, folder, ids, 1, &count) == -1 && errno == EINVAL &&
          count == 0);
}

static void packs_folder(void) {
    const InstDump *first = NULL, *second = NULL;
    for (size_t i = 0; i < inst_game.dump_count && !second; ++i)
        if (inst_ragewars_pack_supported(&inst_game.dumps[i])) {
            if (first)
                second = &inst_game.dumps[i];
            else
                first = &inst_game.dumps[i];
        }
    CHECK(first != NULL && second != NULL);
    CHECK(!inst_ragewars_pack_supported(NULL));

    char folder[DET_PATH];
    CHECK(snprintf(folder, sizeof folder, "%s", det_path("program")) > 0);
    const InstDump *ids[INST_LAYOUT_LIMIT];
    size_t count = 9;
    CHECK(inst_layout_read(&inst_game, folder, ids, INST_LAYOUT_LIMIT, &count) == 0 && count == 0);
    CHECK(!inst_layout_exists(folder) && !inst_layout_recorded(folder));
    CHECK(mkdir(folder, 0755) == 0 && mkdir(det_path("program/packs"), 0755) == 0);
    CHECK(!inst_layout_exists(folder));

    char rows[256];
    CHECK(snprintf(rows, sizeof rows, "%s\n%s\n", second->id, first->id) > 0);
    record(rows);
    CHECK(inst_layout_exists(folder) && inst_layout_recorded(folder));
    CHECK(inst_layout_read(&inst_game, folder, ids, INST_LAYOUT_LIMIT, &count) == 0);
    CHECK(count == 2 && ids[0] == second && ids[1] == first);
    expect_record_refused(folder, rows); /* more rows than room */
    expect_record_refused(folder, "no-such-rom\n");
    expect_record_refused(folder, first->id); /* no line end */
    CHECK(snprintf(rows, sizeof rows, "%s\n%s\n", first->id, first->id) > 0);
    record(rows);
    CHECK(inst_layout_read(&inst_game, folder, ids, INST_LAYOUT_LIMIT, &count) == -1 && count == 0);
    CHECK(inst_layout_open(&inst_game, folder, first) == NULL);

    /* nothing wanted: the record, a stray file and a stage leftover go, the player's files stay */
    det_write_file(det_path("program/settings.json"), "{}", 2);
    det_write_file(det_path("program/packs/stray"), "x", 1);
    CHECK(mkdir(det_path("program/packs/.stage-old"), 0755) == 0);
    det_write_file(det_path("program/packs/.stage-old/part"), "x", 1);
    InstLayoutResult result;
    char error[2 * DET_PATH];
    memset(&result, det_fill(), sizeof result);
    progress_calls = 0;
    det_poison_stack();
    CHECK(inst_layout_apply(&inst_game, folder, NULL, 0, NULL, 0, progress, NULL, &result, error,
                            sizeof error) == 0);
    CHECK(result.count == 0 && result.removed == 4 && !result.record_written &&
          progress_calls == 1);
    CHECK(!inst_layout_exists(folder) && det_exists(det_path("program/settings.json")));

    /* a wanted ROM with no pack and no image */
    const InstDump *want[] = {first, first};
    memset(&result, det_fill(), sizeof result);
    CHECK(inst_layout_apply(&inst_game, folder, want, 2, NULL, 0, NULL, NULL, &result, error,
                            sizeof error) == -1);
    CHECK(result.count == 1 && strstr(error, "no ROM was given") != NULL);
    det_note_text("no-rom", error);
    /* an image that is not the dump it claims: nothing is placed and the stage is removed */
    InstRom rom = {.kind = INST_ROM_SUPPORTED, .bytes = image, .size = IMAGE, .dump = first};
    memset(rom.sha256, '0', 64);
    memset(&result, det_fill(), sizeof result);
    CHECK(inst_layout_apply(&inst_game, folder, want, 1, &rom, 1, NULL, NULL, &result, error,
                            sizeof error) == -1);
    CHECK(strstr(error, "cannot unpack assets") != NULL);
    det_note_text("bad-rom", error);
    CHECK(!inst_layout_exists(folder) && !inst_layout_recorded(folder));

    CHECK(inst_layout_upgrade(&inst_game, folder, det_path("upgraded"), error, sizeof error) == -1);
    CHECK(!det_exists(det_path("upgraded")));
}

void det_layout_area(void) {
    pack_of_slices();
    packs_folder();
}
