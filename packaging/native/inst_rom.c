/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The user's ROM: normalize byte order, identify by catalogue SHA-1 and verify SHA-256. */
#define _XOPEN_SOURCE 700
#include "qcommon/com_sha256.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_sha1.h"
#include "packaging/native/inst_zip.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

const char *inst_order_name(InstOrder order) {
    if (order == INST_ORDER_V64)
        return "v64";
    return order == INST_ORDER_LE ? "n64" : "z64";
}

int inst_normalise(uint8_t *bytes, size_t size, InstOrder *order) {
    static const uint8_t z64[4] = {0x80, 0x37, 0x12, 0x40}, v64[4] = {0x37, 0x80, 0x40, 0x12},
                         n64[4] = {0x40, 0x12, 0x37, 0x80};
    if (!bytes || size < 0x40)
        return -1;
    if (!memcmp(bytes, z64, 4)) {
        *order = INST_ORDER_Z64;
        return 0;
    }
    if (!memcmp(bytes, v64, 4)) {
        if (size % 2)
            return -2;
        for (size_t i = 0; i < size; i += 2) {
            uint8_t t = bytes[i];
            bytes[i] = bytes[i + 1];
            bytes[i + 1] = t;
        }
        *order = INST_ORDER_V64;
        return 0;
    }
    if (!memcmp(bytes, n64, 4)) {
        if (size % 4)
            return -2;
        for (size_t i = 0; i < size; i += 4) {
            uint8_t a = bytes[i], b = bytes[i + 1];
            bytes[i] = bytes[i + 3];
            bytes[i + 1] = bytes[i + 2];
            bytes[i + 2] = b;
            bytes[i + 3] = a;
        }
        *order = INST_ORDER_LE;
        return 0;
    }
    return -1;
}

const InstDump *inst_dump_by_id(const InstGame *game, const char *id) {
    for (size_t i = 0; game && id && i < game->dump_count; i++)
        if (!strcmp(game->dumps[i].id, id))
            return &game->dumps[i];
    return NULL;
}

const InstDump *inst_dump_by_sha256(const InstGame *game, const char *sha256) {
    for (size_t i = 0; game && sha256 && i < game->dump_count; i++)
        if (!strcmp(game->dumps[i].sha256, sha256))
            return &game->dumps[i];
    return NULL;
}

/* Country codes of the N64 cartridge header (byte 0x3E). */
static const char *region(char code) {
    switch (code) {
    case 'E':
        return "USA";
    case 'J':
        return "Japan";
    case 'P':
    case 'X':
    case 'Y':
        return "Europe";
    case 'D':
        return "Germany";
    case 'F':
        return "France";
    case 'I':
        return "Italy";
    case 'S':
        return "Spain";
    case 'U':
        return "Australia";
    default:
        return "unknown region";
    }
}

static void printable(char *out, const uint8_t *in, size_t n) {
    size_t len = 0;
    for (size_t i = 0; i < n; i++)
        out[len++] = in[i] >= 0x20 && in[i] < 0x7f ? (char)in[i] : ' ';
    while (len && out[len - 1] == ' ')
        len--;
    out[len] = 0;
}

static InstRomClass done(InstRom *rom, InstRomClass kind) {
    rom->kind = kind;
    return kind;
}

static const InstDump *supported_dump(const InstGame *game) {
    for (size_t i = 0; i < game->dump_count; i++)
        if (game->dumps[i].supported)
            return &game->dumps[i];
    return NULL;
}

static bool has_magic(const uint8_t *bytes, size_t size, const char *magic) {
    return size >= 4 && !memcmp(bytes, magic, 4);
}

/* A zip file, or an empty one. */
static bool is_zip(const uint8_t *bytes, size_t size) {
    return has_magic(bytes, size, "PK\3\4") || has_magic(bytes, size, "PK\5\6");
}

static bool is_other_archive(const uint8_t *bytes, size_t size) {
    return has_magic(bytes, size, "7z\xBC\xAF") || has_magic(bytes, size, "Rar!");
}

/* The catalogued dump with this size and both digests. */
static const InstDump *known_dump(const InstGame *game, size_t size, const char *sha1, const char *sha256) {
    for (size_t i = 0; i < game->dump_count; ++i) {
        const InstDump *dump = &game->dumps[i];
        if (dump->size == size && !strcmp(dump->sha1, sha1) && !strcmp(dump->sha256, sha256))
            return dump;
    }
    return NULL;
}

