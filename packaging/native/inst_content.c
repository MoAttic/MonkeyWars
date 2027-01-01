/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The editions, the ROM reader and the extractors behind the content installer (inst_content.h). */
#define _XOPEN_SOURCE 700
#define _FILE_OFFSET_BITS 64 /* the image of a disc is larger than a long reaches on a 32 bit system */
#include "packaging/native/inst_content.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "moa_example_mods.h"
#include "motech/fs.h"
#include "motech/status.h"
#include "packaging/native/inst_packs.h"
#include "packaging/native/inst_step.h"
#include "packaging/native/inst_version.h"
#include "qcommon/com_format.h"
#include "qcommon/com_note.h"

enum {
    MODS = INST_PACKS_COUNT - 1, /* the packs of other games */
    TITLE_BYTES = 128,
    LEAF_BYTES = 128,
    NAME_BYTES = 64,
    BLOCK_BYTES = 16384, /* a multiple of a word of the cartridge */
    HEADER_BYTES = 0x40,
    CART_AT = 0x3b, /* the id of the cartridge in its header */
    CART_BYTES = 4,
    REVISION_AT = 0x3f,  /* the revision of the cartridge in its header */
    ENDINGS_BYTES = 128, /* the endings of k_endings in one line */
    STEP_WAIT_NS = 2000000, /* how long a step waits for the thread */
    SECOND_NS = 1000000000
};

/** The place below the user folder where the library of the other games writes a pack, before it goes to the stage. */
#define SCRATCH "cache/add_content"

/** A pack that is made from another game. Every region, revision and file form of the game makes the same pack, and MoAExampleMods alone
 * knows them (moa_mods_identify). So the installer has one edition for each pack. */
typedef struct {
    size_t pack; /* INST_PACK_* */
    const char *record; /* the id under which the records of MoTech keep the pack */
} Mod;

static const Mod k_mods[MODS] = {
    {INST_PACK_TUROK1, "eu"}, {INST_PACK_TUROK2, "eu"}, {INST_PACK_TUROK3, "eu"}, {INST_PACK_GTASA, "us"}};

/** The names of files that the list shows. An archive is listed so that its row can ask for the ROM inside. */
static const char *const k_endings[] = {".z64", ".v64", INST_ROM_EXT_LE, ".rom", ".bin", ".chd", ".iso", ".cue", ".zip", ".7z", ".rar"};

/** The texts of one edition. */
typedef struct {
    char title[TITLE_BYTES], folder[LEAF_BYTES];
} Names;

struct InstContent {
    InstContentSetup setup;
    MoTechInstallerConfig config;
    MoTechInstallerEdition *editions; /* those of Rage Wars in the order of the catalog, then the packs of k_mods */
    Names *names;
    size_t rage_count;
};

static void say(const char *what, const char *why)
{
    (void)fprintf(stderr, "content: %s: %s\n", what, why);
}

/* ---- the editions ---- */

static bool digest_read(const char *hex, MoTechDigest *out)
{
    for (size_t i = 0; i < MOTECH_DIGEST_BYTES; ++i) {
        const char byte[3] = {hex[2u * i], hex[2u * i + 1u], '\0'};
        char *end = nullptr;
        out->bytes[i] = (uint8_t)strtoul(byte, &end, 16);
        if (end != byte + 2) return false;
    }
    return true;
}

/** Adds an edition of Rage Wars. A dump with no usable digest is left out. */
static void add_rage_wars(InstContent *content, const InstDump *dump)
{
    const InstGame *game = content->setup.game;
    Names *names = &content->names[content->rage_count];
    MoTechInstallerEdition *out = &content->editions[content->rage_count];
    /* The number is one above that of the recipe, so that the one below it can stand for an older pack. */
    *out = (MoTechInstallerEdition){.edition = {.pack = inst_game_id(game),
                                                .folder = names->folder,
                                                .id = dump->id,
                                                .version = inst_assets_recipe_number(dump->id) + 1u,
                                                .part_count = 1,
                                                .parts = {{.size = dump->size}}},
                                    .title = names->title,
                                    .pack_title = inst_packs_entry(INST_PACK_RAGE_WARS)->title};
    if (!dump->supported || !digest_read(dump->sha256, &out->edition.parts[0].digest)) return;
    Com_Text(names->title, sizeof names->title, "%s, %s", out->pack_title, dump->label);
    Com_Text(names->folder, sizeof names->folder, "games/%s", inst_game_id(game));
    ++content->rage_count;
}

