/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_H
#define INST_H
/* Install module: the user tree, the user's ROM (byte order, identity), the extracted assets and
 * their pack.json. No SDL and no game facts: the game's facts come from its project manifest
 * (InstGame). */
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "packaging/native/inst_i18n.h"

/* The one pack layout this build reads and writes. A pack of any other number is refused, never converted: the player
 * supplies the ROM again and setup extracts it fresh, keeping saves and settings. */
#define INST_FORMAT 2
#define INST_ROM_LIMIT (64u * 1024u * 1024u)
#define INST_PATH 4096

typedef struct {
    const char *id;     /* us-rev1 */
    const char *label;  /* USA v1.1 */
    const char *cart;   /* cartridge id at 0x3B, e.g. NRWE */
    int revision;       /* header byte 0x3F */
    const char *sha256; /* of the big-endian (z64) image */
    const char *sha1;
    uint32_t size;
    bool supported;
} InstDump;

typedef struct {
    const char *game;    /* pack.json game name and executable name */
    const char *title;   /* the game as the player knows it */
    const char *product; /* the port's display name */
    const char *package; /* the distributable package name */
    const char *user_dir; /* stable name for the installed user's data directory */
    const char *version; /* "<package> <semver> <git sha>" */
    const InstDump *dumps;
    size_t dump_count;
} InstGame;

/* Generated from the project manifest (cmake/install_facts.cmake). */
extern const InstGame inst_game;

/* ---- ROM ---- */
typedef enum { INST_ORDER_Z64, INST_ORDER_V64, INST_ORDER_N64 } InstOrder;
typedef enum {
    INST_ROM_SUPPORTED,   /* a known good dump the port runs */
    INST_ROM_UNSUPPORTED, /* a known good dump of the game the port does not run yet */
    INST_ROM_BAD_DUMP,    /* the game's header, unknown hash */
    INST_ROM_OTHER_GAME,  /* an N64 ROM of another game */
    INST_ROM_NOT_ROM,     /* no N64 byte-order mark, or a size the order cannot have */
    INST_ROM_ARCHIVE,     /* zip, 7z or rar */
    INST_ROM_TOO_LARGE,
    INST_ROM_IO
} InstRomClass;

typedef struct {
    InstRomClass kind;
    uint8_t *bytes; /* normalised big-endian image (owned) */
    size_t size;
    InstOrder order; /* order of the file as read */
    char sha256[65]; /* of the normalised image */
    const InstDump *dump;
    char message[1024];
} InstRom;

const char *inst_order_name(InstOrder order);
/* Detects the byte order from the first word and swaps to big-endian in place.
 * 0: ok; -1: not an N64 image; -2: a size the detected order cannot have. */
int inst_normalise(uint8_t *bytes, size_t size, InstOrder *order);
/* Classifies bytes (taken over, freed by inst_rom_free) and fills kind, dump and message. */
InstRomClass inst_rom_identify(InstRom *rom, const InstGame *game, uint8_t *bytes, size_t size);
/* Reads path (refusing more than INST_ROM_LIMIT before reading) and identifies it. */
InstRomClass inst_rom_load(InstRom *rom, const InstGame *game, const char *path);
#ifdef RAGE_INSTALL_TEST
struct stat;
InstRomClass inst_rom_test_load(InstRom *rom, const InstGame *game, const char *path,
                                int (*read_stat)(int, struct stat *));
#endif
void inst_rom_free(InstRom *rom);
const InstDump *inst_dump_by_id(const InstGame *game, const char *id);
const InstDump *inst_dump_by_sha256(const InstGame *game, const char *sha256);

/* ---- pack.json ---- */
/* The identity and file list of every extracted pack, at the pack's root. */
#define INST_PACK_FILE "pack.json"
#define INST_MAX_FILES 8
typedef struct {
    char path[256];
    uint64_t size;
    char sha256[65];
} InstFile;

/* A verified recipe selects named runtime products from the normalized cart. */
typedef struct {
    const char *name;
    size_t offset, size;
} InstPackSlice;

/* Writes a flat pack into an empty private staging directory. On failure the
 * caller discards the stage. Each product is hashed for the pack manifest. */
int inst_pack_extract_slices(const InstRom *rom, const char *stage, const InstPackSlice *slices,
                             size_t count, InstFile *files);

typedef struct InstPack InstPack;

/* Load the manifest products described by the canonical layout. The resulting
 * snapshot owns the verified bytes, independent of the on-disk generation. */
InstPack *inst_pack_open(const char *dir, const InstPackSlice *layout,
                         const InstFile *files, size_t count);
void inst_pack_close(InstPack *pack);
bool inst_pack_current(const InstPack *pack);
/* Read canonical cartridge offsets. A missing byte fails the entire read. */
int inst_pack_read(const InstPack *pack, size_t offset, void *out, size_t size);
bool inst_pack_range(const InstPack *pack, size_t index, size_t *offset, size_t *size);

/* Rage Wars US v1.1 runtime pack. The caller supplies a private staging
 * directory and publishes it only after verifying the complete transaction. */
