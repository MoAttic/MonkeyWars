/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The catalog of the additive packs. Every pack below <user>/mods is read once, judged by its paths, its
 * data/<pack>/pack.json and motech_catalog_merge, then by the check that the game set. A pack is taken whole or not at all.
 */
#if !defined(_WIN32)
#define _POSIX_C_SOURCE 200809L /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) */
#endif

#include "assets/pack_additive.h"
#include "assets/pack_moves.h"

#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "assets/pack_pk3.h"
#include "motech/catalog.h"
#include "motech/fs.h"
#include "qcommon/com_json.h"

enum { PATH_BYTES = 4096, WHY_BYTES = 256 };
static const char CHECK_ROOT[] = "@pack";

typedef struct {
    Pack_Additive info;
    Pack_Pk3 *pk3;
    Pack_Arena *arenas;
    Pack_Character *characters;
    Pack_Weapon *weapons;
    Pack_Unlock *unlocks;
} Loaded;

static Loaded **packs;
static size_t pack_count, arena_total;
static bool opened;
static Pack_AdditiveCheckFn second_look;
static void *second_user;

/** Writes the reason of a refusal and returns the status of one. */
[[gnu::format(printf, 3, 4)]] static int refuse(char *why, size_t capacity, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    (void)vsnprintf(why, capacity, format, args);
    va_end(args);
    return MOTECH_ERR_FORMAT;
}

static void loaded_free(Loaded *pack)
{
    if (!pack) return;
    Pack_Pk3Close(pack->pk3);
    for (size_t i = 0; pack->unlocks && i < pack->info.unlock_count; ++i) free(pack->unlocks[i].opens);
    free(pack->unlocks);
    free(pack->weapons);
    free(pack->arenas);
    free(pack->characters);
    free(pack);
}

/* ---- data/<pack>/pack.json ---- */

/** True when the value is an object with every required member and, beside them, only optional ones. */
static bool members(const Com_Json *object, const char *const *required, size_t need, const char *const *optional,
                    size_t may)
{
    if (!Com_JsonIsObject(object)) return false;
    size_t found = 0;
    for (size_t i = 0; i < need; ++i, ++found)
        if (!Com_JsonContains(object, required[i])) return false;
    for (size_t i = 0; i < may; ++i)
        if (Com_JsonContains(object, optional[i])) ++found;
    return Com_JsonSize(object) == found;
}

/** Reads a whole number from low to high. */
static bool whole(const Com_Json *object, const char *key, uint32_t low, uint32_t high, uint32_t *out)
{
    const Com_Json *value = Com_JsonMember(object, key);
    if (!Com_JsonIsNumber(value)) return false;
    const double number = Com_JsonGetNumber(value);
    if (!(number >= low) || number > high || (double)(uint32_t)number != number) return false;
    *out = (uint32_t)number;
    return true;
}

/** Copies a string member of 1 to capacity - 1 bytes without control characters. */
static bool text(const Com_Json *object, const char *key, char *out, size_t capacity)
{
    size_t length = 0;
    const char *value = Com_JsonGetString(Com_JsonMember(object, key), &length);
    if (!value || !length || length >= capacity) return false;
    for (size_t i = 0; i < length; ++i)
        if ((unsigned char)value[i] < 32 || value[i] == 127) return false;
    memcpy(out, value, length + 1);
    return true;
}

static bool is_text(const Com_Json *object, const char *key, const char *expected)
{
    char value[PATH_BYTES];
    return text(object, key, value, sizeof value) && !strcmp(value, expected);
}

static bool entry_id(const Com_Json *object, char out[PACK_ID_BYTES])
{
    return text(object, "id", out, PACK_ID_BYTES) && motech_pack_name_valid(out) && out[0] != '_' && out[0] != '-';
}

/** Copies a path member that names a file of the given kind in the archive. */
static bool file_member(const Pack_Pk3 *pk3, const Com_Json *object, const char *key, MoTechAssetKind kind, char *out,
                        size_t capacity)
{
    return text(object, key, out, capacity) && motech_pack_classify(out) == kind && Pack_Pk3Exists(pk3, out);
}

