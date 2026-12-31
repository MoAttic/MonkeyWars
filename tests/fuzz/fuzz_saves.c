/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a player keeps: the extended save, the notes of the cartridge and a whole Controller Pak, from files in memory. */
#include <stdlib.h>
#include <string.h>

#include "fuzz.h"
#include "input/in_cpak.h"
#include "input/in_pak.h"
#include "input/in_pakfmt.h"
#include "input/in_pfs.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "readers.h"
#include "trials/player_save.h"

enum { NOTE_BYTES = 512, PATCH_BYTES = 3 };

/** The one file of the file system in memory. */
typedef struct MemoryFile {
    uint8_t bytes[IN_CPAK_BYTES];
    size_t size;
} MemoryFile;

static MoTechFsKind file_kind(void *self, const char *path) {
    (void)self;
    (void)path;
    return MOTECH_FS_FILE;
}

static int file_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    const MemoryFile *file = self;
    (void)path;
    if (file->size > max) {
        return MOTECH_ERR_FORMAT;
    }
    char *copy = malloc(file->size + 1);
    if (copy == nullptr) {
        abort();
    }
    memcpy(copy, file->bytes, file->size);
    copy[file->size] = '\0';
    *data = copy;
    *size = file->size;
    return MOTECH_OK;
}

static int file_write(void *self, const char *path, const void *data, size_t size) {
    MemoryFile *file = self;
    (void)path;
    if (size > sizeof file->bytes) {
        return MOTECH_ERR_IO;
    }
    memcpy(file->bytes, data, size);
    file->size = size;
    return MOTECH_OK;
}

static int file_mkdir(void *self, const char *path) {
    (void)self;
    (void)path;
    return MOTECH_OK;
}

static MemoryFile s_file;
static const MoTechFs k_fs = {
    .self = &s_file, .kind = file_kind, .read = file_read, .write = file_write, .mkdir = file_mkdir};

static const char *read_save(const uint8_t *bytes, size_t size) {
    PlayerSave *save = nullptr;
    if (file_write(&s_file, "", bytes, size) != MOTECH_OK || PlayerSave_Open(&k_fs, "save.json", &save) != MOTECH_OK) {
        return nullptr;
    }
    TrialsScore board[TRIALS_BOARD_ROWS];
    const int rows = PlayerSave_Board(save, "netherscape", "turok", board);
    (void)PlayerSave_CountMode(save, "last-stand", 3, true);
    bool holds = rows >= 0 && rows <= TRIALS_BOARD_ROWS && PlayerSave_Write(save) == MOTECH_OK;
    PlayerSave_Close(save);
    save = nullptr;
    holds = holds && PlayerSave_Open(&k_fs, "save.json", &save) == MOTECH_OK;
    PlayerSave_Close(save);
    return Fuzz_Promise(holds, "a save that was read is written and read again");
}

/** Decodes the bytes of a card, then seals the same bytes as the game does and decodes those. */
static const char *read_players(const uint8_t *bytes, size_t size) {
    uint8_t packet[IN_PAKFMT_PLAYER_BYTES] = {0};
    if (size > sizeof packet) {
        return nullptr;
    }
    memcpy(packet, bytes, size);
    (void)in_pakfmt_players_decode(packet);
    in_pakfmt_players_encode(packet);
    return Fuzz_Promise(in_pakfmt_players_decode(packet) == IN_PAKFMT_CART, "a sealed player packet is sound");
}

static const char *read_control(const uint8_t *bytes, size_t size) {
    uint8_t record[IN_PAKFMT_CONTROL_BYTES] = {0};
    if (size > sizeof record) {
        return nullptr;
    }
    memcpy(record, bytes, size);
    (void)in_pakfmt_control_decode(record);
    in_pakfmt_control_encode(record);
    return Fuzz_Promise(in_pakfmt_control_decode(record) == IN_PAKFMT_CART, "a sealed control record is sound");
}

/** Reads every note of the card, then makes one and finds it. */
static const char *use_card(void) {
    static const uint8_t name[16] = {1, 2, 3};
    static const uint8_t extension[4] = {9};
    uint8_t block[NOTE_BYTES];
    int32_t space = 0;
    int32_t made = -1;
    int32_t found = -1;
    if (IN_PfsInit(0) != 0) {
        return nullptr;
    }
    (void)IN_PfsFreeBytes(0, &space);
    if (space < 0 || space > (int32_t)IN_CPAK_BYTES) {
        return "the free space fits the card";
    }
    for (int note = 0; note < (int)IN_CPAK_NOTES; note++) {
        IN_PfsState state;
        if (IN_PfsFileState(0, note, &state) == 0) {
            (void)IN_PfsReadWriteFile(0, note, 0, 0, sizeof block, block);
        }
    }
    if (IN_PfsAllocateFile(0, 0x3031, 0x4E525745, name, extension, NOTE_BYTES, &made) != 0) {
        return nullptr;
    }
    const bool holds = IN_PfsFindFile(0, 0x3031, 0x4E525745, name, extension, &found) == 0 && found == made;
    (void)IN_PfsDeleteFile(0, 0x3031, 0x4E525745, name, extension);
    return Fuzz_Promise(holds, "a new note is found by its name");
}

/** A fresh card with some bytes changed: each three bytes are an offset and a value. An odd first byte seals the index. */
static const char *read_card(const uint8_t *bytes, size_t size) {
    if (size == 0) {
        return nullptr;
    }
    IN_CpakFormat(s_file.bytes);
    s_file.size = IN_CPAK_BYTES;
    for (size_t at = 1; at + PATCH_BYTES <= size; at += PATCH_BYTES) {
        const size_t offset = ((size_t)bytes[at] << 8U) | bytes[at + 1];
        s_file.bytes[offset % IN_CPAK_BYTES] = bytes[at + 2];
    }
    if (bytes[0] % 2 != 0) {
        IN_CpakIndexSeal(s_file.bytes);
    }
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    if (cvars == nullptr || IN_PakInit(cvars, &k_fs) != MOTECH_OK ||
        motech_cvar_set(cvars, "in_pak1", "card.mpk") != MOTECH_OK) {
        abort();
    }
    const char *broken = nullptr;
    if (IN_PakReload(0) == MOTECH_OK) {
        broken = use_card();
    }
    const int status = IN_PakShutdown();
    motech_cvar_registry_destroy(cvars);
    if (broken != nullptr) {
        return broken;
    }
    return Fuzz_Promise(status == MOTECH_OK, "a card is saved");
}

static const char *parse(const uint8_t *bytes, size_t size) {
    static const FuzzReader readers[] = {read_save, read_players, read_control, read_card};
    return Fuzz_Read(readers, sizeof readers / sizeof readers[0], bytes, size);
}

static const MoTechFuzzParser PARSER = {.parse = parse};
const MoTechFuzzTarget motech_fuzz_target = {.parser = &PARSER};