/** What the installer reads in place of an image of another game: the name of the pack that the image makes. So two images of one game
 * are the same to it, whatever their bytes, and it does not hash a disc of several gigabytes. */
static size_t mod_name(const char *id, char out[NAME_BYTES])
{
    Com_Text(out, NAME_BYTES, "an image that makes the pack %s", id);
    return strlen(out);
}

/** Adds the pack of another game. */
static void add_mod(InstContent *content, size_t at, const Mod *mod)
{
    enum { MOD_VERSION = 1 };
    const MoTechPackEntry *entry = inst_packs_entry(mod->pack);
    Names *names = &content->names[at];
    MoTechInstallerEdition *out = &content->editions[at];
    char name[NAME_BYTES];
    *out = (MoTechInstallerEdition){.edition = {.pack = entry->id,
                                                .folder = names->folder,
                                                .id = mod->record,
                                                .version = MOD_VERSION,
                                                .part_count = 1},
                                    .title = names->title,
                                    .pack_title = entry->title};
    Com_Text(names->title, sizeof names->title, "%s", entry->title);
    Com_Text(names->folder, sizeof names->folder, "packs/%s", entry->id);
    out->edition.parts[0].size = mod_name(entry->id, name);
    motech_pack_sha256(name, (size_t)out->edition.parts[0].size, &out->edition.parts[0].digest);
}

/** Lists every edition. */
static bool list_editions(InstContent *content)
{
    const InstGame *game = content->setup.game;
    const size_t most = game->dump_count + MODS;
    content->editions = calloc(most, sizeof *content->editions);
    content->names = calloc(most, sizeof *content->names);
    if (!content->editions || !content->names) return false;
    for (size_t i = 0; i < game->dump_count; ++i) add_rage_wars(content, &game->dumps[i]);
    for (size_t i = 0; i < MODS; ++i) add_mod(content, content->rage_count + i, &k_mods[i]);
    return true;
}

/* ---- the reader of a ROM ---- */

/** A file that is lent to the installer. Its bytes are those of the big-endian image, whatever the order of the file, and for a zip
 * with one ROM those of the ROM inside. An image of another game gives the name of its pack alone (mod_name). */
typedef struct {
    FILE *file;
    uint8_t *bytes;    /* the ROM of a zip or the name of a pack, nullptr for a file that is read as it is */
    uint64_t size, at; /* at is where the file stands */
    size_t flip;       /* what turns the place of a byte into its place in the file, within a word */
    bool cartridge;
    char cart[CART_BYTES + 1]; /* the id of a cartridge */
    unsigned revision;         /* of a cartridge */
    uint64_t file_size;        /* of the file on the disk, for the log */
    MoaModsStatus mod;         /* what the library of the other games says of it, with the image that it names */
    MoaModsRom image;
    char path[INST_PATH];
} Rom;

/** Reads bytes in the order in which the file holds them. */
static bool rom_fetch(Rom *rom, uint64_t from, void *out, size_t size)
{
    if (rom->bytes) {
        memcpy(out, rom->bytes + from, size);
        return true;
    }
    if (rom->at != from && fseeko(rom->file, (off_t)from, SEEK_SET) != 0) return false;
    if (fread(out, 1, size, rom->file) != size) return false;
    rom->at = from + size;
    return true;
}

static int rom_read(void *self, uint64_t at, void *out, size_t size)
{
    Rom *rom = self;
    uint8_t *to = out;
    if (at > rom->size || size > rom->size - at) return MOTECH_ERR_INVALID;
    if (!rom->flip) return rom_fetch(rom, at, out, size) ? MOTECH_OK : MOTECH_ERR_IO;
    while (size > 0) {
        uint8_t block[BLOCK_BYTES];
        const uint64_t from = at - at % CART_BYTES;
        const size_t skip = (size_t)(at - from);
        const uint64_t left = rom->size - from;
        const size_t held = left < sizeof block ? (size_t)left : sizeof block;
        if (!rom_fetch(rom, from, block, held)) return MOTECH_ERR_IO;
        const size_t taken = held - skip < size ? held - skip : size;
        for (size_t i = 0; i < taken; ++i) to[i] = block[(skip + i) ^ rom->flip];
        to += taken;
        at += taken;
        size -= taken;
    }
    return MOTECH_OK;
}