/** The portrait of an entry, empty when the entry has none. */
static bool portrait_member(const Pack_Pk3 *pk3, const Com_Json *item, char *out, size_t capacity)
{
    out[0] = '\0';
    return !Com_JsonContains(item, "portrait") ||
           file_member(pk3, item, "portrait", MOTECH_ASSET_IMAGE, out, capacity);
}

static bool order_member(const Com_Json *item, uint16_t *out)
{
    uint32_t order = 0;
    if (!whole(item, "order", 0, UINT16_MAX, &order)) return false;
    *out = (uint16_t)order;
    return true;
}

/** The moves of a fighter: one or more different move names. */
static bool moves_valid(const Com_Json *moves)
{
    if (!Com_JsonIsArray(moves) || !Com_JsonSize(moves)) return false;
    for (size_t i = 0; i < Com_JsonSize(moves); ++i) {
        size_t length = 0;
        const char *name = Com_JsonGetString(Com_JsonAt(moves, i), &length);
        if (!name || strlen(name) != length || Pack_MoveSlot(name) < 0) return false;
        for (size_t k = 0; k < i; ++k)
            if (!strcmp(name, Com_JsonGetString(Com_JsonAt(moves, k), nullptr))) return false;
    }
    return true;
}

static int read_character(const Pack_Pk3 *pk3, const Com_Json *item, const char *id, Pack_Character *out)
{
    static const char *const keys[] = {"id", "title", "order", "model", "moves"};
    static const char *const may[] = {"portrait"};
    if (!members(item, keys, 5, may, 1) || !entry_id(item, out->id) ||
        !text(item, "title", out->title, sizeof out->title) || !order_member(item, &out->order) ||
        !file_member(pk3, item, "model", MOTECH_ASSET_MODEL, out->model, sizeof out->model) ||
        !moves_valid(Com_JsonMember(item, "moves")) ||
        !portrait_member(pk3, item, out->portrait, sizeof out->portrait))
        return MOTECH_ERR_FORMAT;
    (void)snprintf(out->pack, sizeof out->pack, "%s", id);
    const size_t prefix = strlen(id);
    memcpy(out->name, id, prefix); /* two ids and the colon fit these bytes */
    out->name[prefix] = ':';
    memcpy(out->name + prefix + 1, out->id, strlen(out->id) + 1);
    return MOTECH_OK;
}

static int read_weapon(const Pack_Pk3 *pk3, const Com_Json *item, const char *id, Pack_Weapon *out)
{
    static const char *const keys[] = {"id", "title", "order", "model"};
    static const char *const may[] = {"portrait"};
    if (!members(item, keys, 4, may, 1) || !entry_id(item, out->id) ||
        !text(item, "title", out->title, sizeof out->title) || !order_member(item, &out->order) ||
        !file_member(pk3, item, "model", MOTECH_ASSET_MODEL, out->model, sizeof out->model) ||
        !portrait_member(pk3, item, out->portrait, sizeof out->portrait))
        return MOTECH_ERR_FORMAT;
    memcpy(out->pack, id, strlen(id) + 1); /* the id of the pack, which fits these bytes */
    return MOTECH_OK;
}

