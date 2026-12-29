/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Stress of the Controller Pak store and its file system: ports out of range, damaged and
 * failing files, damaged card images and a seeded run of note create, write, read, delete and
 * re-init against a model.
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_text.h"
#include "in_actions.h"
#include "in_cpak.h"
#include "in_pak.h"
#include "in_pfs.h"
#include "in_test_support.h"

enum { FILES = 16, DATA_PAGES = IN_CPAK_PAGES - IN_CPAK_FIRST_DATA_PAGE, COMPANY = 0x4131 };

typedef struct File {
    char path[64];
    uint8_t data[IN_CPAK_DEX_BYTES + 8];
    size_t size;
} File;

static File files[FILES];
static bool write_fails;
static int writes;
static MoTechCvarRegistry *registry;

/**
 * Finds a file of the test file system.
 * @param path Path.
 * @return The file, or nullptr.
 */
static File *find(const char *path) {
    for (int i = 0; i < FILES; ++i)
        if (files[i].path[0] && !strcmp(files[i].path, path))
            return &files[i];
    return nullptr;
}

/**
 * Reports what a path holds.
 * @param self Unused.
 * @param path Path.
 * @return MOTECH_FS_FILE or MOTECH_FS_MISSING.
 */
static MoTechFsKind fs_kind(void *self, const char *path) {
    (void)self;
    return find(path) ? MOTECH_FS_FILE : MOTECH_FS_MISSING;
}

/**
 * Reads a file into a heap copy.
 * @param self Unused.
 * @param path Path.
 * @param max Largest size accepted.
 * @param data Receives the copy.
 * @param size Receives the size.
 * @return MOTECH_OK or a negative status.
 */
static int fs_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    const File *file = find(path);
    if (!file)
        return MOTECH_ERR_NOT_FOUND;
    if (file->size > max)
        return MOTECH_ERR_FULL;
    uint8_t *copy = malloc(file->size + 1);
    if (!copy)
        return MOTECH_ERR_NOMEM;
    memcpy(copy, file->data, file->size);
    *data = copy;
    *size = file->size;
    return MOTECH_OK;
}

/**
 * Replaces a file, unless the test made writes fail.
 * @param self Unused.
 * @param path Path.
 * @param data Bytes.
 * @param size Number of bytes.
 * @return MOTECH_OK or a negative status.
 */
static int fs_write(void *self, const char *path, const void *data, size_t size) {
    (void)self;
    if (write_fails)
        return MOTECH_ERR_IO;
    File *file = find(path);
    for (int i = 0; !file && i < FILES; ++i)
        if (!files[i].path[0])
            file = &files[i];
    if (!file || size > sizeof file->data || strlen(path) >= sizeof file->path)
        return MOTECH_ERR_FULL;
    Test_Text(file->path, sizeof file->path, "%s", path);
    memcpy(file->data, data, size);
    file->size = size;
    ++writes;
    return MOTECH_OK;
}

static const MoTechFs test_fs = {.kind = fs_kind, .read = fs_read, .write = fs_write};

/**
 * Names the card file of a port.
 * @param player Port.
 * @param path New value of the cvar.
 */
static void insert(int player, const char *path) {
    char name[16];
    Test_Text(name, sizeof name, "in_pak%d", player + 1);
    TEST_CHECK(motech_cvar_set(registry, name, path) == MOTECH_OK);
}

/**
 * Ports, pages and ranges outside the card are refused, and an empty port answers as empty.
 */
static void ports_out_of_range(void) {
    static const int bad[] = {INT_MIN, -1, IN_PAK_SLOTS, INT_MAX};
    uint8_t block[IN_PAK_BLOCK_BYTES] = {0};
    int32_t number = 0;
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        const int p = bad[i];
        TEST_CHECK(!IN_PakPresent(p) && !IN_PakImage(p));
        TEST_CHECK(IN_PakRead(p, 0, block) == MOTECH_ERR_INVALID &&
                   IN_PakWrite(p, 0, block) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_PakCommit(p, 0, 0) == MOTECH_ERR_NOT_FOUND &&
                   IN_PakReload(p) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_PfsStatus(p) == PFS_ERR_NOPACK && IN_PfsInit(p) == PFS_ERR_NOPACK &&
                   IN_PfsCheckId(p) == PFS_ERR_NOPACK);
        TEST_CHECK(IN_PfsFreeBytes(p, &number) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsMotorProbe(p) == PFS_ERR_NOPACK && IN_PfsMotor(p, 1) == PFS_ERR_INVALID);
    }
    for (int p = 0; p < IN_PLAYERS; ++p) {
        TEST_CHECK(!IN_PakPresent(p) && IN_PakRead(p, 0, block) == MOTECH_ERR_NOT_FOUND);
        TEST_CHECK(IN_PakWrite(p, 0, block) == MOTECH_ERR_NOT_FOUND &&
                   IN_PakReload(p) == MOTECH_ERR_NOT_FOUND);
        TEST_CHECK(IN_PfsInit(p) == PFS_ERR_NOPACK &&
                   IN_PfsFreeBytes(p, &number) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsMotorProbe(p) == PFS_ERR_NOPACK && IN_PfsMotor(p, 1) == PFS_ERR_CONTRFAIL);
    }
}