/** Unpacks the ROM of a zip by the rule of the first start (inst_rom_unzip) and puts its first bytes into head. A zip that the
 * rule refuses stays as it is, and the installer names it an archive. */
static void rom_unzip(Rom *rom, uint8_t head[HEADER_BYTES])
{
    char why[256] = "";
    size_t size = 0;
    if (memcmp(head, "PK\3\4", 4) != 0 && memcmp(head, "PK\5\6", 4) != 0) return;
    rom->bytes = inst_rom_unzip(rom->path, &size, why, sizeof why);
    if (!rom->bytes) {
        say(rom->path, why);
        return;
    }
    rom->size = size;
    rom->at = size < HEADER_BYTES ? size : HEADER_BYTES;
    memset(head, 0, HEADER_BYTES);
    memcpy(head, rom->bytes, (size_t)rom->at);
}

/** Looks at the size and the first bytes of a file. */
static bool rom_look(Rom *rom)
{
    uint8_t head[HEADER_BYTES] = {0};
    if (fseeko(rom->file, 0, SEEK_END) != 0) return false;
    const off_t size = ftello(rom->file);
    if (size < 0 || fseeko(rom->file, 0, SEEK_SET) != 0) return false;
    rom->size = rom->file_size = (uint64_t)size;
    rom->at = fread(head, 1, sizeof head, rom->file);
    if (ferror(rom->file)) return false;
    rom_unzip(rom, head);
    InstOrder order = INST_ORDER_Z64;
    const bool sized = rom->at == sizeof head && rom->size % CART_BYTES == 0;
    rom->cartridge = sized && inst_normalise(head, sizeof head, &order) == 0;
    if (rom->cartridge) {
        memcpy(rom->cart, head + CART_AT, CART_BYTES);
        rom->revision = head[REVISION_AT];
    }
    if (rom->cartridge && order == INST_ORDER_V64) rom->flip = 1;
    if (rom->cartridge && order == INST_ORDER_LE) rom->flip = 3;
    return true;
}

/** Tells whether a cartridge is a release of Rage Wars. */
static bool is_rage_wars(const InstGame *game, const Rom *rom)
{
    for (size_t i = 0; rom->cartridge && i < game->dump_count; ++i)
        if (strncmp(rom->cart, game->dumps[i].cart, CART_BYTES - 1) == 0) return true;
    return false;
}

/** The name of a file without its folders. */
static const char *leaf_of(const char *path)
{
    const char *name = path;
    for (const char *c = path; *c; ++c)
        if (*c == '/' || *c == '\\') name = c + 1;
    return name;
}

/** Writes the line of the session log for a file: its name without the folders, its size, the cartridge in its header and what the
 * installer makes of it. A player sends the log when a file is not taken. */
static void note_rom(const Rom *rom, const char *status, const char *why)
{
    char cartridge[64] = "", id[CART_BYTES + 1] = "";
    for (size_t i = 0; rom->cartridge && i < CART_BYTES; ++i) id[i] = rom->cart[i] > ' ' && rom->cart[i] <= '~' ? rom->cart[i] : (char)'-';
    if (rom->cartridge) Com_Text(cartridge, sizeof cartridge, " cartridge %s revision %u,", id, rom->revision);
    const bool told = why && why[0];
    const char *colon = told ? ": " : "";
    Com_Note("content: %s: %llu bytes,%s %s%s%s", leaf_of(rom->path), (unsigned long long)rom->file_size, cartridge,
             status, colon, told ? why : "");
}

/** Logs what the library of the other games said of a file. */
static void note_identified(const Rom *rom)
{
    char status[160] = "";
    switch (rom->mod) {
    case MOA_MODS_OK:
        Com_Text(status, sizeof status, "recognized as %s %s", rom->image.id, rom->image.serial);
        note_rom(rom, status, nullptr);
        return;
    case MOA_MODS_UNSUPPORTED: note_rom(rom, "unsupported", rom->image.message); return;
    case MOA_MODS_DAMAGED: note_rom(rom, "damaged", rom->image.message); return;
    case MOA_MODS_UNKNOWN: note_rom(rom, "not an image of another game", nullptr); return;
    case MOA_MODS_BUSY: note_rom(rom, "not identified", "the library of the other games is busy"); return;
    case MOA_MODS_INVALID:
    case MOA_MODS_STOPPED:
    case MOA_MODS_FAILED: note_rom(rom, "identify failed", rom->image.message); return;
    }
}

