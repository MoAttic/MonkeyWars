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

typedef struct MoTechArchive MoTechArchive;

/* The one pack layout this build reads and writes. A pack of any other number is refused, never converted: the player
 * supplies the ROM again and setup extracts it fresh, keeping saves and settings. */
#define INST_FORMAT 1
#define INST_ROM_LIMIT (64u * 1024u * 1024u)
#define INST_PATH 4096

typedef struct InstDump {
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
    const char *game;     /* executable name */
    const char *game_id;  /* game pack id under <USER_DIR>/games/<game_id>/ (e.g. "ragewars") */
    const char *title;    /* the game as the player knows it */
    const char *product;  /* the port's display name */
    const char *package;  /* the distributable package name */
    const char *user_dir; /* stable name for the installed user's data directory */
    const char *version;  /* "<package> <semver> <git sha>" */
    const InstDump *dumps;
    size_t dump_count;
} InstGame;

/* Generated from the project manifest (cmake/install.cmake). */
extern const InstGame inst_game;

/* ---- ROM ---- */
/* A cartridge dump is named z64, v64 or n64 after its byte order, the last being little-endian. A DexDrive save takes
 * the n64 ending too. */
#define INST_ROM_NAME_LE "n64"
#define INST_ROM_EXT_LE ".n64"
#define INST_DEX_DRIVE_EXT ".n64"
#define INST_ROM_DIALOG_EXTS "z64;v64;n64;rom;bin;zip"
typedef enum { INST_ORDER_Z64, INST_ORDER_V64, INST_ORDER_LE } InstOrder;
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
/* The one file of a zip (directories and macOS "__MACOSX/" droppings aside), of at most INST_ROM_LIMIT bytes, which the caller
 * frees. NULL for a zip that is damaged or does not hold exactly one file that is no archive itself, with why in message. */
uint8_t *inst_rom_unzip(const char *path, size_t *size, char *message, size_t capacity);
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

/* The world descriptor of pack.json: the sprites of group 16 of the world member that live as PNG files, and where the
 * overlay holding their unpacked blocks sits. The world textures of group 3 are no part of it: the member keeps their
 * bytes and the installer writes their decoded PNG files beside it (INST_IMAGES_DIR). An entry is a stream the world member no
 * longer stores (its range reads as zeros). A group is in the descriptor whole or not at all. The arrays are heap
 * allocated, a world holds hundreds of entries. */
typedef struct {
    uint32_t index;           /* the entry's place in its group's directory */
    uint32_t start, size;     /* the original stream in the world member: offset and bytes */
    uint32_t id;              /* sprites: the bundle's id */
    char *tags;               /* sprites: one '0' or '1' for each frame, the kind of that frame's picture */
} InstWorldEntry;
/* Room for the one time installer texture strip merge: textures from[] are merged into texture into. */
typedef struct {
    uint32_t into;
    size_t from_count;
    uint32_t *from;
} InstWorldMerge;
/* Room for the UV remap that follows a merge: the texture's coordinates map into the merged one. */
typedef struct {
    uint32_t texture, into;
    uint32_t map[4];
} InstWorldRemap;
typedef struct {
    uint32_t overlay;         /* the cartridge offset the overlay member starts at */
    char pristine[65];        /* the digest of the world member as the ROM holds it, reported only */
    InstWorldEntry *sprites;
    size_t sprite_count;
    InstWorldMerge *merges;
    size_t merge_count;
    InstWorldRemap *remaps;
    size_t remap_count;
} InstWorldDesc;
void inst_world_desc_free(InstWorldDesc *world);

typedef struct {
    int format;
    char game[64];
    char dump[64];
    char dump_sha256[65];
    char source_order[8];
    char extracted[256];
    char beside[64]; /* the version of the whole pack this one stands beside, "" for a whole pack */
    InstFile files[INST_MAX_FILES];
    size_t file_count;
    InstWorldDesc *world; /* optional, owned: released with inst_manifest_release */
} InstManifest;
/* 0: ok; -1: malformed. A format other than INST_FORMAT parses only its first line (format set). A parsed manifest
 * that holds a world descriptor owns it: release it with inst_manifest_release. */
int inst_manifest_parse(const char *text, InstManifest *manifest);
/* Frees what a parsed manifest owns and clears it. */
void inst_manifest_release(InstManifest *manifest);
/* Writes the text form into out; returns its length, or 0 when it does not fit. */
size_t inst_manifest_format(const InstManifest *manifest, char *out, size_t capacity);
/* The text form in a malloc'd string the caller frees, any length; NULL on failure. *length receives its size. */
char *inst_manifest_text(const InstManifest *manifest, size_t *length);
/* A relative path with no "..", no empty, "." or absolute component and no backslash. */
bool inst_safe_path(const char *path);

/* ---- user tree ---- */
/* Resolution: option (--user-dir), else resolved (the install mode's user folder, ShimmyPaths.user_dir). The result
 * ends without a separator. 0 ok, -1 when nothing applies or it is too long. */
int inst_user_dir(char *out, size_t capacity, const char *option, const char *resolved);
/* Resolve the installation base and optionally create it without a user tree. */
int inst_program_base(char *out, size_t capacity, const char *program, bool prepare);
/* Creates the unified user tree: roms/, games/, overrides/, mods/, packs/, downloads/, config/, saves/, cache/, logs/, crashes/. */
int inst_user_prepare(const char *user);
/* Creates the unified user tree plus games/<game_id>/, overrides/<game_id>/, saves/<game_id>/. */
int inst_user_prepare_game(const char *user, const char *game_id);
/* Keeps count rotated logs: name.log -> name.1.log -> ... -> name.<count>.log (dropped). */
void inst_log_rotate(const char *logs, const char *name, int count);