static int read_arena(const Pack_Pk3 *pk3, const Com_Json *item, const char *id, Pack_Arena *out)
{
    static const char *const keys[] = {"id", "title", "order", "level", "modes"};
    static const char *const may[] = {"portrait"};
    const Com_Json *modes = Com_JsonMember(item, "modes");
    if (!members(item, keys, 5, may, 1) || !entry_id(item, out->id) ||
        !text(item, "title", out->title, sizeof out->title) || !order_member(item, &out->order) ||
        !portrait_member(pk3, item, out->portrait, sizeof out->portrait) || !Com_JsonIsArray(modes) ||
        !Com_JsonSize(modes))
        return MOTECH_ERR_FORMAT;
    for (size_t i = 0; i < Com_JsonSize(modes); ++i) {
        size_t length = 0;
        const char *mode = Com_JsonGetString(Com_JsonAt(modes, i), &length);
        if (!mode || length != 4 || memcmp(mode, "frag", 4) != 0) return MOTECH_ERR_FORMAT;
    }
    (void)snprintf(out->pack, sizeof out->pack, "%s", id);
    (void)snprintf(out->name, sizeof out->name, "%s:%s", id, out->id);
    (void)snprintf(out->directory, sizeof out->directory, "levels/%s/%s", id, out->id);
    char level[PACK_DIR_BYTES + 16];
    (void)snprintf(level, sizeof level, "%s/level.json", out->directory);
    return is_text(item, "level", level) && Pack_Pk3Exists(pk3, level) ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/* ---- the unlock steps ---- */

static const char *const LIST_NAMES[PACK_LIST_COUNT] = {"characters", "arenas", "weapons"};

/** The id of one entry of a list of a pack. */
static const char *entry_at(const Pack_Additive *info, Pack_List list, size_t i)
{
    if (list == PACK_LIST_CHARACTERS) return info->characters[i].id;
    return list == PACK_LIST_ARENAS ? info->arenas[i].id : info->weapons[i].id;
}

static size_t entry_count(const Pack_Additive *info, Pack_List list)
{
    if (list == PACK_LIST_CHARACTERS) return info->character_count;
    return list == PACK_LIST_ARENAS ? info->arena_count : info->weapon_count;
}

/** How many steps of the first ones open an entry. */
static size_t openers(const Pack_Unlock *steps, size_t count, Pack_List list, const char *id)
{
    size_t found = 0;
    for (size_t i = 0; i < count; ++i)
        for (size_t k = 0; k < steps[i].open_count; ++k)
            found += steps[i].opens[k].list == list && !strcmp(steps[i].opens[k].id, id);
    return found;
}

/** Reads one entry that a step opens: it stands in its list of this pack. */
static bool read_opened(const Pack_Additive *info, const Com_Json *item, Pack_Opened *out)
{
    static const char *const keys[] = {"list", "id"};
    char list[16];
    if (!members(item, keys, 2, nullptr, 0) || !text(item, "list", list, sizeof list) || !entry_id(item, out->id))
        return false;
    size_t l = 0;
    while (l < PACK_LIST_COUNT && strcmp(list, LIST_NAMES[l]) != 0) ++l;
    if (l == PACK_LIST_COUNT) return false;
    out->list = (Pack_List)l;
    for (size_t i = 0; i < entry_count(info, out->list); ++i)
        if (!strcmp(entry_at(info, out->list, i), out->id)) return true;
    return false;
}

/** Reads step number n. It follows only an earlier step and opens only entries that no step opens already. */
static int read_step(const Pack_Additive *info, const Com_Json *item, Pack_Unlock *steps, size_t n)
{
    static const char *const keys[] = {"id", "title", "needs", "opens"};
    static const char *const need_keys[] = {"of", "count"};
    static const char *const may[] = {"after"};
    static const char *const of_names[] = {"wins", "frags", "matches"};
    Pack_Unlock *step = &steps[n];
    const Com_Json *needs = Com_JsonMember(item, "needs"), *opens = Com_JsonMember(item, "opens");
    char of[16];
    if (!members(item, keys, 4, nullptr, 0) || !entry_id(item, step->id) ||
        !text(item, "title", step->title, sizeof step->title) || !members(needs, need_keys, 2, may, 1) ||
        !text(needs, "of", of, sizeof of) || !whole(needs, "count", 1, 10000, &step->count) ||
        !Com_JsonIsArray(opens) || !Com_JsonSize(opens))
        return MOTECH_ERR_FORMAT;
    size_t o = 0;
    while (o < 3 && strcmp(of, of_names[o]) != 0) ++o;
    if (o == 3) return MOTECH_ERR_FORMAT;
    step->of = (Pack_Need)o;
    bool follows = !Com_JsonContains(needs, "after");
    if (!follows && !text(needs, "after", step->after, sizeof step->after)) return MOTECH_ERR_FORMAT;
    for (size_t i = 0; i < n; ++i) {
        if (!strcmp(steps[i].id, step->id)) return MOTECH_ERR_FORMAT;
        follows = follows || !strcmp(steps[i].id, step->after);
    }
    if (!follows) return MOTECH_ERR_FORMAT;
    step->opens = calloc(Com_JsonSize(opens), sizeof *step->opens);
    if (!step->opens) return MOTECH_ERR_NOMEM;
    for (size_t i = 0; i < Com_JsonSize(opens); ++i) {
        Pack_Opened *opened = &step->opens[i];
        if (!read_opened(info, Com_JsonAt(opens, i), opened) || openers(steps, n + 1, opened->list, opened->id))
            return MOTECH_ERR_FORMAT;
        step->open_count = i + 1; /* counted once it is checked, so it never finds itself */
    }
    return MOTECH_OK;
}

/** Reads the optional steps. Each list keeps at least one entry open from the start. */
static int read_unlocks(Loaded *pack, const Com_Json *root, const char *path, char *why, size_t capacity)
{
    if (!Com_JsonContains(root, "unlocks")) return MOTECH_OK;
    const Com_Json *unlocks = Com_JsonMember(root, "unlocks");
    Pack_Additive *info = &pack->info;
    if (!Com_JsonIsArray(unlocks) || !Com_JsonSize(unlocks))
        return refuse(why, capacity, "%s: unlocks is no list of steps", path);
    pack->unlocks = calloc(Com_JsonSize(unlocks), sizeof *pack->unlocks);
    if (!pack->unlocks) return MOTECH_ERR_NOMEM;
    info->unlocks = pack->unlocks;
    for (size_t i = 0; i < Com_JsonSize(unlocks); ++i) {
        info->unlock_count = i + 1; /* so a refused step is freed too */
        const int status = read_step(info, Com_JsonAt(unlocks, i), pack->unlocks, i);
        if (status == MOTECH_ERR_NOMEM) return status;
        if (status != MOTECH_OK)
            return refuse(why, capacity, "%s: unlock step %u is malformed or names a wrong entry", path, (unsigned)i);
    }
    for (size_t l = 0; l < PACK_LIST_COUNT; ++l) {
        size_t open = 0;
        for (size_t i = 0; i < entry_count(info, (Pack_List)l); ++i)
            open += !openers(pack->unlocks, info->unlock_count, (Pack_List)l, entry_at(info, (Pack_List)l, i));
        if (entry_count(info, (Pack_List)l) && !open)
            return refuse(why, capacity, "%s: every entry of %s is closed at the start", path, LIST_NAMES[l]);
    }
    return MOTECH_OK;
}

/* ---- the lists ---- */

static int by_character_order(const void *a, const void *b)
{
    return ((const Pack_Character *)a)->order - ((const Pack_Character *)b)->order;
}

static int by_arena_order(const void *a, const void *b)
{
    return ((const Pack_Arena *)a)->order - ((const Pack_Arena *)b)->order;
}

static int by_weapon_order(const void *a, const void *b)
{
    return ((const Pack_Weapon *)a)->order - ((const Pack_Weapon *)b)->order;
}

/** Puts the three lists in menu order. An order is used once in its list, and so is the id of a weapon. */
static int sort_lists(Loaded *pack, const char *path, char *why, size_t capacity)
{
    const Pack_Additive *info = &pack->info;
    qsort(pack->characters, info->character_count, sizeof *pack->characters, by_character_order);
    qsort(pack->arenas, info->arena_count, sizeof *pack->arenas, by_arena_order);
    qsort(pack->weapons, info->weapon_count, sizeof *pack->weapons, by_weapon_order);
    for (size_t i = 1; i < info->character_count; ++i)
        if (pack->characters[i].order == pack->characters[i - 1].order)
            return refuse(why, capacity, "%s: two characters share one order", path);
    for (size_t i = 1; i < info->arena_count; ++i)
        if (pack->arenas[i].order == pack->arenas[i - 1].order)
            return refuse(why, capacity, "%s: two arenas share one order", path);
    for (size_t i = 1; i < info->weapon_count; ++i) {
        if (pack->weapons[i].order == pack->weapons[i - 1].order)
            return refuse(why, capacity, "%s: two weapons share one order", path);
        for (size_t k = 0; k < i; ++k)
            if (!strcmp(pack->weapons[i].id, pack->weapons[k].id))
                return refuse(why, capacity, "%s: two weapons share one id", path);
    }
    return MOTECH_OK;
}

/** Fills the pack from the parsed pack.json. */
static int read_members(Loaded *pack, const Com_Json *root, const char *kind, const char *path, char *why, size_t capacity)
{
    static const char *const keys[] = {"schema", "id", "kind", "title", "characters", "arenas", "weapons"};
    static const char *const may[] = {"unlocks"};
    const Com_Json *characters = Com_JsonMember(root, "characters"), *arenas = Com_JsonMember(root, "arenas");
    const Com_Json *weapons = Com_JsonMember(root, "weapons");
    Pack_Additive *info = &pack->info;
    if (!members(root, keys, 7, may, 1) || !is_text(root, "schema", "motech.pack/2") || !is_text(root, "id", info->id) ||
        !is_text(root, "kind", kind) || !text(root, "title", info->title, sizeof info->title) ||
        !Com_JsonIsArray(characters) || !Com_JsonIsArray(arenas) || !Com_JsonIsArray(weapons))
        return refuse(why, capacity, "%s: not a motech.pack/2 %s named %s", path, kind, info->id);
    info->character_count = Com_JsonSize(characters);
    info->arena_count = Com_JsonSize(arenas);
    info->weapon_count = Com_JsonSize(weapons);
    const size_t numbers = PACK_LEVEL_LAST - PACK_LEVEL_FIRST + 1;
    if (info->arena_count > numbers - arena_total)
        return refuse(why, capacity, "%s: %u arenas are too many, %u level numbers are free", path,
                      (unsigned)info->arena_count, (unsigned)(numbers - arena_total));
    pack->characters = calloc(info->character_count + 1, sizeof *pack->characters);
    pack->arenas = calloc(info->arena_count + 1, sizeof *pack->arenas);
    pack->weapons = calloc(info->weapon_count + 1, sizeof *pack->weapons);
    if (!pack->characters || !pack->arenas || !pack->weapons) return MOTECH_ERR_NOMEM;
    info->characters = pack->characters;
    info->arenas = pack->arenas;
    info->weapons = pack->weapons;
    for (size_t i = 0; i < info->character_count; ++i)
        if (read_character(pack->pk3, Com_JsonAt(characters, i), info->id, &pack->characters[i]) != MOTECH_OK)
            return refuse(why, capacity, "%s: character %u is malformed or misses a file", path, (unsigned)i);
    for (size_t i = 0; i < info->arena_count; ++i)
        if (read_arena(pack->pk3, Com_JsonAt(arenas, i), info->id, &pack->arenas[i]) != MOTECH_OK)
            return refuse(why, capacity, "%s: arena %u is malformed or misses its level.json", path, (unsigned)i);
    for (size_t i = 0; i < info->weapon_count; ++i)
        if (read_weapon(pack->pk3, Com_JsonAt(weapons, i), info->id, &pack->weapons[i]) != MOTECH_OK)
            return refuse(why, capacity, "%s: weapon %u is malformed or misses a file", path, (unsigned)i);
    const int status = sort_lists(pack, path, why, capacity);
    if (status != MOTECH_OK) return status;
    for (size_t i = 0; i < info->arena_count; ++i)
        pack->arenas[i].level = (uint32_t)(PACK_LEVEL_FIRST + arena_total + i);
    return read_unlocks(pack, root, path, why, capacity);
}

static int read_manifest(Loaded *pack, const char *kind, char *why, size_t capacity)
{
    char path[PACK_DIR_BYTES];
    (void)snprintf(path, sizeof path, "data/%s/pack.json", pack->info.id);
    void *bytes = nullptr;
    size_t size = 0;
    const int read = Pack_Pk3Read(pack->pk3, path, COM_JSON_MAX_DOCUMENT_BYTES, &bytes, &size);
    if (read == MOTECH_ERR_NOMEM) return read;
    if (read != MOTECH_OK) return refuse(why, capacity, "%s: cannot be read", path);
    Com_Json *root = Com_JsonParse(bytes, size);
    free(bytes);
    const int status = read_members(pack, root, kind, path, why, capacity);
    Com_JsonFree(root);
    return status;
}

/* ---- paths and the catalog ---- */

/** Every path of the archive is canonical and has the pack id as its second part. */
static int check_paths(const Loaded *pack, char *why, size_t capacity)
{
    const size_t length = strlen(pack->info.id);
    for (size_t i = 0; i < Pack_Pk3Count(pack->pk3); ++i) {
        const char *path = Pack_Pk3Name(pack->pk3, i);
        const char *slash = strchr(path, '/');
        if (motech_pack_validate_path(path) != MOTECH_OK || !slash || strncmp(slash + 1, pack->info.id, length) != 0 ||
            slash[1 + length] != '/')
            return refuse(why, capacity, "%s: not a pack path below <folder>/%s/", path, pack->info.id);
    }
    return MOTECH_OK;
}

/** Lets MoTech merge the files, arenas and characters of the pack over the paths that the game editions hold. */
static int merge(const Loaded *pack, const Pack_Pk3 *const *editions, size_t edition_count, char *why, size_t capacity)
{
    const size_t files = Pack_Pk3Count(pack->pk3);
    const size_t total = files + pack->info.arena_count + pack->info.character_count;
    MoTechEntry *entries = calloc(total + files + 1, sizeof *entries);
    MoTechMergedEntry *merged = calloc(total + files + 1, sizeof *merged);
    char (*characters)[PACK_NAME_BYTES] = calloc(pack->info.character_count + 1, sizeof *characters);
    int status = entries && merged && characters ? MOTECH_OK : MOTECH_ERR_NOMEM;
    if (status == MOTECH_OK) {
        size_t n = 0, held = 0;
        MoTechEntry *base = entries + total;
        for (size_t i = 0; i < files; ++i) {
            const char *path = Pack_Pk3Name(pack->pk3, i);
            entries[n++] = (MoTechEntry){.kind = MOTECH_ENTRY_ASSET, .id = path};
            for (size_t e = 0; e < edition_count; ++e)
                if (Pack_Pk3Exists(editions[e], path)) {
                    base[held++] = entries[n - 1];
                    break;
                }
        }
        for (size_t i = 0; i < pack->info.arena_count; ++i)
            entries[n++] = (MoTechEntry){.kind = MOTECH_ENTRY_ARENA, .id = pack->arenas[i].name};
        for (size_t i = 0; i < pack->info.character_count; ++i) {
            (void)snprintf(characters[i], sizeof characters[i], "%s:%s", pack->info.id, pack->characters[i].id);
            entries[n++] = (MoTechEntry){.kind = MOTECH_ENTRY_ROSTER, .id = characters[i]};
        }
        static const MoTechModpackDecl decl = {.capabilities = MOTECH_MOD_ADDITIVE};
        const MoTechEntryTable below = {base, held}, own = {entries, n};
        const MoTechMergeInput input = {.decl = &decl, .base = &below, .mods = &own, .mod_count = 1};
        MoTechMergedEntry bad = {0};
        size_t count = 0;
        status = motech_catalog_merge(&input, merged, total + files, &count, &bad);
        if (status != MOTECH_OK && status != MOTECH_ERR_NOMEM)
            status = refuse(why, capacity, "%s: the catalog refused it (%s)", bad.entry.id ? bad.entry.id : "catalog",
                            motech_status_name(status));
    }
    free(entries);
    free(merged);
    free(characters);
    return status;
}

/* ---- the file system of one archive, for the second look ---- */

static const char *inside(const char *path)
{
    const size_t root = sizeof CHECK_ROOT - 1;
    if (strncmp(path, CHECK_ROOT, root) != 0) return nullptr;
    if (!path[root]) return "";
    return path[root] == '/' ? path + root + 1 : nullptr;
}

static MoTechFsKind one_kind(void *self, const char *path)
{
    const char *rel = inside(path);
    if (!rel) return MOTECH_FS_MISSING;
    if (Pack_Pk3Exists(self, rel)) return MOTECH_FS_FILE;
    return !*rel || Pack_Pk3HasDir(self, rel) ? MOTECH_FS_DIR : MOTECH_FS_MISSING;
}

static int one_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    const char *rel = inside(path);
    return rel ? Pack_Pk3Read(self, rel, max, data, size) : MOTECH_ERR_NOT_FOUND;
}