/** Asks the library whether a file is an image of another game. One that is, also one that it refuses, is read as a name from here on. */
static bool rom_name_mod(Rom *rom)
{
    rom->mod = moa_mods_identify(rom->path, &rom->image);
    if (rom->mod == MOA_MODS_UNKNOWN || rom->mod == MOA_MODS_FAILED) return true;
    if (rom->mod == MOA_MODS_BUSY) return false;
    char name[NAME_BYTES];
    const size_t size = mod_name(rom->mod == MOA_MODS_OK ? rom->image.id : "of no game", name);
    uint8_t *bytes = malloc(size);
    if (!bytes) return false;
    memcpy(bytes, name, size);
    free(rom->bytes);
    rom->bytes = bytes;
    rom->size = size;
    rom->flip = 0;
    return true;
}

static void rom_close(Rom *rom)
{
    if (rom->file && fclose(rom->file) != 0) say(rom->path, strerror(errno));
    free(rom->bytes);
    free(rom);
}

static int content_open(void *self, const char *path, MoTechArchiveSource *out)
{
    const InstContent *content = self;
    Rom *rom = calloc(1, sizeof *rom);
    if (!rom) return MOTECH_ERR_NOMEM;
    const int n = snprintf(rom->path, sizeof rom->path, "%s", path);
    if (n > 0 && (size_t)n < sizeof rom->path) rom->file = fopen(path, "rb");
    bool good = rom->file && rom_look(rom);
    if (!good) {
        note_rom(rom, "cannot be read", strerror(errno));
    } else if (is_rage_wars(content->setup.game, rom)) {
        note_rom(rom, "Rage Wars, its digest decides", nullptr);
    } else {
        good = rom_name_mod(rom);
        note_identified(rom);
    }
    if (!good) {
        rom_close(rom);
        return MOTECH_ERR_IO;
    }
    *out = (MoTechArchiveSource){.self = rom, .size = rom->size, .read = rom_read};
    return MOTECH_OK;
}

static void content_close(void *self, MoTechArchiveSource *rom)
{
    (void)self;
    rom_close(rom->self);
}

/** Why a file that no edition takes is refused. */
static MoTechInstallerGuess guess_of(const InstGame *game, const Rom *rom)
{
    static const MoTechInstallerGuess damaged = {.damaged = true, .reason = "no good dump of this cartridge"};
    static const MoTechInstallerGuess unsupported = {.reason = "this release is not supported"};
    if (rom->mod == MOA_MODS_UNSUPPORTED || rom->mod == MOA_MODS_DAMAGED)
        return (MoTechInstallerGuess){.damaged = rom->mod == MOA_MODS_DAMAGED, .reason = rom->image.message};
    if (!is_rage_wars(game, rom)) return (MoTechInstallerGuess){0};
    for (size_t i = 0; i < game->dump_count; ++i)
        if (strcmp(game->dumps[i].cart, rom->cart) == 0) return game->dumps[i].supported ? damaged : unsupported;
    return unsupported;
}

static MoTechInstallerGuess content_guess(void *self, const MoTechArchiveSource *source)
{
    const InstContent *content = self;
    const Rom *rom = source->self;
    const MoTechInstallerGuess guess = guess_of(content->setup.game, rom);
    if (guess.reason) note_rom(rom, "refused", guess.reason);
    return guess;
}

/* ---- the work on its thread ---- */

typedef struct Work Work;

/** Work that a thread does while the game draws. */
struct Work {
    const InstContent *content;
    const MoTechInstallerEdition *edition; /* nullptr for the light of the levels */
    const char *rom, *stage;
    const char *serial; /* of the image of another game */
    int (*run)(Work *work);
    pthread_t thread;
    InstProgress progress; /* whose cancel stops it */
    char shown[INST_STEP_FILE_CAP]; /* the file that the last step told */
    pthread_mutex_t lock;  /* over the rest */
    pthread_cond_t changed;
    char file[INST_STEP_FILE_CAP];
    float fraction;
    bool done;
    int status;
};

