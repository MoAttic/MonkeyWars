/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The store of the pack audit (inst_packs.h): Rage Wars in games/<game_id>/ and the optional packs in packs/<id>/. */
#define _XOPEN_SOURCE 700
#include "packaging/native/inst_packs.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "motech/pack_archive.h"
#include "motech/pack.h"
#include "motech/status.h"
#include "packaging/native/inst_record.h"
#include "qcommon/com_json.h"

static const MoTechPackEntry k_entries[INST_PACKS_COUNT] = {
    [INST_PACK_RAGE_WARS] = {.id = "ragewars", .title = "Turok Rage Wars", .need = MOTECH_PACK_ESSENTIAL},
    [INST_PACK_TUROK1] = {.id = "turok1", .title = "Turok 1", .need = MOTECH_PACK_OPTIONAL},
    [INST_PACK_TUROK2] = {.id = "turok2", .title = "Turok 2", .need = MOTECH_PACK_OPTIONAL},
    [INST_PACK_TUROK3] = {.id = "turok3", .title = "Turok 3", .need = MOTECH_PACK_OPTIONAL},
    [INST_PACK_GTASA] = {.id = "gtasa", .title = "San Andreas", .need = MOTECH_PACK_OPTIONAL},
};

enum { MANIFEST_LIMIT = 64 << 20, FILE_PATH = 512 };

const MoTechPackEntry *inst_packs_entry(size_t pack)
{
    return &k_entries[pack];
}

/** The place of a pack by its id. The audit names no other. */
static size_t place_of(const char *id)
{
    size_t pack = 0;
    while (pack + 1u < INST_PACKS_COUNT && strcmp(k_entries[pack].id, id) != 0) ++pack;
    return pack;
}