/**
 * Files of a wrong size stay untouched, a DexDrive file keeps its header, and a too long path
 * leaves the port empty.
 */
static void damaged_files(void) {
    static const size_t sizes[] = {0,
                                   1,
                                   IN_CPAK_BYTES - 1,
                                   IN_CPAK_BYTES + 1,
                                   IN_CPAK_DEX_BYTES,
                                   IN_CPAK_DEX_BYTES + 1,
                                   IN_CPAK_DEX_BYTES + 8};
    File *file = &files[0];
    Test_Text(file->path, sizeof file->path, "bad.mpk");
    memset(file->data, 0x5A, sizeof file->data);
    insert(0, "bad.mpk");
    const int before = writes;
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        file->size = sizes[i];
        TEST_CHECK(IN_PakReload(0) == MOTECH_ERR_NOT_FOUND && !IN_PakPresent(0));
        TEST_CHECK(IN_PfsInit(0) == PFS_ERR_NOPACK && IN_PakFlush(1) == MOTECH_OK);
    }
    TEST_CHECK(writes == before && file->data[0] == 0x5A);

    memcpy(file->data, IN_CPAK_DEX_MAGIC, IN_CPAK_DEX_MAGIC_BYTES);
    IN_CpakFormat(file->data + IN_CPAK_DEX_HEADER);
    file->size = IN_CPAK_DEX_BYTES;
    TEST_CHECK(IN_PakReload(0) == MOTECH_OK && IN_PfsInit(0) == 0);
    uint8_t block[IN_PAK_BLOCK_BYTES];
    memset(block, 0xC3, sizeof block);
    TEST_CHECK(IN_PakWrite(0, IN_PAK_BLOCKS - 1, block) == MOTECH_OK &&
               IN_PakShutdown() == MOTECH_OK);
    TEST_CHECK(file->size == IN_CPAK_DEX_BYTES && file->data[IN_CPAK_DEX_HEADER - 1] == 0x5A);
    TEST_CHECK(file->data[IN_CPAK_DEX_BYTES - 1] == 0xC3);

    char longest[600];
    memset(longest, 'p', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    insert(0, longest);
    TEST_CHECK(!IN_PakPresent(0) && !IN_PakPresent(0));
    insert(0, "");
    TEST_CHECK(!IN_PakPresent(0));
}

/**
 * A save that fails keeps the card in memory, also across a change of the cvar, and goes through
 * later.
 */