/** Tells the step what the thread does now. */
static void work_tell(Work *work, const char *file, float fraction)
{
    (void)pthread_mutex_lock(&work->lock);
    if (file) inst_step_file(work->file, file);
    work->fraction = fraction;
    (void)pthread_mutex_unlock(&work->lock);
}

/** Takes a report of an import (inst_step.h). */
static void work_progress(float fraction, const char *text, void *ctx)
{
    InstStep step;
    const bool named = inst_step_parse(text, &step) && step.activity != INST_STEP_INDEXING;
    work_tell(ctx, named ? step.file : nullptr, fraction);
}

/** Takes a report of the library of the other games. */
static bool mod_progress(const MoaModsProgress *at, void *ctx)
{
    Work *work = ctx;
    work_tell(work, at->file, at->fraction);
    return !atomic_load(&work->progress.cancel);
}

/** What an extraction that failed is to the installer. The writers leave the reason of a full disk in errno. */
static int failure(const char *what, const char *why, int error)
{
    say(what, why);
    if (error == ENOSPC) return MOTECH_ERR_FULL;
    return error == ENOMEM ? MOTECH_ERR_NOMEM : MOTECH_ERR_IO;
}

/** Writes the pack of an edition of Rage Wars to the stage. */
static int run_rage_wars(Work *work)
{
    const InstContentSetup *setup = &work->content->setup;
    InstRom rom;
    char err[512] = "";
    if (inst_rom_load(&rom, setup->game, work->rom) != INST_ROM_SUPPORTED) {
        say(work->rom, rom.message);
        inst_rom_free(&rom);
        return MOTECH_ERR_FORMAT;
    }
    errno = 0;
    const int rc = inst_assets_extract_stage(setup->game, setup->user, &rom, &work->progress, work_progress, work, work->stage, err,
                                             sizeof err);
    const int error = errno;
    inst_rom_free(&rom);
    if (rc == 0) return MOTECH_OK;
    return failure(work->rom, rc > 0 ? "stopped" : err, error);
}

/** Has the library write a pack below the scratch folder, and moves it to the stage. */
static int make_mod(Work *work, const char *scratch)
{
    const MoTechFs *fs = work->content->config.store.fs;
    const Mod *mod = &k_mods[(size_t)(work->edition - work->content->editions) - work->content->rage_count];
    const MoTechPackEntry *entry = inst_packs_entry(mod->pack);
    char to[INST_PATH];
    MoaModsScan *scan = calloc(1, sizeof *scan);
    if (!scan) return MOTECH_ERR_NOMEM;
    MoaModsRom *rom = &scan->roms[0];
    scan->count = 1;
    *rom = (MoaModsRom){.id = entry->id, .title = entry->title, .serial = work->serial};
    const int named = snprintf(rom->path, sizeof rom->path, "%s", work->rom);
    const int placed = snprintf(to, sizeof to, "%s/%s.rompack", work->stage, entry->id);
    int status = MOTECH_ERR_INVALID;
    if (named < (int)sizeof rom->path && placed < (int)sizeof to) {
        const MoaModsFolders folders = {.roms = scratch, .user = scratch};
        errno = 0;
        const bool made = moa_mods_install(&folders, scan, mod_progress, work) == MOA_MODS_OK;
        const int error = errno;
        const char *why = rom->message[0] ? rom->message : "stopped";
        status = made ? fs->move(fs->self, rom->pack_path, to) : failure(work->rom, why, error);
    }
    free(scan);
    return status;
}

/** Writes the pack of another game to the stage. */
static int run_mod(Work *work)
{
    const MoTechFs *fs = work->content->config.store.fs;
    char scratch[INST_PATH];
    if (snprintf(scratch, sizeof scratch, "%s/" SCRATCH, work->content->setup.user) >= (int)sizeof scratch) return MOTECH_ERR_INVALID;
    int status = fs->remove_all(fs->self, scratch);
    if (status == MOTECH_OK) status = (fs->mkdir)(fs->self, scratch);
    if (status != MOTECH_OK) return status;
    status = make_mod(work, scratch);
    if (fs->remove_all(fs->self, scratch) != MOTECH_OK) say(scratch, "the next extraction removes it");
    return status;
}