/* A catalogued dump: supported, or a release that cannot run. */
static InstRomClass catalogued(InstRom *rom, const InstGame *game, const InstDump *known) {
    const InstDump *runs = supported_dump(game);
    rom->dump = known;
    if (known->supported)
        return done(rom, INST_ROM_SUPPORTED);
    if (runs)
        snprintf(rom->message, sizeof rom->message,
                 "This is %s (%s). %s currently supports only the %s release (cartridge %s, "
                 "revision %d).",
                 game->title, known->label, game->product, runs->label, runs->cart,
                 runs->revision);
    else
        snprintf(rom->message, sizeof rom->message, "This is %s (%s). %s cannot run it yet.",
                 game->title, known->label, game->product);
    return done(rom, INST_ROM_UNSUPPORTED);
}

/* A ROM that no dump matches: a bad dump of this game, or another game. */
static InstRomClass unmatched(InstRom *rom, const InstGame *game, const uint8_t *bytes, size_t size) {
    char cart[5], title[21];
    printable(cart, bytes + 0x3B, 4);
    printable(title, bytes + 0x20, 20);
    bool same_game = false;
    for (size_t i = 0; i < game->dump_count && !same_game; i++)
        same_game = !strncmp(cart, game->dumps[i].cart, 3);
    if (same_game) {
        bool truncated = false;
        for (size_t i = 0; i < game->dump_count; i++)
            if (!strncmp(cart, game->dumps[i].cart, 3) && size < game->dumps[i].size)
                truncated = true;
        snprintf(rom->message, sizeof rom->message,
                 "This looks like %s (%s, revision %u), but it does not match any known good dump. "
                 "It may be %sa bad dump or a patched/hacked ROM. SHA-256: %s",
                 game->title, region(cart[3]), bytes[0x3F],
                 truncated ? "truncated, " : "", rom->sha256);
        return done(rom, INST_ROM_BAD_DUMP);
    }
    snprintf(rom->message, sizeof rom->message,
             "This is a Nintendo 64 ROM, but it is not %s (found '%s').", game->title, title);
    return done(rom, INST_ROM_OTHER_GAME);
}

InstRomClass inst_rom_identify(InstRom *rom, const InstGame *game, uint8_t *bytes, size_t size) {
    *rom = (InstRom){.bytes = bytes, .size = size};
    if (is_zip(bytes, size) || is_other_archive(bytes, size)) {
        snprintf(rom->message, sizeof rom->message,
                 "This is a compressed archive. Extract the ROM file from it first.");
        return done(rom, INST_ROM_ARCHIVE);
    }
    int order = inst_normalise(bytes, size, &rom->order);
    if (order) {
        snprintf(rom->message, sizeof rom->message, "This file is not a Nintendo 64 ROM%s.",
                 order == -2 ? " (its size does not fit its byte order)" : "");
        return done(rom, INST_ROM_NOT_ROM);
    }
    char sha1[41];
    inst_sha1(bytes, size, sha1);
    Com_SHA256(bytes, size, rom->sha256);
    const InstDump *known = known_dump(game, size, sha1, rom->sha256);
    return known ? catalogued(rom, game, known) : unmatched(rom, game, bytes, size);
}

/* A .zip holding exactly one file (directories and macOS "__MACOSX/" droppings aside): that file is the ROM. */
uint8_t *inst_rom_unzip(const char *path, size_t *size, char *message, size_t capacity) {
    char error[160] = "";
    InstZip *zip = inst_zip_open(path, error, sizeof error);
    if (!zip) {
        snprintf(message, capacity, "%s is a damaged zip archive (%s).", path, error);
        return NULL;
    }
    size_t only = 0, files = 0;
    for (size_t i = 0; i < inst_zip_count(zip); i++)
        if (!inst_zip_is_directory(zip, i) && strncmp(inst_zip_name(zip, i), "__MACOSX/", 9)) {
            only = i;
            files++;
        }
    if (files != 1) {
        snprintf(message, capacity,
                 files ? "This zip holds %zu files. It must hold exactly one: the ROM."
                       : "This zip holds no files. It must hold exactly one: the ROM.",
                 files);
        inst_zip_close(zip);
        return NULL;
    }
    uint8_t *bytes = inst_zip_extract(zip, only, INST_ROM_LIMIT, size, error, sizeof error);
    inst_zip_close(zip);
    if (!bytes) {
        snprintf(message, capacity, "Could not unpack the ROM from the zip (%s).", error);
        return NULL;
    }
    if (has_magic(bytes, *size, "PK\3\4") || is_other_archive(bytes, *size)) {
        free(bytes);
        snprintf(message, capacity, "The zip holds another archive. Extract the ROM file first.");
        return NULL;
    }
    return bytes;
}