static void failing_saves(void) {
    uint8_t block[IN_PAK_BLOCK_BYTES], back[IN_PAK_BLOCK_BYTES];
    memset(block, 0x11, sizeof block);
    write_fails = true;
    insert(1, "new.mpk");
    TEST_CHECK(!IN_PakPresent(1) && !find("new.mpk"));
    write_fails = false;
    TEST_CHECK(!IN_PakPresent(1) && IN_PakReload(1) == MOTECH_OK && find("new.mpk"));

    TEST_CHECK(IN_PakWrite(1, IN_PAK_BLOCKS, block) == MOTECH_ERR_INVALID &&
               IN_PakWrite(1, UINT32_MAX, block) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakRead(1, IN_PAK_BLOCKS, back) == MOTECH_ERR_INVALID &&
               IN_PakRead(1, 0, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakWrite(1, 0, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakCommit(1, IN_CPAK_BYTES, 1) == MOTECH_ERR_INVALID &&
               IN_PakCommit(1, 1, UINT32_MAX) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakCommit(1, UINT32_MAX, 1) == MOTECH_ERR_INVALID);

    /* Unforced saves wait for thirty quiet calls, and a new write starts the wait again. */
    int before = writes;
    TEST_CHECK(IN_PakWrite(1, 200, block) == MOTECH_OK);
    for (int i = 0; i < 29; ++i)
        TEST_CHECK(IN_PakFlush(0) == MOTECH_OK);
    TEST_CHECK(writes == before && IN_PakWrite(1, 201, block) == MOTECH_OK);
    for (int i = 0; i < 29; ++i)
        TEST_CHECK(IN_PakFlush(0) == MOTECH_OK);
    TEST_CHECK(writes == before && IN_PakFlush(0) == MOTECH_OK && writes == before + 1);

    TEST_CHECK(IN_PakWrite(1, 202, block) == MOTECH_OK);
    write_fails = true;
    TEST_CHECK(IN_PakFlush(1) == MOTECH_ERR_IO && IN_PakFlush(1) == MOTECH_ERR_IO);
    insert(1, "other.mpk");
    TEST_CHECK(IN_PakRead(1, 202, back) == MOTECH_OK && !memcmp(back, block, sizeof back) &&
               !find("other.mpk"));
    write_fails = false;
    TEST_CHECK(IN_PakPresent(1) && find("other.mpk"));
    TEST_CHECK(IN_PakRead(1, 202, back) == MOTECH_OK && back[0] == 0);
    TEST_CHECK(
        !memcmp(find("new.mpk")->data + (size_t)202 * IN_PAK_BLOCK_BYTES, block, sizeof block));
    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
}

typedef struct Note {
    int32_t number;
    int pages;
    bool used;
    uint8_t fill;
} Note;

static Note model[IN_CPAK_NOTES];

/**
 * Builds the name of a model note.
 * @param index Model index.
 * @param name Receives 16 bytes.
 */
static void note_name(uint32_t index, uint8_t name[16]) {
    memset(name, 0, 16);
    name[0] = (uint8_t)('A' + index);
}

/**
 * Checks every note of the model and the free space against the card.
 * @param player Port.
 */
static void matches_model(int player) {
    static uint8_t data[DATA_PAGES * IN_CPAK_PAGE];
    int used = 0;
    for (uint32_t i = 0; i < IN_CPAK_NOTES; ++i) {
        uint8_t name[16];
        note_name(i, name);
        int32_t number = -1;
        const int32_t status = IN_PfsFindFile(player, COMPANY, i, name, nullptr, &number);
        TEST_CHECK(model[i].used ? status == 0 && number == model[i].number
                                 : status == PFS_ERR_INVALID);
        if (!model[i].used)
            continue;
        used += model[i].pages;
        IN_PfsState state;
        TEST_CHECK(IN_PfsFileState(player, number, &state) == 0);
        TEST_CHECK(state.file_size == (uint32_t)model[i].pages * IN_CPAK_PAGE &&
                   state.game_code == i);
        TEST_CHECK(state.company_code == COMPANY && !memcmp(state.game_name, name, 16));
        const int size = model[i].pages * (int)IN_CPAK_PAGE;
        TEST_CHECK(IN_PfsReadWriteFile(player, number, 0, 0, size, data) == 0);
        for (int b = 0; b < size; ++b)
            TEST_CHECK(data[b] == model[i].fill);
    }
    int32_t free_bytes = -1;
    TEST_CHECK(IN_PfsFreeBytes(player, &free_bytes) == 0 &&
               free_bytes == (DATA_PAGES - used) * (int)IN_CPAK_PAGE);
}

/**
 * A seeded run of note operations stays equal to the model across saves and re-inits.
 * @param player Port.
 */
static void note_churn(int player) {
    static uint8_t data[DATA_PAGES * IN_CPAK_PAGE];
    TEST_CHECK(IN_PfsInit(player) == 0);
    uint32_t seed = 984u;
    for (int step = 0; step < 600; ++step) {
        seed = seed * 1664525u + 1013904223u;
        const uint32_t i = (seed >> 8u) % IN_CPAK_NOTES;
        Note *note = &model[i];
        uint8_t name[16];
        note_name(i, name);
        const uint32_t op = (seed >> 24u) % 4u;
        if (op == 0 || (op == 1 && !note->used)) {
            const int pages = 1 + (int)((seed >> 16u) % 20u);
            const int bytes = pages * (int)IN_CPAK_PAGE - 32 * (int)((seed >> 4u) % 8u);
            int used = 0;
            for (uint32_t n = 0; n < IN_CPAK_NOTES; ++n)
                used += model[n].used ? model[n].pages : 0;
            int32_t number = -1;
            const int32_t status =
                IN_PfsAllocateFile(player, COMPANY, i, name, nullptr, bytes, &number);
            if (note->used) {
                TEST_CHECK(status == PFS_ERR_EXIST);
            } else if (used + pages > DATA_PAGES) {
                TEST_CHECK(status == PFS_ERR_DATA_FULL);
            } else {
                TEST_CHECK(status == 0 && number >= 0 && number < (int)IN_CPAK_NOTES);
                *note = (Note){.used = true, .number = number, .pages = pages, .fill = 0};
            }
        } else if (op == 1) {
            note->fill = (uint8_t)(seed >> 12u);
            const int size = note->pages * (int)IN_CPAK_PAGE;
            memset(data, note->fill, (size_t)size);
            TEST_CHECK(IN_PfsReadWriteFile(player, note->number, 1, 0, size, data) == 0);
        } else if (op == 2) {
            const int32_t status = IN_PfsDeleteFile(player, COMPANY, i, name, nullptr);
            TEST_CHECK(status == (note->used ? 0 : PFS_ERR_INVALID));
            note->used = false;
        } else if (step % 5 == 0) {
            TEST_CHECK(IN_PakShutdown() == MOTECH_OK && IN_PfsInit(player) == 0);
        }
        if (step % 25 == 0)
            matches_model(player);
    }
    matches_model(player);
}

/**
 * The note table and the data area fill to the last entry, and hostile sizes, offsets and numbers
 * are refused.
 * @param player Port.
 */
static void limits(int player) {
    IN_CpakFormat(IN_PakImage(player));
    uint8_t name[16];
    int32_t number = -1;
    for (uint32_t i = 0; i < IN_CPAK_NOTES; ++i) {
        note_name(i, name);
        TEST_CHECK(IN_PfsAllocateFile(player, COMPANY, i, name, nullptr, 32, &number) == 0);
    }
    TEST_CHECK(IN_PfsAllocateFile(player, COMPANY, 99, nullptr, nullptr, 32, &number) ==
               PFS_ERR_DIR_FULL);
    note_name(0, name);
    TEST_CHECK(IN_PfsDeleteFile(player, COMPANY, 0, name, nullptr) == 0);
    const int rest = (DATA_PAGES - ((int)IN_CPAK_NOTES - 1)) * (int)IN_CPAK_PAGE;
    TEST_CHECK(IN_PfsAllocateFile(player, COMPANY, 99, nullptr, nullptr, rest + 32, &number) ==
               PFS_ERR_DATA_FULL);
    TEST_CHECK(IN_PfsAllocateFile(player, COMPANY, 99, nullptr, nullptr, rest, &number) == 0);
    int32_t free_bytes = -1;
    TEST_CHECK(IN_PfsFreeBytes(player, &free_bytes) == 0 && free_bytes == 0);
    TEST_CHECK(IN_PfsFreeBytes(player, nullptr) == PFS_ERR_INVALID);

    static const int sizes[] = {INT_MIN, -32, 0, 1, 31, 33, INT_MAX};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i)
        TEST_CHECK(IN_PfsAllocateFile(player, COMPANY, 100, nullptr, nullptr, sizes[i], &number) ==
                   PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsAllocateFile(player, COMPANY, 100, nullptr, nullptr, INT_MAX - 31, &number) ==
               PFS_ERR_DATA_FULL);
    TEST_CHECK(IN_PfsAllocateFile(player, COMPANY, 100, nullptr, nullptr, 32, nullptr) ==
               PFS_ERR_INVALID);

    uint8_t block[64] = {0};
    static const int numbers[] = {INT_MIN, -1, IN_CPAK_NOTES, INT_MAX};
    for (size_t i = 0; i < sizeof numbers / sizeof *numbers; ++i) {
        IN_PfsState state;
        TEST_CHECK(IN_PfsFileState(player, numbers[i], &state) == PFS_ERR_INVALID);
        TEST_CHECK(IN_PfsReadWriteFile(player, numbers[i], 0, 0, 32, block) == PFS_ERR_INVALID);
    }
    TEST_CHECK(IN_PfsFileState(player, 1, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsFindFile(player, COMPANY, 99, nullptr, nullptr, nullptr) == PFS_ERR_INVALID);
    static const int spans[][2] = {
        {-32, 32},     {1, 32},     {0, 0},    {0, -32},
        {0, 31},       {256, 32},   {224, 64}, {INT_MAX - 31, INT_MAX - 31},
        {INT_MIN, 32}, {0, INT_MIN}};
    for (size_t i = 0; i < sizeof spans / sizeof *spans; ++i)
        TEST_CHECK(IN_PfsReadWriteFile(player, 1, 1, spans[i][0], spans[i][1], block) ==
                   PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(player, 1, 0, 0, 32, nullptr) == PFS_ERR_INVALID);
    TEST_CHECK(IN_PfsReadWriteFile(player, 1, 0, 224, 32, block) == 0);
}

/**
 * Damaged index tables, chains and id blocks are repaired from the copy or named, and never walked
 * without end.
 * @param player Port.
 */
static void damaged_cards(int player) {
    uint8_t *image = IN_PakImage(player);
    TEST_CHECK(image);
    IN_CpakFormat(image);
    uint8_t name[16], block[32] = {0};
    note_name(0, name);
    int32_t number = -1;
    TEST_CHECK(IN_PfsAllocateFile(player, COMPANY, 0, name, nullptr, 3 * IN_CPAK_PAGE, &number) ==
               0);
    uint8_t *index = image + IN_CPAK_PAGE;

    index[1] ^= 0xFFu;
    TEST_CHECK(IN_PfsInit(player) == 0 && !memcmp(index, index + IN_CPAK_PAGE, IN_CPAK_PAGE));
    index[1] ^= 0xFFu;
    index[IN_CPAK_PAGE + 1] ^= 0xFFu;
    TEST_CHECK(IN_PfsInit(player) == PFS_ERR_INCONSISTENT);
    IN_CpakIndexSeal(image);

    /* A chain that loops, leaves the data area or runs into a free page is damage. */
    static const uint8_t links[][2] = {{0, 5},       {0, 0}, {0, 4}, {0, 128},
                                       {0xFF, 0xFF}, {1, 6}, {0, 3}};
    for (size_t i = 0; i < sizeof links / sizeof *links; ++i) {
        memcpy(index + (size_t)2 * 6, links[i], 2);
        IN_CpakIndexSeal(image);
        IN_PfsState state;
        TEST_CHECK(IN_PfsInit(player) == 0);
        TEST_CHECK(IN_PfsFileState(player, number, &state) == PFS_ERR_INCONSISTENT);
        TEST_CHECK(IN_PfsReadWriteFile(player, number, 0, 0, 32, block) == PFS_ERR_INCONSISTENT);
    }
    memcpy(index + (size_t)2 * 6, links[0], 2);
    TEST_CHECK(IN_PfsDeleteFile(player, COMPANY, 0, name, nullptr) == 0);
    int32_t free_bytes = -1;
    TEST_CHECK(IN_PfsFreeBytes(player, &free_bytes) == 0 &&
               free_bytes >= (DATA_PAGES - 1) * (int)IN_CPAK_PAGE);

    static const unsigned ids[] = {0x20, 0x60, 0x80, 0xC0};
    for (int i = 0; i < 4; ++i) {
        TEST_CHECK(IN_PfsCheckId(player) == 0 && IN_PfsInit(player) == 0);
        image[ids[i]] ^= 0xFFu;
    }
    TEST_CHECK(IN_PfsCheckId(player) == PFS_ERR_ID_FATAL && IN_PfsInit(player) == PFS_ERR_ID_FATAL);
    IN_CpakFormat(image);
    TEST_CHECK(IN_PfsInit(player) == 0);

    /* The card leaves the port after init. */
    insert(player, "");
    TEST_CHECK(IN_PfsFreeBytes(player, &free_bytes) == PFS_ERR_NOPACK);
    TEST_CHECK(IN_PfsReadWriteFile(player, 0, 0, 0, 32, block) == PFS_ERR_NOPACK);
    TEST_CHECK(IN_PfsDeleteFile(player, COMPANY, 0, name, nullptr) == PFS_ERR_NOPACK);
}

/**
 * Runs the Controller Pak stress tests.
 * @return Zero when every check held.
 */
int main(void) {
    registry = motech_cvar_registry_create();
    TEST_CHECK(registry);
    TEST_CHECK(!IN_PakPresent(0) && IN_PakReload(0) == MOTECH_ERR_INVALID &&
               IN_PakShutdown() == MOTECH_OK);
    TEST_CHECK(IN_PakInit(nullptr, &test_fs) == MOTECH_ERR_INVALID &&
               IN_PakInit(registry, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakInit(registry, &(MoTechFs){.kind = fs_kind}) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PakInit(registry, &test_fs) == MOTECH_OK &&
               IN_PakInit(registry, &test_fs) == MOTECH_OK);

    ports_out_of_range();
    damaged_files();
    failing_saves();
    insert(3, "churn.mpk");
    note_churn(3);
    limits(3);
    damaged_cards(3);

    TEST_CHECK(IN_PakShutdown() == MOTECH_OK);
    motech_cvar_registry_destroy(registry);
    puts("input_stress_pak ok");
    return 0;
}