/** Bakes the light of the levels. The packs play without it. */
static int run_light(Work *work)
{
    const InstContentSetup *setup = &work->content->setup;
    char err[512] = "";
    if (inst_assets_light(setup->game, setup->user, work_progress, work, err, sizeof err) == 0) return MOTECH_OK;
    say("the levels keep the light they have", err);
    return MOTECH_ERR_IO;
}

static void *work_thread(void *ctx)
{
    Work *work = ctx;
    const int status = work->run(work);
    (void)pthread_mutex_lock(&work->lock);
    work->status = status;
    work->done = true;
    (void)pthread_cond_signal(&work->changed);
    (void)pthread_mutex_unlock(&work->lock);
    return nullptr;
}

/** Starts a copy of the work on a thread. */
static int work_start(const Work *from, void **out)
{
    Work *work = malloc(sizeof *work);
    *out = nullptr;
    if (!work) return MOTECH_ERR_NOMEM;
    *work = *from;
    const bool locked = pthread_mutex_init(&work->lock, nullptr) == 0;
    const bool waits = locked && pthread_cond_init(&work->changed, nullptr) == 0;
    if (waits && pthread_create(&work->thread, nullptr, work_thread, work) == 0) {
        *out = work;
        return MOTECH_OK;
    }
    if (waits) (void)pthread_cond_destroy(&work->changed);
    if (locked) (void)pthread_mutex_destroy(&work->lock);
    free(work);
    return MOTECH_ERR_NOMEM;
}

static int content_begin(void *self, const MoTechInstallerJob *job, void **work)
{
    const InstContent *content = self;
    const Rom *rom = job->roms[0].self;
    const bool rage_wars = (size_t)(job->edition - content->editions) < content->rage_count;
    const Work from = {.content = content,
                       .edition = job->edition,
                       .rom = rom->path,
                       .stage = job->stage,
                       .serial = rom->image.serial,
                       .run = rage_wars ? run_rage_wars : run_mod};
    return work_start(&from, work);
}

/** Waits for the end of the work, at most a short while, so that a caller that asks in a loop does not keep a processor busy. */
static void work_wait(Work *work)
{
    struct timespec until = {0};
    if (work->done || clock_gettime(CLOCK_REALTIME, &until) != 0) return;
    until.tv_nsec += STEP_WAIT_NS;
    if (until.tv_nsec >= SECOND_NS) {
        until.tv_nsec -= SECOND_NS;
        ++until.tv_sec;
    }
    (void)pthread_cond_timedwait(&work->changed, &work->lock, &until);
}

static int content_step(void *self, MoTechInstallerProgress *out)
{
    Work *work = self;
    (void)pthread_mutex_lock(&work->lock);
    work_wait(work);
    memcpy(work->shown, work->file, sizeof work->shown);
    *out = (MoTechInstallerProgress){
        .file = work->shown[0] ? work->shown : nullptr, .fraction = work->fraction, .done = work->done};
    const int status = work->done ? work->status : MOTECH_OK;
    (void)pthread_mutex_unlock(&work->lock);
    return status;
}

static void content_end(void *self)
{
    Work *work = self;
    atomic_store(&work->progress.cancel, 1);
    if (pthread_join(work->thread, nullptr) != 0) {
        say("the thread of an extraction", "it does not end");
        abort(); /* it still writes to what is freed next */
    }
    (void)pthread_cond_destroy(&work->changed);
    (void)pthread_mutex_destroy(&work->lock);
    free(work);
}

int inst_content_light(InstContent *content, void **work)
{
    const Work from = {.content = content, .run = run_light};
    return work_start(&from, work);
}

/* ---- the config ---- */

static MoTechInstallStore store_of(const char *user)
{
    return (MoTechInstallStore){.fs = motech_fs_host(), .root = user, .work = INST_CONTENT_WORK};
}

/** Logs the build and the endings that the list shows, so that a log tells which installer a player ran and why a file is not listed. */
static void note_installer(const InstGame *game)
{
    char endings[ENDINGS_BYTES] = "";
    for (size_t i = 0, used = 0; i < sizeof k_endings / sizeof k_endings[0]; ++i, used = strlen(endings))
        Com_Text(endings + used, sizeof endings - used, " %s", k_endings[i]);
    Com_Note("content: %s lists files that end in%s", game->version, endings);
}