static InstRomClass unzip_rom(InstRom *rom, const InstGame *game, const char *path) {
    size_t size = 0;
    uint8_t *bytes = inst_rom_unzip(path, &size, rom->message, sizeof rom->message);
    return bytes ? inst_rom_identify(rom, game, bytes, size) : done(rom, INST_ROM_ARCHIVE);
}

static InstRomClass rom_io_error(InstRom *rom, const char *path, int code) {
    snprintf(rom->message, sizeof rom->message, "Could not read %s: %s", path, strerror(code));
    return done(rom, INST_ROM_IO);
}

static int open_rom(const char *path) {
    int flags = O_RDONLY;
#ifdef O_NONBLOCK
    /* On POSIX, opening a FIFO must not wait for a writer before we can reject it. */
    flags |= O_NONBLOCK;
#endif
#ifdef O_BINARY
    flags |= O_BINARY;
#endif
    return open(path, flags);
}

/* Reads the whole stream, which must hold exactly size bytes, and closes it. Returns NULL with the cause in code. */
static uint8_t *read_whole(FILE *f, size_t size, int *code) {
    uint8_t *bytes = malloc(size ? size : 1);
    errno = 0;
    const bool filled = bytes && fread(bytes, 1, size, f) == size;
    const bool whole = filled && fgetc(f) == EOF && !ferror(f);
    if (!whole) {
        *code = errno ? errno : EIO;
        free(bytes);
        fclose(f);
        return NULL;
    }
    fclose(f);
    return bytes;
}

static InstRomClass load_rom(InstRom *rom, const InstGame *game, const char *path,
                             int (*read_stat)(int, struct stat *)) {
    *rom = (InstRom){0};
    int fd = open_rom(path);
    if (fd < 0)
        return rom_io_error(rom, path, errno);

    struct stat st = {0};
    if (read_stat(fd, &st)) {
        int code = errno;
        close(fd);
        return rom_io_error(rom, path, code);
    }
    if (!S_ISREG(st.st_mode) || st.st_size < 0) {
        close(fd);
        snprintf(rom->message, sizeof rom->message,
                 "Could not read %s: --rom needs a regular file; pipes and other special files are unsupported.",
                 path);
        return done(rom, INST_ROM_IO);
    }
    if ((uint64_t)st.st_size > INST_ROM_LIMIT) {
        close(fd);
        snprintf(rom->message, sizeof rom->message,
                 "%s is too large to be a Nintendo 64 ROM (%llu bytes; the limit is %u MiB).", path,
                 (unsigned long long)st.st_size, INST_ROM_LIMIT >> 20);
        return done(rom, INST_ROM_TOO_LARGE);
    }

    FILE *f = fdopen(fd, "rb");
    if (!f) {
        int code = errno;
        close(fd);
        return rom_io_error(rom, path, code);
    }
    size_t size = (size_t)st.st_size;
    int code = 0;
    uint8_t *bytes = read_whole(f, size, &code);
    if (!bytes)
        return rom_io_error(rom, path, code);
    if (is_zip(bytes, size)) {
        free(bytes);
        return unzip_rom(rom, game, path);
    }
    return inst_rom_identify(rom, game, bytes, size);
}

/* The part of the path after its last separator. */
static const char *file_name(const char *path) {
    const char *name = strrchr(path, '/');
#ifdef _WIN32
    const char *backslash = strrchr(path, '\\');
    if (backslash) {
        const bool later = !name || backslash > name;
        if (later)
            name = backslash;
    }
#endif
    return name ? name + 1 : path;
}

InstRomClass inst_rom_load(InstRom *rom, const InstGame *game, const char *path) {
    InstRomClass kind = load_rom(rom, game, path, fstat);
    if (kind == INST_ROM_BAD_DUMP || kind == INST_ROM_OTHER_GAME || kind == INST_ROM_NOT_ROM) {
        const char *name = file_name(path);
        char detail[sizeof rom->message];
        memcpy(detail, rom->message, sizeof detail);
        snprintf(rom->message, sizeof rom->message, "Unknown ROM %.255s. %.740s", name, detail);
    }
    return kind;
}

#ifdef RAGE_INSTALL_TEST
InstRomClass inst_rom_test_load(InstRom *rom, const InstGame *game, const char *path,
                                int (*read_stat)(int, struct stat *)) {
    return load_rom(rom, game, path, read_stat);
}
#endif

void inst_rom_free(InstRom *rom) {
    if (rom) {
        free(rom->bytes);
        *rom = (InstRom){0};
    }
}