int inst_ragewars_pack_stage(const InstGame *game, const InstRom *rom, const char *stage);
InstPack *inst_ragewars_pack_open(const InstGame *game, const char *dir);
const InstDump *inst_ragewars_pack_dump(const InstPack *pack);
bool inst_ragewars_pack_supported(const InstDump *dump);
/* The menu text of the cart's pack, added to the set of languages (inst_i18n.h), and the locale of a running cart. */
int inst_ragewars_i18n_extract(const InstPack *pack, InstI18nSet *set, InstI18nMarkFind find, void *find_context,
                               size_t *added);
InstI18nLocale *inst_ragewars_i18n_locale(const InstPack *base, InstI18nSet *set); /* takes the set */
int inst_ragewars_pack_retain(const InstPack *pack, const char *source, const char *stage);
#ifdef RAGE_INSTALL_TEST
bool inst_test_map_de_widgets(uint8_t *image, size_t bytes);
bool inst_test_map_us_weapon_fields(uint8_t *image, size_t bytes);
bool inst_test_map_eu_widgets(uint8_t *image, size_t bytes);
bool inst_test_map_eu_x_widgets(uint8_t *image, size_t bytes);
bool inst_test_map_eu_x_weapon_fields(uint8_t *image, size_t bytes);
bool inst_test_map_eu_x_catalogue_fields(uint8_t *image, size_t bytes);
#endif

typedef struct {
    int format;
    char game[64];
    char dump[64];
    char dump_sha256[65];
    char source_order[8];
    char extracted[256];
    InstFile files[INST_MAX_FILES];
    size_t file_count;
} InstManifest;
/* 0: ok; -1: malformed. A format other than INST_FORMAT parses only its first line (format set). */
int inst_manifest_parse(const char *text, InstManifest *manifest);
/* Writes the text form into out; returns its length, or 0 when it does not fit. */
size_t inst_manifest_format(const InstManifest *manifest, char *out, size_t capacity);
/* A relative path with no "..", no empty, "." or absolute component and no backslash. */
bool inst_safe_path(const char *path);

/* ---- user tree ---- */
/* Resolution: option (--user-dir), else resolved (the install mode's user folder, ShimmyPaths.user_dir). The result
 * ends without a separator. 0 ok, -1 when nothing applies or it is too long. */
int inst_user_dir(char *out, size_t capacity, const char *option, const char *resolved);
/* Resolve the installation base and optionally create it without a user tree. */
int inst_program_base(char *out, size_t capacity, const char *program, bool prepare);
/* Creates the user tree and its saves/, config/ and logs/ directories. 0 ok, -1 (errno set). */
int inst_user_prepare(const char *user);
/* Keeps count rotated logs: name.log -> name.1.log -> ... -> name.<count>.log (dropped). */
void inst_log_rotate(const char *logs, const char *name, int count);

/* ---- assets ---- */
typedef enum {
    INST_ASSETS_OK,
    INST_ASSETS_MISSING,
    INST_ASSETS_DAMAGED,
    INST_ASSETS_NEWER,
    INST_ASSETS_OLDER, /* extracted by an older build: supply the ROM again and extract it fresh */
    INST_ASSETS_IO
} InstAssetsStatus;
typedef struct {
    InstAssetsStatus status;
    char dir[INST_PATH];  /* the base pack directory in use */
    char cart[INST_PATH]; /* the cartridge image the game maps (resolved through the VFS) */
    const InstDump *dump;
    bool repaired;       /* pack.json was rewritten from a verified cart */
    bool predistributed; /* running from <prog>/base */
    char message[512];
} InstAssets;
/* Startup check (DESIGN 3.2/3.3): cleans interrupted extractions, verifies pack.json and every file
 * in full, repairs a missing pack.json from a verified cart, and falls back to a valid <prog>/base.
 * Data of another pack format is reported as INST_ASSETS_OLDER or INST_ASSETS_NEWER and left untouched.
 * prog may be NULL. */
InstAssetsStatus inst_assets_check(InstAssets *assets, const InstGame *game, const char *user,
                                   const char *prog);

typedef struct {
    atomic_uint_fast64_t done, total;
    atomic_int cancel; /* set by the caller: the extraction stops and leaves no partial tree */
} InstProgress;
/* The mod the VFS mounts over the base pack (cvar fs_game); empty (the default) is vanilla. Takes effect for
 * the next inst_assets_check, which resolves the cartridge image through the VFS. */
void inst_set_fs_game(const char *fs_game);

/* Atomic extraction of a supported ROM into <user>/base (DESIGN 5.2). 0 ok; -1 failed (err); 1
 * cancelled. */
int inst_assets_extract(const InstGame *game, const char *user, const InstRom *rom,
                        InstProgress *progress, char *err, size_t capacity);

/* Test builds only (RAGE_INSTALL_TEST): RAGE_INSTALL_FAIL_AFTER=<bytes>|manifest|rename ends the
 * process with _exit(9) at that point of an extraction. */
#endif
