/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One digest of status codes and parsed fields per scenario, on a heap filled with 0xA5 and again
 * with 0x5A. Two processes are compared by CTest entries:
 *   run <fill> <file>          prints and writes the digests of one process
 *   check <file a5> <file 5a>  compares what they wrote */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_fresh.h"
#include "assets/pack_level.h"
#include "assets/pack_model.h"
#include "fixtures.h"
#include "support.h"

/* Status and fields of one model file, the out struct filled with junk before the load. */
static uint64_t model_digest(uint64_t hash, const uint8_t *bytes, size_t size, size_t fail_at,
                             int fill) {
    const MemFile files[] = {{"m.glb", bytes, size}};
    MemVfs vfs = {MEM_VFS_MAGIC, files, 1, nullptr};
    Pack_Model model;
    memset(&model, fill, sizeof model);
    Heap_FailAt(fail_at);
    const int status = Pack_ModelLoadPath(Mem_Handle(&vfs), "m.glb", &model);
    Heap_FailAt(0);
    hash = Digest_Bytes(hash, &status, sizeof status);
    hash = Fx_ModelDigest(hash, &model);
    Pack_ModelFree(&model);
    return hash;
}

static uint64_t level_digest(uint64_t hash, const char *json, int fill) {
    uint8_t glb[FX_GLB_CAP];
    const size_t glb_size = Fx_Model(glb);
    const MemFile files[] = {{"levels/0001/level.json", json, strlen(json)},
                             {"levels/0001/level.glb", glb, glb_size},
                             {"levels/0001/cols.bin", "columns", 7},
                             {"levels/0001/empty.bin", "", 0}};
    MemVfs vfs = {MEM_VFS_MAGIC, files, 4, nullptr};
    Pack_Level level;
    memset(&level, fill, sizeof level);
    const int status = Pack_LevelOpen(Mem_Handle(&vfs), 1, &level);
    hash = Digest_Bytes(hash, &status, sizeof status);
    hash = Digest_Bytes(hash, &level.id, sizeof level.id);
    hash = Digest_Bytes(hash, &level.section_count, sizeof level.section_count);
    hash = Fx_ModelDigest(hash, &level.geometry);
    for (size_t i = 0; i < level.section_count; ++i) {
        const Pack_LevelSectionData *section = &level.sections[i];
        /* The whole name array: bytes past the end of the name must not be heap junk either. */
        hash = Digest_Bytes(hash, section->name, sizeof section->name);
        hash = Digest_Bytes(hash, &section->size, sizeof section->size);
        hash = Digest_Bytes(hash, section->bytes, section->size);
    }
    Pack_LevelClose(&level);
    return hash;
}

enum { SCENARIOS = 5 };
static const char *const NAMES[SCENARIOS] = {"model", "model-corrupt", "model-truncated",
                                             "model-out-of-memory", "level"};

static void matrix(int fill, uint64_t out[static SCENARIOS]) {
    Heap_Fill(fill);
    Stderr_Mute(true);
    for (int i = 0; i < SCENARIOS; ++i)
        out[i] = DIGEST_SEED;
    uint8_t file[FX_GLB_CAP];
    const size_t size = Fx_Model(file);
    out[0] = model_digest(out[0], file, size, 0, fill);
    for (size_t i = 0; i < size; i += 3u) {
        file[i] ^= 0xFFu;
        out[1] = model_digest(out[1], file, size, 0, fill);
        file[i] ^= 0xFFu;
    }
    for (size_t n = 0; n < size; n += 7u)
        out[2] = model_digest(out[2], file, n, 0, fill);
    for (size_t nth = 1; nth <= 80; ++nth)
        out[3] = model_digest(out[3], file, size, nth, fill);
    static const char *const levels[] = {
        "{\"id\":1,\"geometry\":\"levels/0001/level.glb\",\"sections\":[\"cols\",\"empty\"]}",
        "{\"id\":1,\"sections\":[\"empty\",\"cols\"]}",
        "{\"id\":1,\"sections\":[\"cols\",\"gone\"]}",
        "{\"id\":1,\"sections\":[\"cols\",\"cols\"]}",
        "{\"id\":2,\"sections\":[]}",
    };
    for (size_t i = 0; i < sizeof levels / sizeof *levels; ++i)
        out[4] = level_digest(out[4], levels[i], fill);
    Stderr_Mute(false);
    Heap_Fill(-1);
}

int main(int argc, char **argv) {
    uint64_t first[SCENARIOS] = {0}, second[SCENARIOS] = {0};
    if (argc == 4 && strcmp(argv[1], "run") == 0) {
        matrix((int)strtol(argv[2], nullptr, 16), first);
        for (int i = 0; i < SCENARIOS; ++i)
            (void)printf("%s %016" PRIx64 "\n", NAMES[i], first[i]);
        Test_FreshWrite(argv[3], first, sizeof first);
        return Check_Result();
    }
    if (argc == 4 && strcmp(argv[1], "check") == 0) {
        Test_FreshRead(argv[2], first, sizeof first);
        Test_FreshRead(argv[3], second, sizeof second);
        for (int i = 0; i < SCENARIOS; ++i) {
            if (first[i] != second[i])
                (void)fprintf(stderr, "%s differs between processes\n", NAMES[i]);
            CHECK(first[i] != 0 && first[i] == second[i]);
        }
        return Check_Result();
    }
    CHECK(argc == 1);
    /* The fill must reach the heap, or equal digests would prove nothing. */
    Heap_Fill(0xA5);
    uint8_t filled[64];
    memset(filled, 0xA5, sizeof filled);
    uint8_t *probe = malloc(sizeof filled);
    CHECK(probe && Digest_Bytes(DIGEST_SEED, probe, sizeof filled) ==
                       Digest_Bytes(DIGEST_SEED, filled, sizeof filled));
    free(probe);
    const long before = Heap_Live();
    matrix(0xA5, first);
    matrix(0x5A, second);
    for (int i = 0; i < SCENARIOS; ++i) {
        if (first[i] != second[i])
            (void)fprintf(stderr, "%s differs between heap fills\n", NAMES[i]);
        CHECK(first[i] == second[i]);
    }
    CHECK(Heap_Live() == before);
    return Check_Result();
}