static int one_list(void *self, const char *dir, MoTechFsNameFn fn, void *user)
{
    const char *rel = inside(dir);
    return rel ? Pack_Pk3ListDir(self, rel, fn, user) : MOTECH_ERR_NOT_FOUND;
}

static int look_again(const Loaded *pack, char *why, size_t capacity)
{
    if (!second_look) return MOTECH_OK;
    const MoTechFs fs = {.self = pack->pk3, .kind = one_kind, .read = one_read, .list = one_list};
    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs) return MOTECH_ERR_NOMEM;
    motech_vfs_set_fs(vfs, &fs);
    int status = motech_vfs_add_layer(vfs, pack->info.id, CHECK_ROOT);
    if (status == MOTECH_OK && !second_look(second_user, vfs, &pack->info, why, capacity)) status = MOTECH_ERR_FORMAT;
    motech_vfs_destroy(vfs);
    return status;
}

/* ---- the folders ---- */

static bool is_file(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/** Finds <id>.rompack and <id>.modpak. Returns how many there are and leaves the path and kind of the last. */
static int find_archive(const char *directory, const char *id, char path[PATH_BYTES], const char **kind)
{
    static const char *const kinds[] = {"rompack", "modpak"};
    int found = 0;
    for (size_t i = 0; i < 2; ++i) {
        char candidate[PATH_BYTES];
        if (snprintf(candidate, sizeof candidate, "%s/%s.%s", directory, id, kinds[i]) >= PATH_BYTES ||
            !is_file(candidate))
            continue;
        memcpy(path, candidate, strlen(candidate) + 1);
        *kind = kinds[i];
        ++found;
    }
    return found;
}

bool Pack_AdditiveFolder(const char *directory, const char *id)
{
    char path[PATH_BYTES];
    const char *kind = nullptr;
    return find_archive(directory, id, path, &kind) > 0;
}

/** The folder of a pack holds its archive and nothing else. */
static int check_folder(const char *directory, const char *id, const char *kind, char *why, size_t capacity)
{
    char archive[PACK_NAME_BYTES];
    (void)snprintf(archive, sizeof archive, "%s.%s", id, kind);
    DIR *dir = opendir(directory);
    if (!dir) return refuse(why, capacity, "%s: the folder cannot be listed", directory);
    int status = MOTECH_OK;
    for (const struct dirent *e; status == MOTECH_OK && (e = readdir(dir)) != nullptr;)
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0 && strcmp(e->d_name, archive) != 0)
            status = refuse(why, capacity, "%s: a loose file beside %s", e->d_name, archive);
    closedir(dir);
    return status;
}

