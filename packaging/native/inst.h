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
/* The members a pack holds in memory: the files of pack.json and the one overlay member after the ROM's end. */
#define INST_MAX_MEMBERS (INST_MAX_FILES + 1)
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

/* ---- the world overlay ---- */
/* Whether the boot has a typed fact for a world stream, asked at extraction for each entry of a group: rom is the
 * stream's cartridge offset, block its unpacked bytes. A group is stored as PNG files only when every non empty entry
 * answers true. Without a check set, no group is converted and the world stays raw. */
typedef bool (*InstWorldFact)(uint32_t rom, const uint8_t *block, size_t size, void *context);
void inst_world_set_fact(InstWorldFact check, void *context);

/* One converted entry as the overlay serves it: the original stream's cartridge offset and bytes, and the overlay's
 * range [lo, hi) holding its unpacked block, which hi leaves without the padding to 8 bytes. */
typedef struct {
    uint32_t group; /* 3 textures, 16 sprites */
    uint32_t rom, bytes;
    uint32_t lo, hi;
} InstWorldRange;
/* The converted entries of the pack, at most capacity of them into out (which may be NULL), and how many there are. */
size_t inst_pack_world_ranges(const InstPack *pack, InstWorldRange *out, size_t capacity);
/* The digest of the world as the ROM holds it, reported only: the overlay is not checked against it. NULL without one. */
const char *inst_pack_world_pristine(const InstPack *pack);
/* The bytes the overlay decoded at open holds in memory, 0 without one. */
size_t inst_pack_overlay_bytes(const InstPack *pack);
/* The folder a pack was opened from: its extracted files, the world texture PNG files among them. NULL for no pack. */
const char *inst_pack_dir(const InstPack *pack);
#ifdef RAGE_INSTALL_TEST
bool inst_test_map_de_widgets(uint8_t *image, size_t bytes);
bool inst_test_map_us_weapon_fields(uint8_t *image, size_t bytes);
bool inst_test_map_eu_widgets(uint8_t *image, size_t bytes);
bool inst_test_map_eu_x_widgets(uint8_t *image, size_t bytes);
bool inst_test_map_eu_x_weapon_fields(uint8_t *image, size_t bytes);
bool inst_test_map_eu_x_catalogue_fields(uint8_t *image, size_t bytes);
#endif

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
    INST_ASSETS_NEWER,
    INST_ASSETS_OLDER, /* extracted by an older build: it is extracted again from a ROM */
    INST_ASSETS_IO
} InstAssetsStatus;
typedef struct {
    InstAssetsStatus status;
    char dir[INST_PATH];  /* the base pack directory in use */
    char cart[INST_PATH]; /* the cartridge image the game maps (resolved through the VFS) */
    const InstDump *dump;
    bool repaired;       /* pack.json was rewritten from a verified cart */
    bool predistributed; /* running from <prog>/base */
    bool runnable;       /* INST_ASSETS_OLDER only: this build still plays the pack named by cart and dump */
    char message[512];
} InstAssets;
/* Startup check (DESIGN 3.2/3.3): cleans interrupted extractions, takes the first usable pack in catalog
 * order by its central directory and pack.json alone (no payload checksum), and falls back to <prog>.
 * Data of another pack format is reported as INST_ASSETS_OLDER or INST_ASSETS_NEWER and left untouched.
 * An older pack of the same format that this build still reads sets runnable. prog may be NULL. */
InstAssetsStatus inst_assets_check(InstAssets *assets, const InstGame *game, const char *user,
                                   const char *prog);

typedef struct {
    atomic_uint_fast64_t done, total;
    atomic_int cancel; /* set by the caller: the extraction stops and leaves no partial tree */
} InstProgress;
/* The mod the VFS mounts over the base pack (cvar fs_game); empty (the default) is vanilla. Takes effect for
 * the next inst_assets_check, which resolves the cartridge image through the VFS. */
int inst_set_fs_game(const char *fs_game);

/* Atomic extraction of a supported ROM into <user>/games/<game_id>/<edition>.pk3 (ZERO rom.z64 retained).
 * 0 ok; -1 failed (err); 1 cancelled. */
int inst_assets_extract(const InstGame *game, const char *user, const InstRom *rom,
                        InstProgress *progress, char *err, size_t capacity);

/* Progress callback signature matching InstImportProgressFn (fraction 0..1, stage text). */
typedef void (*InstExtractProgressFn)(float fraction, const char *stage, void *ctx);

/* Atomic extraction of a supported ROM into <user>/games/<game_id>/<edition>.pk3 with live progress callback.
 * Writes the committed .pk3 path to out_pk3_path (when non-NULL). 0 ok; -1 failed; 1 cancelled. */
int inst_assets_extract_pk3(const InstGame *game, const char *user, const InstRom *rom, InstProgress *progress,
                            InstExtractProgressFn cb, void *cb_ctx, char *out_pk3_path, size_t out_pk3_cap,
                            char *err, size_t capacity);

/* Verifies one .pk3 archive against game's dump table, format version, checksums, and required assets. Reads the
 * whole archive: for an import or a repair, never for a launch.
 * Returns INST_ASSETS_OK on full verification (setting *out_dump when non-NULL). */
InstAssetsStatus inst_assets_verify_pk3(const InstGame *game, const char *pk3_path, const InstDump **out_dump,
                                        char *err, size_t err_cap);

/* True when <user>/games/<game_id>/<edition_id>.pk3 stays as it is: a launch would take it as current, or a newer
 * pack format made it. Reads the central directory and pack.json only. */
bool inst_assets_pack_kept(const InstGame *game, const char *user, const char *edition_id);

/* Test builds only (RAGE_INSTALL_TEST): RAGE_INSTALL_FAIL_AFTER=<bytes>|manifest|rename ends the
 * process with _exit(9) at that point of an extraction. */
#endif