InstContent *inst_content_open(const InstContentSetup *setup)
{
    InstContent *content = calloc(1, sizeof *content);
    if (!content) return nullptr;
    content->setup = *setup;
    if (!list_editions(content)) {
        inst_content_close(content);
        return nullptr;
    }
    content->config = (MoTechInstallerConfig){.store = store_of(setup->user),
                                              .editions = content->editions,
                                              .edition_count = content->rage_count + MODS,
                                              .places = setup->places,
                                              .place_count = setup->place_count,
                                              .endings = k_endings,
                                              .ending_count = sizeof k_endings / sizeof k_endings[0],
                                              .host = {.self = content,
                                                       .open = content_open,
                                                       .close = content_close,
                                                       .guess = content_guess,
                                                       .begin = content_begin,
                                                       .step = content_step,
                                                       .end = content_end},
                                              .in_match = setup->in_match,
                                              .release = inst_build_version};
    if (setup->place_count > 0) note_installer(setup->game);
    return content;
}

const MoTechInstallerConfig *inst_content_config(const InstContent *content)
{
    return &content->config;
}

void inst_content_close(InstContent *content)
{
    if (!content) return;
    free(content->editions);
    free(content->names);
    free(content);
}

/* ---- the start of the game ---- */

int inst_content_recover(const char *user)
{
    const MoTechInstallStore store = store_of(user);
    size_t pending = 0;
    const int status = motech_install_recover(&store, &pending);
    if (status != MOTECH_OK) say("an earlier install is not finished", motech_status_name(status));
    if (pending > 0) (void)fprintf(stderr, "content: %zu installs wait for a file that is open\n", pending);
    return status;
}

/** Drops the record of an edition whose pack the start made again, so that it can be recorded as it is now. */
static bool drop_record(const MoTechInstallStore *store, const MoTechInstallEdition *edition)
{
    char path[INST_PATH];
    const int n = snprintf(path, sizeof path, "%s/%s/%s.%s.install", store->root, store->work, edition->pack, edition->id);
    return n < (int)sizeof path && store->fs->remove_all(store->fs->self, path) == MOTECH_OK;
}

/** Records the pack of one edition as it stands. */
static bool adopt(const InstContent *content, size_t at)
{
    const MoTechInstallStore *store = &content->config.store;
    const InstContentSetup *setup = &content->setup;
    const bool rage_wars = at < content->rage_count;
    MoTechInstallEdition edition = content->editions[at].edition;
    char leaf[LEAF_BYTES], path[INST_PATH];
    const char *stem = rage_wars ? edition.id : edition.pack;
    const char *ending = rage_wars ? ".pk3" : ".rompack";
    const int named = snprintf(leaf, sizeof leaf, "%s%s", stem, ending);
    const int placed = snprintf(path, sizeof path, "%s/%s/%s", setup->user, edition.folder, leaf);
    if (named >= (int)sizeof leaf || placed >= (int)sizeof path) return false;
    if (store->fs->kind(store->fs->self, path) != MOTECH_FS_FILE) return false;
    if (rage_wars && !inst_assets_pack_kept(setup->game, setup->user, edition.id)) --edition.version;
    MoTechInstallState state = MOTECH_INSTALL_ABSENT;
    int status = motech_install_state(store, &edition, &state);
    const bool settled = state == MOTECH_INSTALL_SAME || state == MOTECH_INSTALL_BROKEN;
    if (settled) return false;
    if (state == MOTECH_INSTALL_OUTDATED && !drop_record(store, &edition)) return false;
    const char *const files[] = {leaf};
    if (status == MOTECH_OK) status = motech_install_adopt(store, &edition, files, 1);
    if (status != MOTECH_OK) say(path, motech_status_name(status));
    return status == MOTECH_OK;
}

size_t inst_content_adopt(const InstGame *game, const char *user)
{
    InstContent *content = inst_content_open(&(InstContentSetup){.game = game, .user = user});
    size_t adopted = 0;
    for (size_t i = 0; content && i < content->config.edition_count; ++i) adopted += adopt(content, i);
    inst_content_close(content);
    return adopted;
}