/** Judges one folder. MOTECH_OK takes its pack, MOTECH_ERR_FORMAT refuses it with a reason. */
static int load(const char *directory, const char *id, const Pack_Pk3 *const *editions, size_t edition_count, char *why,
                size_t capacity)
{
    char path[PATH_BYTES];
    const char *kind = nullptr;
    const int archives = find_archive(directory, id, path, &kind);
    if (!archives) return MOTECH_OK;
    if (archives > 1) return refuse(why, capacity, "%s: holds both a rompack and a modpak", directory);
    if (!motech_pack_name_valid(id) || id[0] == '_' || id[0] == '-')
        return refuse(why, capacity, "%s: the folder name is not a pack id", path);
    int status = check_folder(directory, id, kind, why, capacity);
    if (status != MOTECH_OK) return status;
    Loaded **grown = (Loaded **)realloc((void *)packs, (pack_count + 1) * sizeof *grown);
    Loaded *pack = calloc(1, sizeof *pack);
    if (grown) packs = grown;
    if (!grown || !pack) {
        free(pack);
        return MOTECH_ERR_NOMEM;
    }
    (void)snprintf(pack->info.id, sizeof pack->info.id, "%s", id);
    char error[WHY_BYTES] = "";
    pack->pk3 = Pack_Pk3Open(path, error, sizeof error);
    status = pack->pk3 ? check_paths(pack, why, capacity) : refuse(why, capacity, "%s: %s", path, error);
    if (status == MOTECH_OK) status = read_manifest(pack, kind, why, capacity);
    if (status == MOTECH_OK) status = merge(pack, editions, edition_count, why, capacity);
    if (status == MOTECH_OK) status = look_again(pack, why, capacity);
    if (status != MOTECH_OK) {
        loaded_free(pack);
        return status;
    }
    packs[pack_count++] = pack;
    arena_total += pack->info.arena_count;
    return MOTECH_OK;
}