static bool is_file(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/* ---- what a file of the player stands in for ---- */

/** Whether an archive of a mod holds a file. */
static bool archive_holds(const char *path, const char *file)
{
    MoTechArchive *pk3 = nullptr;
    const bool holds = motech_archive_open_file(path, true, &pk3) == MOTECH_OK && motech_archive_holds(pk3, file);
    motech_archive_close(pk3);
    return holds;
}

/** Whether one of the .pk3 files of a folder holds a file. */
static bool archives_hold(const char *folder, const char *file)
{
    DIR *dir = opendir(folder);
    bool holds = false;
    for (const struct dirent *e; dir && !holds && (e = readdir(dir)) != nullptr;) {
        char path[INST_PATH];
        const size_t length = strlen(e->d_name);
        if (e->d_name[0] == '.' || length < 5u || strcmp(e->d_name + length - 4u, ".pk3") != 0) continue;
        if (snprintf(path, sizeof path, "%s/%s", folder, e->d_name) < INST_PATH) holds = archive_holds(path, file);
    }
    if (dir) closedir(dir);
    return holds;
}

/** Whether overrides/ or the mod that is on brings a file. */
static bool player_brings(const InstPacks *packs, const char *file)
{
    char path[INST_PATH];
    if (snprintf(path, sizeof path, "%s/overrides/%s/%s", packs->user, inst_game_id(packs->game), file) < INST_PATH && is_file(path))
        return true;
    if (!packs->mod || !packs->mod[0]) return false;
    if (snprintf(path, sizeof path, "%s/mods/%s/%s", packs->user, packs->mod, file) < INST_PATH && is_file(path)) return true;
    return snprintf(path, sizeof path, "%s/mods/%s", packs->user, packs->mod) < INST_PATH && archives_hold(path, file);
}

/* ---- Rage Wars ---- */

typedef struct {
    const InstPacks *packs;
    InstEdition *editions; /* one for each dump of the catalog, empty for one that was never installed */
    char path[FILE_PATH];
} RageWars;

static void rage_wars_free(RageWars *rage)
{
    for (size_t i = 0; rage->editions && i < rage->packs->game->dump_count; ++i) inst_edition_close(&rage->editions[i]);
    free(rage->editions);
    free(rage);
}

/** Names a file as <edition>.pk3/<path>. */
static const char *rage_wars_expected(void *self, size_t index)
{
    RageWars *rage = self;
    size_t at = 0;
    while (index >= rage->editions[at].count) index -= rage->editions[at++].count;
    const int n = snprintf(rage->path, sizeof rage->path, "%s.pk3/%s", rage->packs->game->dumps[at].id,
                           rage->editions[at].files[index]);
    return n > 0 && (size_t)n < sizeof rage->path ? rage->path : nullptr;
}

/** The edition a path of rage_wars_expected is in, and the file in its pack. */
static size_t edition_of(const InstGame *game, const char *path, const char **file)
{
    for (size_t i = 0; i < game->dump_count; ++i) {
        const size_t length = strlen(game->dumps[i].id);
        if (strncmp(path, game->dumps[i].id, length) != 0 || strncmp(path + length, ".pk3/", 5) != 0) continue;
        *file = path + length + 5u;
        return i;
    }
    return game->dump_count;
}

static int rage_wars_check(void *self, const char *path)
{
    const RageWars *rage = self;
    const char *file = path;
    const size_t at = edition_of(rage->packs->game, path, &file);
    if (at == rage->packs->game->dump_count) return MOTECH_ERR_INVALID;
    const MoTechArchive *pk3 = rage->editions[at].pk3;
    return pk3 && motech_archive_holds(pk3, file) ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/** Nothing stands in for the index of a pack, without which the pack is none. */
static bool rage_wars_covered(void *self, const char *path)
{
    const RageWars *rage = self;
    const char *file = path;
    const size_t at = edition_of(rage->packs->game, path, &file);
    const bool there = at < rage->packs->game->dump_count && rage->editions[at].pk3;
    return there && strcmp(file, INST_PACK_FILE) != 0 && player_brings(rage->packs, file);
}

static int rage_wars_open(const InstPacks *packs, MoTechPackView *out)
{
    const InstGame *game = packs->game;
    RageWars *rage = calloc(1, sizeof *rage);
    if (!rage) return MOTECH_ERR_NOMEM;
    rage->packs = packs;
    rage->editions = calloc(game->dump_count + 1u, sizeof *rage->editions);
    int status = rage->editions ? MOTECH_OK : MOTECH_ERR_NOMEM;
    size_t installed = 0, files = 0;
    for (size_t i = 0; status == MOTECH_OK && i < game->dump_count; ++i) {
        status = inst_edition_open(game, packs->user, game->dumps[i].id, &rage->editions[i]);
        if (status == MOTECH_ERR_NOT_FOUND) status = MOTECH_OK;
        installed += rage->editions[i].pk3 != nullptr;
        files += rage->editions[i].count;
    }
    if (status == MOTECH_OK && !installed) status = MOTECH_ERR_NOT_FOUND;
    if (status != MOTECH_OK) {
        rage_wars_free(rage);
        return status;
    }
    *out = (MoTechPackView){.self = rage,
                            .expected_count = files,
                            .expected = rage_wars_expected,
                            .check = rage_wars_check,
                            .covered = rage_wars_covered};
    return MOTECH_OK;
}

/* ---- the optional packs ---- */

typedef struct {
    const InstPacks *packs;
    MoTechArchive *pk3;
    Com_Json *manifest;
    char path[64]; /* of the manifest */
    const char **files;
    size_t count;
} Optional;

static void optional_free(Optional *pack)
{
    motech_archive_close(pack->pk3);
    Com_JsonFree(pack->manifest);
    free((void *)pack->files);
    free(pack);
}

static const char *optional_expected(void *self, size_t index)
{
    return ((const Optional *)self)->files[index];
}

static int optional_check(void *self, const char *path)
{
    return motech_archive_holds(((const Optional *)self)->pk3, path) ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

static bool optional_covered(void *self, const char *path)
{
    const Optional *pack = self;
    return strcmp(path, pack->path) != 0 && player_brings(pack->packs, path);
}

/** Lists the manifest and what it lists. A pack without its manifest lacks that file. */
static int optional_list(Optional *pack)
{
    void *text = nullptr;
    size_t size = 0;
    const int status = motech_archive_read_unchecked(pack->pk3, pack->path, MANIFEST_LIMIT, &text, &size);
    if (status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND) return status;
    pack->manifest = text ? Com_JsonParse(text, size) : nullptr;
    free(text);
    const Com_Json *files = Com_JsonMember(pack->manifest, "files");
    if (status == MOTECH_OK && !Com_JsonIsObject(files)) return MOTECH_ERR_FORMAT;
    const size_t listed = Com_JsonSize(files);
    pack->files = (const char **)calloc(listed + 1u, sizeof *pack->files);
    if (!pack->files) return MOTECH_ERR_NOMEM;
    pack->files[pack->count++] = pack->path;
    for (size_t i = 0; i < listed; ++i) {
        const char *name = Com_JsonKeyAt(files, i, nullptr);
        if (motech_pack_path_valid(name)) pack->files[pack->count++] = name;
    }
    return MOTECH_OK;
}

static int optional_open(const InstPacks *packs, const char *id, MoTechPackView *out)
{
    char path[INST_PATH];
    if (snprintf(path, sizeof path, "%s/packs/%s/%s.rompack", packs->user, id, id) >= INST_PATH) return MOTECH_ERR_INVALID;
    if (!is_file(path)) return MOTECH_ERR_NOT_FOUND;
    Optional *pack = calloc(1, sizeof *pack);
    if (!pack) return MOTECH_ERR_NOMEM;
    pack->packs = packs;
    if (snprintf(pack->path, sizeof pack->path, "data/%s/extract-manifest.json", id) >= (int)sizeof pack->path) {
        optional_free(pack);
        return MOTECH_ERR_INVALID;
    }
    const int opened = motech_archive_open_file(path, true, &pack->pk3);
    if (opened != MOTECH_OK) (void)fprintf(stderr, "packs: %s cannot be read: %s\n", path, motech_status_name(opened));
    const int status = opened == MOTECH_OK ? optional_list(pack) : MOTECH_ERR_FORMAT;
    if (status != MOTECH_OK) {
        optional_free(pack);
        return status;
    }
    *out = (MoTechPackView){.self = pack,
                            .expected_count = pack->count,
                            .expected = optional_expected,
                            .check = optional_check,
                            .covered = optional_covered};
    return MOTECH_OK;
}

/** Finds the image of an optional pack in a folder. Any region and file form of its game will do. */
static bool find_rom(const char *folder, const char *id, MoaModsRom *out)
{
    DIR *dir = folder && folder[0] ? opendir(folder) : nullptr;
    bool found = false;
    for (const struct dirent *e; dir && !found && (e = readdir(dir)) != nullptr;) {
        char path[INST_PATH];
        if (e->d_name[0] == '.' || snprintf(path, sizeof path, "%s/%s", folder, e->d_name) >= INST_PATH || !is_file(path)) continue;
        *out = (MoaModsRom){0};
        if (moa_mods_identify(path, out) != MOA_MODS_OK || strcmp(out->id, id) != 0) continue;
        found = snprintf(out->path, sizeof out->path, "%s", path) < (int)sizeof out->path;
    }
    if (dir) closedir(dir);
    return found;
}

/* ---- the store ---- */

static int store_open(void *self, const char *id, MoTechPackView *out)
{
    const InstPacks *packs = self;
    return place_of(id) == INST_PACK_RAGE_WARS ? rage_wars_open(packs, out) : optional_open(packs, id, out);
}

static void store_close(void *self, MoTechPackView *view)
{
    (void)self;
    if (view->check == rage_wars_check)
        rage_wars_free(view->self);
    else
        optional_free(view->self);
}

/** An optional pack that is gone is none that the audit asks about. */
static bool store_was_installed(void *self, const char *id)
{
    const InstPacks *packs = self;
    return place_of(id) == INST_PACK_RAGE_WARS && inst_edition_recorded(packs->game, packs->user) != nullptr;
}

static bool store_rom_found(void *self, const char *id)
{
    InstPacks *packs = self;
    const size_t pack = place_of(id);
    if (packs->looking) return false;
    if (packs->asked[pack]) return packs->found[pack];
    packs->asked[pack] = true;
    if (pack == INST_PACK_RAGE_WARS) {
        packs->found[pack] = inst_inbox_finds_rom(packs->user, packs->extra_roms, packs->importer, 1u);
        return packs->found[pack];
    }
    char roms[INST_PATH];
    if (snprintf(roms, sizeof roms, "%s/roms", packs->user) >= INST_PATH) return false;
    packs->found[pack] = find_rom(roms, id, &packs->roms[pack]) || find_rom(packs->extra_roms, id, &packs->roms[pack]);
    return packs->found[pack];
}

static int store_reextract(void *self, const char *id, const MoTechPackResult *lost)
{
    InstPacks *packs = self;
    const size_t pack = place_of(id);
    (void)fprintf(stderr, "packs: %s lost %zu and broke %zu files and is extracted again\n", k_entries[pack].title,
                  lost->missing, lost->corrupt);
    return packs->extract(packs->ctx, pack, pack == INST_PACK_RAGE_WARS ? nullptr : &packs->roms[pack]);
}

static MoTechPackSet the_set(InstPacks *packs)
{
    return (MoTechPackSet){.entries = k_entries,
                           .count = INST_PACKS_COUNT,
                           .store = {.self = packs,
                                     .open = store_open,
                                     .close = store_close,
                                     .was_installed = store_was_installed,
                                     .rom_found = store_rom_found,
                                     .reextract = store_reextract}};
}

int inst_packs_look(InstPacks *packs, MoTechPackResult results[INST_PACKS_COUNT])
{
    const MoTechPackSet set = the_set(packs);
    packs->looking = true;
    const int status = motech_pack_audit(&set, results);
    packs->looking = false;
    return status;
}

bool inst_packs_repairable(InstPacks *packs, size_t pack, const MoTechPackResult *result)
{
    const bool lacks = result->state == MOTECH_PACK_FAILED || result->covered > 0;
    return lacks && store_rom_found(packs, k_entries[pack].id);
}

int inst_packs_repair(InstPacks *packs, size_t pack, MoTechPackResult *result)
{
    const MoTechPackSet set = the_set(packs);
    return motech_pack_audit_one(&set, pack, result);
}

void inst_packs_refuse(InstPacks *packs, size_t pack, const char *why, MoTechPackResult *result, char *reason, size_t capacity)
{
    *result = (MoTechPackResult){.state = MOTECH_PACK_FAILED, .status = MOTECH_ERR_FORMAT, .whole = true};
    result->rom_found = inst_packs_repairable(packs, pack, result);
    char prefix[64];
    const int length = snprintf(prefix, sizeof prefix, "data/%s/pack.json: ", k_entries[pack].id);
    if (length > 0 && (size_t)length < sizeof prefix && strncmp(why, prefix, (size_t)length) == 0) why += length;
    size_t at = 0;
    for (; why[at] && at + 1u < capacity; ++at) {
        reason[at] = why[at] >= ' ' && why[at] <= '~' ? why[at] : '?';
    }
    reason[at] = '\0';
}

MoTechPackVerdict inst_packs_verdict(InstPacks *packs, const MoTechPackResult results[INST_PACKS_COUNT])
{
    const MoTechPackSet set = the_set(packs);
    return motech_pack_verdict(&set, results);
}

const InstDump *inst_packs_edition(const InstPacks *packs, const MoTechPackResult *result)
{
    const InstGame *game = packs->game;
    const char *file = nullptr;
    const size_t at = result->item_count ? edition_of(game, result->items[0], &file) : game->dump_count;
    if (at < game->dump_count) return &game->dumps[at];
    const InstDump *recorded = inst_edition_recorded(game, packs->user);
    return recorded ? recorded : &game->dumps[0];
}