/* ---- assets ---- */
typedef enum {
    INST_ASSETS_OK,
    INST_ASSETS_MISSING,
    INST_ASSETS_DAMAGED,
    INST_ASSETS_OLDER, /* of another format, or extracted by an older build: it is extracted again from a ROM */
    INST_ASSETS_BESIDE, /* a sound pack of only what differs from a whole one, beside which it is mounted */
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
/* Startup check (DESIGN 3.2/3.3): cleans interrupted extractions, takes the first usable pack in catalog
 * order by its central directory and pack.json alone (no payload checksum), and falls back to <prog>.
 * Data of another pack format is reported as INST_ASSETS_OLDER.
 * prog may be NULL. */
InstAssetsStatus inst_assets_check(InstAssets *assets, const InstGame *game, const char *user,
                                   const char *prog);

/* Takes the first pack that is sound but for files the game asks for, once an audit found that the files of the player bring
 * each of them (inst_packs.h). INST_ASSETS_OK with the pack in assets, else the status that assets has. */
InstAssetsStatus inst_assets_check_covered(InstAssets *assets, const InstGame *game, const char *user);

/* The name of the game's folder below games/, overrides/ and saves/. */
const char *inst_game_id(const InstGame *game);

/* The files that every whole pack of Rage Wars holds. */
const char *const *inst_assets_required(size_t *count);

/* What the pack.json of an open pack says. */
typedef struct {
    char stamp[256]; /* the extraction that made the pack, "" for a pack of another format */
    bool media;      /* a whole pack of this version, which holds the files of inst_assets_required */
} InstPackIndex;
/* INST_ASSETS_OK, INST_ASSETS_OLDER, INST_ASSETS_MISSING for a pack with no pack.json or INST_ASSETS_DAMAGED. */
InstAssetsStatus inst_assets_pack_index(const InstGame *game, const MoTechArchive *pk3, InstPackIndex *out);

typedef struct {
    atomic_uint_fast64_t done, total;
    atomic_int cancel; /* set by the caller: the extraction stops and leaves no partial tree */
} InstProgress;

/* Progress callback signature matching InstImportProgressFn (fraction 0..1, stage text). */
typedef void (*InstExtractProgressFn)(float fraction, const char *stage, void *ctx);

/* Atomic extraction of a supported ROM into <user>/games/<game_id>/<edition>.pk3 with live progress callback. While a whole
 * pack of an edition before it in catalog order is installed, the new pack holds only what differs from that one, else it is
 * whole. The pack is verified once before it takes its place. Its light is a step of its own (inst_assets_light).
 * Writes the committed .pk3 path to out_pk3_path (when non-NULL). 0 ok; -1 failed; 1 cancelled. */
int inst_assets_extract_pk3(const InstGame *game, const char *user, const InstRom *rom, InstProgress *progress,
                            InstExtractProgressFn cb, void *cb_ctx, char *out_pk3_path, size_t out_pk3_cap,
                            char *err, size_t capacity);

/* Writes the pack of a supported ROM as <stage>/<edition>.pk3 and installs nothing, for motech/pack_install.h. It stands beside an
 * installed pack as one of inst_assets_extract_pk3 does. progress->cancel stops it at the next file. A failed or cancelled one leaves
 * errno as it was set, ENOSPC for a full disk. 0 ok; -1 failed; 1 cancelled. */
int inst_assets_extract_stage(const InstGame *game, const char *user, const InstRom *rom, InstProgress *progress,
                              InstExtractProgressFn cb, void *cb_ctx, const char *stage, char *err, size_t capacity);

/* The number of the recipe that makes the packs of an edition, which grows when the recipe writes other files. 1 for an edition
 * with no recipe. */
unsigned inst_assets_recipe_number(const char *edition_id);

/* Draws the menu font of a supported ROM in memory (inst_images_build_font), before and without its extraction. 0 ok, the
 * caller frees *rgba; -1 failed, with errno set, also for a dump without a recipe (ENOENT). */
int inst_assets_hud_font(const InstRom *rom, uint8_t **rgba, uint32_t *width, uint32_t *height, uint8_t widths[96]);

/* Makes <user>/games/<game_id>/ragewars-light.pk3, the baked light of the levels, for the edition whose levels the game shows: the first
 * whole pack in catalog order. It keeps one that was made for that edition by the same light files. The game mounts it below every edition,
 * pack, override and mod, so any other light of a level wins. The inbox ends a run that installed a pack with it, and a start of the game
 * asks for it too, so an installed pack gets its light without its ROM. 0 ok, also with no pack or in a program without light files;
 * -1 failed. */
int inst_assets_light(const InstGame *game, const char *user, InstExtractProgressFn cb, void *cb_ctx, char *err, size_t capacity);

/* Verifies one .pk3 archive against game's dump table, format version, checksums, and required assets. Reads the
 * whole archive: for an import or a repair, never for a launch.
 * Returns INST_ASSETS_OK for a whole pack and INST_ASSETS_BESIDE for one that stands beside another, both on full
 * verification (setting *out_dump when non-NULL). */
InstAssetsStatus inst_assets_verify_pk3(const InstGame *game, const char *pk3_path, const InstDump **out_dump,
                                        char *err, size_t err_cap);

/* True when the ROM of an edition needs no extraction: its pack is current and holds every file of its record
 * (inst_record.h), and when it stands beside a whole pack, that one is still installed.
 * Reads the central directories, pack.json and the records only. */
bool inst_assets_pack_kept(const InstGame *game, const char *user, const char *edition_id);

/* Test builds only (RAGE_INSTALL_TEST): RAGE_INSTALL_FAIL_AFTER=<bytes>|manifest|rename ends the
 * process with _exit(9) at that point of an extraction. */
#endif