static int by_name(const void *a, const void *b)
{
    return strcmp(*(const char *const *)a, *(const char *const *)b);
}

/** The entry names of a folder, sorted. A missing folder has none. */
static int sorted_names(const char *directory, char ***out, size_t *count)
{
    DIR *dir = opendir(directory);
    if (!dir) return errno == ENOENT ? MOTECH_OK : MOTECH_ERR_IO;
    int status = MOTECH_OK;
    for (const struct dirent *e; status == MOTECH_OK && (e = readdir(dir)) != nullptr;) {
        if (e->d_name[0] == '.') continue;
        char **grown = (char **)realloc((void *)*out, (*count + 1) * sizeof *grown);
        char *copy = malloc(strlen(e->d_name) + 1);
        if (grown) *out = grown;
        if (!grown || !copy) {
            free(copy);
            status = MOTECH_ERR_NOMEM;
        } else {
            memcpy(copy, e->d_name, strlen(e->d_name) + 1);
            (*out)[(*count)++] = copy;
        }
    }
    closedir(dir);
    if (*count > 1) qsort((void *)*out, *count, sizeof **out, by_name);
    return status;
}

int Pack_AdditiveOpen(const char *user_dir, const Pack_Pk3 *const *editions, size_t edition_count)
{
    if (!user_dir || !*user_dir || (edition_count && !editions)) return MOTECH_ERR_INVALID;
    if (opened) return MOTECH_ERR_EXISTS;
    char mods[PATH_BYTES];
    if (snprintf(mods, sizeof mods, "%s/" MOTECH_PACK_MODS_DIR, user_dir) >= PATH_BYTES) return MOTECH_ERR_INVALID;
    opened = true;
    char **names = nullptr;
    size_t count = 0;
    int status = sorted_names(mods, &names, &count);
    for (size_t i = 0; status == MOTECH_OK && i < count; ++i) {
        char directory[PATH_BYTES], why[WHY_BYTES] = "";
        status = snprintf(directory, sizeof directory, "%s/%s", mods, names[i]) < PATH_BYTES
                     ? load(directory, names[i], editions, edition_count, why, sizeof why)
                     : refuse(why, sizeof why, "%s: the folder path is too long", names[i]);
        if (status != MOTECH_OK && status != MOTECH_ERR_NOMEM) {
            (void)fprintf(stderr, "pack: %s is refused: %s\n", names[i], why[0] ? why : motech_status_name(status));
            status = MOTECH_OK;
        }
    }
    for (size_t i = 0; i < count; ++i) free(names[i]);
    free((void *)names);
    if (status != MOTECH_OK) Pack_AdditiveClose();
    return status;
}

void Pack_AdditiveClose(void)
{
    for (size_t i = 0; i < pack_count; ++i) loaded_free(packs[i]);
    free((void *)packs);
    packs = nullptr;
    pack_count = arena_total = 0;
    opened = false;
}

void Pack_AdditiveSetCheck(Pack_AdditiveCheckFn check, void *user)
{
    second_look = check;
    second_user = user;
}

size_t Pack_AdditiveCount(void)
{
    return pack_count;
}

const Pack_Additive *Pack_AdditiveAt(size_t index)
{
    return index < pack_count ? &packs[index]->info : nullptr;
}

Pack_Pk3 *Pack_AdditiveArchive(size_t index)
{
    return index < pack_count ? packs[index]->pk3 : nullptr;
}

const Pack_Arena *Pack_ArenaByLevel(uint32_t level)
{
    for (size_t i = 0; i < pack_count; ++i)
        for (size_t a = 0; a < packs[i]->info.arena_count; ++a)
            if (packs[i]->arenas[a].level == level) return &packs[i]->arenas[a];
    return nullptr;
}

int Pack_ArenaFind(const char *name)
{
    for (size_t i = 0; name && i < pack_count; ++i)
        for (size_t a = 0; a < packs[i]->info.arena_count; ++a)
            if (!strcmp(packs[i]->arenas[a].name, name)) return (int)packs[i]->arenas[a].level;
    return -1;
}

const char *Pack_ArenaName(int level)
{
    const Pack_Arena *arena = level < 0 ? nullptr : Pack_ArenaByLevel((uint32_t)level);
    return arena ? arena->name : nullptr;
}
