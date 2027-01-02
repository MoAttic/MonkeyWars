/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The catalog of the additive packs. Every pack below <user>/packs is read once, judged by its paths, its
 * data/<pack>/pack.json and motech_catalog_merge, then by the check that the game set. An entry that does not fit is hidden
 * and the rest of its pack is taken.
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

#include "motech/pack_archive.h"
#include "motech/catalog.h"
#include "motech/character_pack.h"
#include "motech/fs.h"
#include "qcommon/com_format.h"
#include "qcommon/com_json.h"

enum { PATH_BYTES = 4096, WHY_BYTES = 256, FADE_MOST_MS = 600000 };
static const char CHECK_ROOT[] = "@pack";

/* The lists of pack.json that are this game's own, which MoTech leaves to it. */
static const char *const GAME_LIST_NAMES[] = {"arenas", "weapons", "ammo_pools", "unlocks", "earned_only"};
static const MoTechPackLists GAME_LISTS = {.names = GAME_LIST_NAMES, .count = 5};

static_assert((int)MOTECH_PACK_ID_MAX == (int)PACK_ID_BYTES, "an id of the envelope fits an entry");
static_assert(sizeof((Pack_Character){0}.model) == MOTECH_PACK_PATH_MAX, "a path of the envelope fits a character");

typedef struct {
    Pack_Additive info;
    MoTechCharacterPack envelope; /* what MoTech read of pack.json: its name and its characters */
    MoTechArchive *pk3;
    Pack_Arena *arenas;
    Pack_Track *tracks;
    Pack_Character *characters;
    Pack_Weapon *weapons;
    Pack_AmmoPool *pools;
    Pack_Unlock *unlocks;
    Pack_Hidden *hidden; /* room for every entry that pack.json names */
} Loaded;

static Loaded **packs;
static Loaded *judged; /* the pack that the second look has in hand */
static size_t pack_count, arena_total;

/* A folder that the last open left out, and why. */
typedef struct {
    char id[PACK_ID_BYTES];
    char why[WHY_BYTES];
} Refusal;

static Refusal *refusals;
static size_t refusal_count;
static Pack_AdditiveCheckFn second_look;
static void *second_user;
static Pack_AdditiveSwitchFn pack_switch;
static void *switch_user;

/** Writes the reason of a refusal and returns the status of one. */
[[gnu::format(printf, 3, 4)]] static int refuse(char *why, size_t capacity, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(why, capacity, format, args);
    va_end(args);
    if (length < 0 && capacity) why[0] = '\0'; /* a long reason is cut, a failed one is empty */
    return MOTECH_ERR_FORMAT;
}

static void loaded_free(Loaded *pack)
{
    if (!pack) return;
    motech_archive_close(pack->pk3);
    for (size_t i = 0; pack->unlocks && i < pack->info.unlock_count; ++i) free(pack->unlocks[i].opens);
    free(pack->unlocks);
    free(pack->hidden);
    for (size_t i = 0; pack->weapons && i < pack->info.weapon_count; ++i) Pack_WeaponFree(&pack->weapons[i].spec);
    free(pack->weapons);
    free(pack->pools);
    free(pack->arenas);
    free(pack->tracks);
    free(pack->characters);
    motech_character_pack_free(&pack->envelope);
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
    if (!text(object, "id", out, PACK_ID_BYTES) || !motech_pack_name_valid(out)) return false;
    return out[0] != '_' && out[0] != '-';
}

/** Copies a path member that names a file of the given kind in the archive. */
static bool file_member(const MoTechArchive *pk3, const Com_Json *object, const char *key, MoTechAssetKind kind, char *out,
                        size_t capacity)
{
    return text(object, key, out, capacity) && motech_pack_classify(out) == kind && motech_archive_holds(pk3, out);
}

/** The portrait of an entry, empty when the entry has none. */
static bool portrait_member(const MoTechArchive *pk3, const Com_Json *item, char *out, size_t capacity)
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

/** Reads an optional number from low to high and leaves the value as it is when there is none. */
static bool share_member(const Com_Json *object, const char *key, double low, double high, float *out)
{
    if (!Com_JsonContains(object, key)) return true;
    const Com_Json *value = Com_JsonMember(object, key);
    if (!Com_JsonIsNumber(value)) return false;
    const double number = Com_JsonGetNumber(value);
    if (!(number >= low && number <= high)) return false;
    *out = (float)number;
    return true;
}

/** True when the game knows every move that a character lists. MoTech checks that it lists some, each once. */
static bool moves_known(const Com_Json *moves)
{
    for (size_t i = 0; i < Com_JsonSize(moves); ++i)
        if (Pack_MoveSlot(Com_JsonGetString(Com_JsonAt(moves, i), nullptr)) < 0) return false;
    return true;
}

/** Writes "<pack>:<id>", which fits PACK_NAME_BYTES. */
static void entry_name(const char *pack, const char *id, char out[PACK_NAME_BYTES])
{
    Com_Text(out, PACK_NAME_BYTES, "%s:%s", pack, id);
}

/** True when the archive holds a file that an entry may leave out. */
static bool there_or_none(const MoTechArchive *pk3, const char *path)
{
    return !path[0] || motech_archive_holds(pk3, path);
}

/** Why a character that MoTech read hides, nullptr for a good one. */
static const char *character_fault(const MoTechArchive *pk3, const Com_Json *item, const MoTechPackCharacter *entry)
{
    if (entry->hidden) return entry->fault.text;
    if (!moves_known(Com_JsonMember(item, "moves"))) return "it lists a move that the game does not know";
    if (!there_or_none(pk3, entry->portrait) || !motech_archive_holds(pk3, entry->model))
        return "the pack lacks its model or its portrait";
    const bool shown = there_or_none(pk3, entry->preview_model) && there_or_none(pk3, entry->preview_clips);
    return shown ? nullptr : "the pack lacks its preview_model or its preview_clips";
}

/** @return The character of the game for an entry of a pack. */
static Pack_Character character_of(const char *pack, const MoTechPackCharacter *entry)
{
    const MoTechPackPreview *seen = &entry->preview;
    Pack_Character out = {.preview = {seen->yaw, seen->zoom, seen->right, seen->up}, .order = entry->order, .boss = entry->boss};
    Com_Text(out.pack, sizeof out.pack, "%s", pack);
    Com_Text(out.id, sizeof out.id, "%s", entry->id);
    Com_Text(out.title, sizeof out.title, "%s", entry->title);
    Com_Text(out.model, sizeof out.model, "%s", entry->model);
    Com_Text(out.portrait, sizeof out.portrait, "%s", entry->portrait);
    Com_Text(out.preview_model, sizeof out.preview_model, "%s", entry->preview_model);
    Com_Text(out.preview_clips, sizeof out.preview_clips, "%s", entry->preview_clips);
    entry_name(pack, entry->id, out.name);
    return out;
}

/** Tells the reader of a weapon whether the archive holds a file. */
static bool archive_holds(void *user, const char *path)
{
    return motech_archive_holds(user, path);
}

/** True when an entry of weapons is whole and the archive holds the document it names, whose path this leaves in path. */
static bool weapon_entry(const MoTechArchive *pk3, const Com_Json *item, const char *id, Pack_Weapon *out, char *path,
                         size_t path_size)
{
    static const char *const keys[] = {"id", "title", "order", "weapon"};
    if (!members(item, keys, 4, nullptr, 0) || !entry_id(item, out->id) ||
        !text(item, "title", out->title, sizeof out->title))
        return false;
    if (!order_member(item, &out->order) || !Com_Format(path, path_size, "data/%s/%s/weapon.json", id, out->id) ||
        !is_text(item, "weapon", path))
        return false;
    return motech_archive_holds(pk3, path);
}

/** Reads an entry of weapons and the document it names. An entry that does not fit leaves out empty and says why. */
static int read_weapon(const Loaded *pack, const Com_Json *item, Pack_Weapon *out, char *why, size_t capacity)
{
    MoTechArchive *pk3 = pack->pk3;
    const char *id = pack->info.id;
    const Pack_WeaponSource source = {.has = archive_holds, .user = pk3, .pools = pack->info.pools, .pool_count = pack->info.pool_count};
    char path[PACK_DIR_BYTES + 16], field[WHY_BYTES];
    *out = (Pack_Weapon){0};
    if (!weapon_entry(pk3, item, id, out, path, sizeof path))
        return refuse(why, capacity, "it is malformed in pack.json or misses its weapon.json");
    void *bytes = nullptr;
    size_t size = 0;
    int status = motech_archive_read_unchecked(pk3, path, COM_JSON_MAX_DOCUMENT_BYTES, &bytes, &size);
    if (status == MOTECH_ERR_NOMEM) return status;
    if (status != MOTECH_OK) return refuse(why, capacity, "%s cannot be read", path);
    status = Pack_WeaponParse(bytes, size, out->id, &source, &out->spec, field, sizeof field);
    free(bytes);
    if (status == MOTECH_ERR_NOMEM) return status;
    if (status != MOTECH_OK) return refuse(why, capacity, "%s: %s", path, field);
    memcpy(out->pack, id, strlen(id) + 1); /* the id of the pack, which fits these bytes */
    entry_name(id, out->id, out->name);
    return MOTECH_OK;
}

static int read_arena(const MoTechArchive *pk3, const Com_Json *item, const char *id, Pack_Arena *out)
{
    static const char *const keys[] = {"id", "title", "order", "level", "modes"};
    static const char *const may[] = {"portrait", "music"};
    if (!members(item, keys, 5, may, 2) || !entry_id(item, out->id) ||
        !text(item, "title", out->title, sizeof out->title))
        return MOTECH_ERR_FORMAT;
    if (!order_member(item, &out->order) || !portrait_member(pk3, item, out->portrait, sizeof out->portrait))
        return MOTECH_ERR_FORMAT;
    memcpy(out->pack, id, strlen(id) + 1); /* the id of the pack, which fits these bytes */
    char level[PACK_DIR_BYTES + 16];
    if (!Com_Format(out->name, sizeof out->name, "%s:%s", id, out->id) ||
        !Com_Format(out->directory, sizeof out->directory, "levels/%s/%s", id, out->id))
        return MOTECH_ERR_FORMAT;
    if (!Com_Format(level, sizeof level, "%s/level.json", out->directory)) return MOTECH_ERR_FORMAT;
    return is_text(item, "level", level) && motech_archive_holds(pk3, level) ? MOTECH_OK : MOTECH_ERR_FORMAT;
}

/** The words of the modes, in the order of Pack_Mode. */
static const char *const MODE_WORDS[PACK_MODE_COUNT] = {"flag", "tag", "frag", "team", "monkey", "boss"};

/** Reads the modes of an arena: one or more different words. */
static bool read_modes(const Com_Json *item, uint32_t *out)
{
    const Com_Json *modes = Com_JsonMember(item, "modes");
    uint32_t read = 0;
    if (!Com_JsonIsArray(modes) || !Com_JsonSize(modes)) return false;
    for (size_t i = 0; i < Com_JsonSize(modes); ++i) {
        size_t length = 0, mode = 0;
        const char *word = Com_JsonGetString(Com_JsonAt(modes, i), &length);
        if (!word || strlen(word) != length) return false;
        while (mode < PACK_MODE_COUNT && strcmp(word, MODE_WORDS[mode]) != 0) ++mode;
        if (mode == PACK_MODE_COUNT || (read & 1u << mode)) return false;
        read |= 1u << mode;
    }
    *out = read;
    return true;
}

/** Tells the author of a pack which listed modes of an arena no menu offers. */
static void report_modes(const Pack_Arena *arena)
{
    for (size_t mode = 0; mode < PACK_MODE_COUNT; ++mode)
        if ((arena->modes & ~PACK_MODES_OFFERED) & 1u << mode)
            (void)fprintf(stderr, "pack: %s lists the mode %s, which no menu offers on a pack arena\n", arena->name,
                          MODE_WORDS[mode]);
}

/** Reads one row of the music of an arena. */
static bool read_track(const MoTechArchive *pk3, const Com_Json *row, Pack_Track *out)
{
    static const char *const keys[] = {"path", "gain", "fade_ms"};
    if (!members(row, keys, 3, nullptr, 0) ||
        !file_member(pk3, row, "path", MOTECH_ASSET_MUSIC, out->path, sizeof out->path))
        return false;
    return share_member(row, "gain", 0, 1, &out->gain) && whole(row, "fade_ms", 0, FADE_MOST_MS, &out->fade_ms);
}

/** Reads the optional music of an arena: a list of one or more tracks, all of them or none. */
static int read_music(Loaded *pack, const Com_Json *item, const char *arena)
{
    if (!Com_JsonContains(item, "music")) return MOTECH_OK;
    const Com_Json *music = Com_JsonMember(item, "music");
    const size_t count = Com_JsonIsArray(music) ? Com_JsonSize(music) : 0;
    char bank[PACK_DIR_BYTES];
    if (!Com_Format(bank, sizeof bank, "data/%s/music.bin", pack->info.id)) return MOTECH_ERR_FORMAT;
    if (!count || !motech_archive_holds(pack->pk3, bank)) return MOTECH_ERR_FORMAT;
    Pack_Track *grown = realloc(pack->tracks, (pack->info.track_count + count) * sizeof *grown);
    if (!grown) return MOTECH_ERR_NOMEM;
    pack->tracks = grown;
    pack->info.tracks = grown;
    for (size_t i = 0; i < count; ++i) {
        const Com_Json *row = Com_JsonAt(music, i);
        Pack_Track *track = &grown[pack->info.track_count + i];
        *track = (Pack_Track){0};
        memcpy(track->arena, arena, strlen(arena) + 1); /* it was read into as many bytes */
        if (!read_track(pack->pk3, row, track)) return MOTECH_ERR_FORMAT;
    }
    pack->info.track_count += count; /* only now do they count, so a refused arena leaves none */
    return MOTECH_OK;
}

/* ---- the ammunition pools ---- */

enum { POOL_ROUNDS_MOST = 9999 };

/** Finds a pool by its id among the first ones of a list. */
static const Pack_AmmoPool *pool_named(const Pack_AmmoPool *pools, size_t count, const char *id)
{
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(pools[i].id, id)) return &pools[i];
    return nullptr;
}

/** True when two packs say the same of a pool, so that their weapons can share it. */
static bool pools_agree(const Pack_AmmoPool *a, const Pack_AmmoPool *b)
{
    const bool same_sort = !strcmp(a->title, b->title) && a->kind == b->kind && a->fallback == b->fallback;
    const bool same_rounds = a->max == b->max && a->start == b->start && a->pickup_amount == b->pickup_amount;
    return same_sort && same_rounds;
}

/** Reads the id, the title and the rounds of an entry of ammo_pools. */
static bool pool_fields(const Com_Json *item, Pack_AmmoPool *out)
{
    static const char *const keys[] = {"id", "title", "max", "start", "pickup_amount", "kind"};
    static const char *const may[] = {"fallback_pool"};
    if (!members(item, keys, 6, may, 1) || !entry_id(item, out->id) || !text(item, "title", out->title, sizeof out->title))
        return false;
    return whole(item, "max", 1, POOL_ROUNDS_MOST, &out->max) && whole(item, "start", 0, out->max, &out->start) &&
           whole(item, "pickup_amount", 1, out->max, &out->pickup_amount);
}

/** Reads one entry of ammo_pools. Returns nullptr for a good one, else what is wrong with it. */
static const char *read_pool(const Com_Json *item, Pack_AmmoPool *out)
{
    static const char *const kinds[PACK_POOL_KINDS] = {"shared", "power_pickup"};
    char fallback[16] = "";
    if (!pool_fields(item, out)) return "it is malformed";
    if (Pack_AmmoReserved(out->id)) return "the game keeps its id";
    size_t kind = 0;
    while (kind < PACK_POOL_KINDS && !is_text(item, "kind", kinds[kind])) ++kind;
    if (kind == PACK_POOL_KINDS) return "its kind is not shared or power_pickup";
    out->kind = (Pack_PoolKind)kind;
    const bool falls = Com_JsonContains(item, "fallback_pool");
    if (falls != (out->kind == PACK_POOL_SHARED)) return "fallback_pool stands with the kind shared alone";
    if (falls && text(item, "fallback_pool", fallback, sizeof fallback)) out->fallback = Pack_AmmoStoreOf(fallback);
    return falls && out->fallback == PACK_AMMO_NONE ? "its fallback_pool is not bullets, energy or explosives" : nullptr;
}

/** True when a pack that is on says something else of a pool. */
static bool pool_disputed(const Pack_AmmoPool *pool)
{
    for (size_t i = 0; i < pack_count; ++i) {
        const Pack_Additive *info = &packs[i]->info;
        const Pack_AmmoPool *other = info->off ? nullptr : pool_named(info->pools, info->pool_count, pool->id);
        if (other && !pools_agree(pool, other)) return true;
    }
    return false;
}

/** Why the pool at a place cannot stand beside those before it and those of the packs that are on, nullptr when it can. A pack
 * that is off is asked about the others when it goes on. */
static const char *pool_clash(const Pack_Additive *info, size_t place)
{
    const Pack_AmmoPool *pool = &info->pools[place];
    if (pool_named(info->pools, place, pool->id)) return "it stands twice";
    return !info->off && pool_disputed(pool) ? "another pack says something else of it" : nullptr;
}

/** Reads the pools, which the weapons name. A wrong one refuses the pack. */
static int read_pools(Loaded *pack, const Com_Json *list, const char *path, char *why, size_t capacity)
{
    const size_t count = Com_JsonSize(list);
    pack->pools = calloc(count + 1, sizeof *pack->pools);
    if (!pack->pools) return MOTECH_ERR_NOMEM;
    pack->info.pools = pack->pools;
    for (size_t i = 0; i < count; ++i) {
        const char *fault = read_pool(Com_JsonAt(list, i), &pack->pools[i]);
        if (!fault) fault = pool_clash(&pack->info, i);
        if (fault) return refuse(why, capacity, "%s: ammo_pools[%u] %s: %s", path, (unsigned)i, pack->pools[i].id, fault);
        pack->info.pool_count = i + 1;
    }
    return MOTECH_OK;
}

/** Refuses a pool with too few weapons: a shared one needs two, a power one needs one. A hidden weapon may be one of them, since
 * its document was not read to the end. */
static int check_pool_users(const Pack_Additive *info, const char *path, char *why, size_t capacity)
{
    size_t unread = 0;
    for (size_t i = 0; i < info->hidden_count; ++i) unread += info->hidden[i].list == PACK_LIST_WEAPONS;
    for (size_t p = 0; p < info->pool_count; ++p) {
        const size_t need = info->pools[p].kind == PACK_POOL_SHARED ? 2 : 1;
        size_t users = 0;
        for (size_t i = 0; i < info->weapon_count; ++i) {
            const Pack_WeaponSpec *spec = &info->weapons[i].spec;
            users += spec->ammo.pool == &info->pools[p] || spec->modes[1].pool == &info->pools[p];
        }
        if (users + unread < need)
            return refuse(why, capacity, "%s: %u weapons use the ammo pool %s and it needs %u", path, (unsigned)users, info->pools[p].id,
                          (unsigned)need);
    }
    return MOTECH_OK;
}

/* ---- the entries of the three lists ---- */

static const char *const LIST_NAMES[PACK_LIST_COUNT] = {"characters", "arenas", "weapons"};

/** The word for one entry of a list. */
static const char *entry_word(Pack_List list)
{
    if (list == PACK_LIST_CHARACTERS) return "character";
    return list == PACK_LIST_ARENAS ? "arena" : "weapon";
}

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

static int order_at(const Pack_Additive *info, Pack_List list, size_t i)
{
    if (list == PACK_LIST_CHARACTERS) return info->characters[i].order;
    return list == PACK_LIST_ARENAS ? info->arenas[i].order : info->weapons[i].order;
}

static bool *hidden_at(Loaded *pack, Pack_List list, size_t i)
{
    if (list == PACK_LIST_CHARACTERS) return &pack->characters[i].hidden;
    return list == PACK_LIST_ARENAS ? &pack->arenas[i].hidden : &pack->weapons[i].hidden;
}

static bool *failed_at(Loaded *pack, Pack_List list, size_t i)
{
    if (list == PACK_LIST_CHARACTERS) return &pack->characters[i].failed;
    return list == PACK_LIST_ARENAS ? &pack->arenas[i].failed : &pack->weapons[i].failed;
}

/** True when a list of the pack holds an entry of this id. */
static bool listed(const Pack_Additive *info, Pack_List list, const char *id)
{
    for (size_t i = 0; i < entry_count(info, list); ++i)
        if (!strcmp(entry_at(info, list, i), id)) return true;
    return false;
}

/** Tells the player which entry is hidden and why. */
static void report(const char *pack, Pack_List list, const char *id, const char *why)
{
    (void)fprintf(stderr, "pack: %s hides the %s %s: %s\n", pack, entry_word(list), id[0] ? id : "with no id", why);
}

/** Notes an entry that the lists of the pack do not get, and says why. */
static void leave_out(Loaded *pack, Pack_List list, const char *id, const char *why)
{
    Pack_Hidden *hidden = &pack->hidden[pack->info.hidden_count++];
    hidden->list = list;
    memcpy(hidden->id, id, strlen(id) + 1); /* it was read into as many bytes */
    report(pack->info.id, list, id, why);
}

void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why)
{
    Loaded *found = judged && !strcmp(judged->info.id, pack) ? judged : nullptr;
    for (size_t i = 0; !found && i < pack_count; ++i)
        if (!strcmp(packs[i]->info.id, pack)) found = packs[i];
    for (size_t i = 0; found && i < entry_count(&found->info, list); ++i) {
        bool *failed = failed_at(found, list, i);
        if (*failed || strcmp(entry_at(&found->info, list, i), id) != 0) continue;
        *failed = true;
        *hidden_at(found, list, i) = true;
        if (found == judged)
            leave_out(found, list, id, why);
        else
            report(pack, list, id, why);
        return;
    }
}

/** Takes the entries out of the lists that the second look hid. */
static void drop_hidden(Loaded *pack)
{
    Pack_Additive *info = &pack->info;
    size_t kept = 0;
    for (size_t i = 0; i < info->character_count; ++i)
        if (!pack->characters[i].hidden) pack->characters[kept++] = pack->characters[i];
    info->character_count = kept;
    kept = 0;
    for (size_t i = 0; i < info->arena_count; ++i)
        if (!pack->arenas[i].hidden) pack->arenas[kept++] = pack->arenas[i];
    info->arena_count = kept;
    kept = 0;
    for (size_t i = 0; i < info->weapon_count; ++i) {
        if (pack->weapons[i].hidden)
            Pack_WeaponFree(&pack->weapons[i].spec);
        else
            pack->weapons[kept++] = pack->weapons[i];
    }
    info->weapon_count = kept;
}

/* ---- the switch of a pack ---- */

/** Turns a pack on or off. An entry that did not load stays hidden either way. */
static void turn(Loaded *pack, bool on)
{
    pack->info.off = !on;
    for (size_t l = 0; l < PACK_LIST_COUNT; ++l) {
        const Pack_List list = (Pack_List)l;
        for (size_t i = 0; i < entry_count(&pack->info, list); ++i)
            *hidden_at(pack, list, i) = !on || *failed_at(pack, list, i);
    }
}

/** Asks whether a pack is on. held is the pack as it stands, nullptr for one that is read now. */
static bool wanted(const char *id, const Pack_Additive *held)
{
    return !pack_switch || pack_switch(switch_user, id, held);
}

/** True when every pool of a pack agrees with those of the packs that are on. */
static bool pools_fit(const Pack_Additive *info)
{
    for (size_t i = 0; i < info->pool_count; ++i) {
        if (!pool_disputed(&info->pools[i])) continue;
        (void)fprintf(stderr, "pack: %s cannot go on: another pack says something else of the ammo pool %s\n", info->id,
                      info->pools[i].id);
        return false;
    }
    return true;
}

/** Turns the held packs as the switch says. Those that go off make room for those that go on. */
static void follow_switch(void)
{
    for (size_t i = 0; i < pack_count; ++i)
        if (!packs[i]->info.off && !wanted(packs[i]->info.id, &packs[i]->info)) turn(packs[i], false);
    for (size_t i = 0; i < pack_count; ++i) {
        const Pack_Additive *info = &packs[i]->info;
        if (info->off && wanted(info->id, info) && pools_fit(info)) turn(packs[i], true);
    }
}

/* ---- the unlock steps ---- */

/** How many steps of the first ones open an entry. */
static size_t openers(const Pack_Unlock *steps, size_t count, Pack_List list, const char *id)
{
    size_t found = 0;
    for (size_t i = 0; i < count; ++i)
        for (size_t k = 0; k < steps[i].open_count; ++k)
            found += steps[i].opens[k].list == list && !strcmp(steps[i].opens[k].id, id);
    return found;
}

/** Reads one entry that a step opens: pack.json names it in its list. It may be a hidden one. */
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
    for (size_t i = 0; i < info->hidden_count; ++i)
        if (info->hidden[i].list == out->list && !strcmp(info->hidden[i].id, out->id)) return true;
    return listed(info, out->list, out->id);
}

/** Reads the id, the title and the need of a step, and the word of what the need counts. */
static bool step_fields(const Com_Json *item, Pack_Unlock *step, char *of, size_t of_size)
{
    static const char *const keys[] = {"id", "title", "needs", "opens"};
    static const char *const need_keys[] = {"of", "count"};
    static const char *const may[] = {"after"};
    const Com_Json *needs = Com_JsonMember(item, "needs"), *opens = Com_JsonMember(item, "opens");
    if (!members(item, keys, 4, nullptr, 0) || !entry_id(item, step->id) ||
        !text(item, "title", step->title, sizeof step->title))
        return false;
    if (!members(needs, need_keys, 2, may, 1) || !text(needs, "of", of, of_size) ||
        !whole(needs, "count", 1, 10000, &step->count))
        return false;
    return Com_JsonIsArray(opens) && Com_JsonSize(opens);
}

/** True when step number n has an id of its own and follows nothing or an earlier step. */
static bool follows_earlier(Pack_Unlock *steps, size_t n, const Com_Json *needs)
{
    Pack_Unlock *step = &steps[n];
    bool follows = !Com_JsonContains(needs, "after");
    if (!follows && !text(needs, "after", step->after, sizeof step->after)) return false;
    for (size_t i = 0; i < n; ++i) {
        if (!strcmp(steps[i].id, step->id)) return false;
        follows = follows || !strcmp(steps[i].id, step->after);
    }
    return follows;
}

/** Reads step number n. It follows only an earlier step and opens only entries that no step opens already. */
static int read_step(const Pack_Additive *info, const Com_Json *item, Pack_Unlock *steps, size_t n)
{
    static const char *const of_names[] = {"wins", "frags", "matches"};
    Pack_Unlock *step = &steps[n];
    const Com_Json *needs = Com_JsonMember(item, "needs"), *opens = Com_JsonMember(item, "opens");
    char of[16];
    if (!step_fields(item, step, of, sizeof of)) return MOTECH_ERR_FORMAT;
    size_t o = 0;
    while (o < 3 && strcmp(of, of_names[o]) != 0) ++o;
    if (o == 3) return MOTECH_ERR_FORMAT;
    step->of = (Pack_Need)o;
    if (!follows_earlier(steps, n, needs)) return MOTECH_ERR_FORMAT;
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

/** Counts the entries left in a list that stay closed until a step opens them. */
static size_t closed_entries(const Pack_Additive *info, Pack_List list)
{
    size_t closed = 0;
    for (size_t i = 0; i < entry_count(info, list); ++i)
        closed += openers(info->unlocks, info->unlock_count, list, entry_at(info, list, i)) != 0;
    return closed;
}

/** True when pack.json leaves an entry of a list open from the start, hidden ones among them, or when it names none. */
static bool starts_open(const Pack_Additive *info, Pack_List list)
{
    size_t named = entry_count(info, list), closed = closed_entries(info, list);
    for (size_t i = 0; i < info->hidden_count; ++i) {
        if (info->hidden[i].list != list) continue;
        ++named;
        closed += openers(info->unlocks, info->unlock_count, list, info->hidden[i].id) != 0;
    }
    return !named || closed < named;
}

/** Takes an entry out of the steps that open it. */
static void forget_opened(Loaded *pack, Pack_List list, const char *id)
{
    for (size_t i = 0; i < pack->info.unlock_count; ++i) {
        Pack_Unlock *step = &pack->unlocks[i];
        size_t kept = 0;
        for (size_t k = 0; k < step->open_count; ++k)
            if (step->opens[k].list != list || strcmp(step->opens[k].id, id) != 0) step->opens[kept++] = step->opens[k];
        step->open_count = kept;
    }
}

/** Fits the steps to the entries that are left: none opens a hidden one, and each list still has an entry open at the start. */
static void settle_unlocks(Loaded *pack)
{
    const Pack_Additive *info = &pack->info;
    for (size_t i = 0; i < info->hidden_count; ++i)
        if (!listed(info, info->hidden[i].list, info->hidden[i].id))
            forget_opened(pack, info->hidden[i].list, info->hidden[i].id);
    for (size_t l = 0; l < PACK_LIST_COUNT; ++l) {
        const Pack_List list = (Pack_List)l;
        if (entry_count(info, list) && closed_entries(info, list) == entry_count(info, list))
            forget_opened(pack, list, entry_at(info, list, 0));
    }
}

/** Reads the optional names of the lists that only their steps open, each at most once. */
static int read_earned_only(Pack_Additive *info, const Com_Json *content, const char *path, char *why, size_t capacity)
{
    if (!Com_JsonContains(content, "earned_only")) return MOTECH_OK;
    const Com_Json *names = Com_JsonMember(content, "earned_only");
    bool good = Com_JsonIsArray(names) && Com_JsonSize(names);
    for (size_t i = 0; good && i < Com_JsonSize(names); ++i) {
        size_t length = 0;
        const char *name = Com_JsonGetString(Com_JsonAt(names, i), &length);
        size_t l = 0;
        while (name && l < PACK_LIST_COUNT && strcmp(name, LIST_NAMES[l]) != 0) ++l;
        good = name && l < PACK_LIST_COUNT && !info->earned_only[l];
        if (good) info->earned_only[l] = true;
    }
    return good ? MOTECH_OK : refuse(why, capacity, "%s: earned_only is no list of characters, arenas and weapons", path);
}

/** Reads the optional steps. Each list of pack.json keeps at least one entry open from the start. */
static int read_unlocks(Loaded *pack, const Com_Json *content, const char *path, char *why, size_t capacity)
{
    if (!Com_JsonContains(content, "unlocks")) return MOTECH_OK;
    const Com_Json *unlocks = Com_JsonMember(content, "unlocks");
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
    for (size_t l = 0; l < PACK_LIST_COUNT; ++l)
        if (!starts_open(info, (Pack_List)l))
            return refuse(why, capacity, "%s: every entry of %s is closed at the start", path, LIST_NAMES[l]);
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

/** Puts the three lists in menu order. No two entries of a list have one order. */
static void sort_lists(Loaded *pack)
{
    const Pack_Additive *info = &pack->info;
    qsort(pack->characters, info->character_count, sizeof *pack->characters, by_character_order);
    qsort(pack->arenas, info->arena_count, sizeof *pack->arenas, by_arena_order);
    qsort(pack->weapons, info->weapon_count, sizeof *pack->weapons, by_weapon_order);
}

/** Why the entry at a place cannot stand beside the ones before it, nullptr when it can. */
static const char *clash(const Pack_Additive *info, Pack_List list, size_t place)
{
    for (size_t i = 0; i < place; ++i) {
        if (!strcmp(entry_at(info, list, i), entry_at(info, list, place))) return "an entry before it has the same id";
        if (order_at(info, list, i) == order_at(info, list, place)) return "an entry before it has the same order";
    }
    return nullptr;
}

/** Why an entry is hidden: the reason of its reader, else its clash with an earlier one, nullptr for a good entry. */
static const char *clash_or(const Pack_Additive *info, Pack_List list, size_t place, bool read, const char *reason)
{
    return read ? clash(info, list, place) : reason;
}

/** Reads the arena or the weapon at the end of its list. MOTECH_ERR_NOMEM stops the pack, any other refusal hides the entry. */
static int read_entry(Loaded *pack, const Com_Json *item, Pack_List list, size_t place, char *reason, size_t capacity)
{
    if (list == PACK_LIST_ARENAS) return read_arena(pack->pk3, item, pack->info.id, &pack->arenas[place]);
    return read_weapon(pack, item, &pack->weapons[place], reason, capacity);
}

/** Takes the characters that MoTech read. One that does not fit is hidden. */
static void take_characters(Loaded *pack, const Com_Json *items)
{
    Pack_Additive *info = &pack->info;
    for (size_t i = 0; i < pack->envelope.character_count; ++i) {
        const MoTechPackCharacter *entry = &pack->envelope.characters[i];
        const char *why = character_fault(pack->pk3, Com_JsonAt(items, i), entry);
        if (why)
            leave_out(pack, PACK_LIST_CHARACTERS, entry->id, why);
        else
            pack->characters[info->character_count++] = character_of(info->id, entry);
    }
}

/** Why the modes or the music of an arena hide it, nullptr when they are good. */
static const char *arena_fault(Loaded *pack, const Com_Json *item, size_t place)
{
    if (!read_modes(item, &pack->arenas[place].modes))
        return "its modes are no list of frag, team, tag, flag, monkey and boss, each at most once";
    if (read_music(pack, item, pack->info.arenas[place].id) != MOTECH_OK) return "its music is malformed or misses a file";
    return nullptr;
}

/** Why a list hides an entry that its reader refused. The reader of a weapon says it itself, in reason. */
static const char *refusal_of(Pack_List list, const char *reason)
{
    return list == PACK_LIST_ARENAS ? "it is malformed in pack.json or misses its level.json" : reason;
}

/** Reads the arenas or the weapons of pack.json. An entry that is malformed or clashes with one before it is hidden. Returns MOTECH_OK or
 * MOTECH_ERR_NOMEM. */
static int read_list(Loaded *pack, const Com_Json *items, Pack_List list)
{
    char reason[WHY_BYTES];
    Pack_Additive *info = &pack->info;
    size_t *count = list == PACK_LIST_ARENAS ? &info->arena_count : &info->weapon_count;
    for (size_t i = 0; i < Com_JsonSize(items); ++i) {
        const Com_Json *item = Com_JsonAt(items, i);
        const int status = read_entry(pack, item, list, *count, reason, sizeof reason);
        if (status == MOTECH_ERR_NOMEM) return status;
        const char *why = clash_or(info, list, *count, status == MOTECH_OK, refusal_of(list, reason));
        if (!why && list == PACK_LIST_ARENAS) why = arena_fault(pack, item, *count);
        if (!why) {
            if (list == PACK_LIST_ARENAS) report_modes(&info->arenas[*count]);
            ++*count;
            continue;
        }
        if (list == PACK_LIST_WEAPONS) Pack_WeaponFree(&pack->weapons[*count].spec); /* a clash refuses a weapon that was read */
        char id[PACK_ID_BYTES] = "";
        if (!text(item, "id", id, sizeof id)) id[0] = '\0';
        leave_out(pack, list, id, why);
    }
    return MOTECH_OK;
}

/** Tells whether the content of pack.json holds its four lists. */
static bool lists_there(const Com_Json *content)
{
    const bool entries = Com_JsonIsArray(Com_JsonMember(content, "characters")) &&
                         Com_JsonIsArray(Com_JsonMember(content, "arenas")) &&
                         Com_JsonIsArray(Com_JsonMember(content, "weapons"));
    return entries && Com_JsonIsArray(Com_JsonMember(content, "ammo_pools"));
}

/** True when the envelope is of this kind and id and its content holds its four lists. */
static bool envelope_fits(const Loaded *pack, const Com_Json *content, const char *kind)
{
    const bool named = !strcmp(pack->envelope.id, pack->info.id) && pack->envelope.rompack == !strcmp(kind, "rompack");
    return named && lists_there(content);
}

/** Reads the pools and the three lists of entries in turn. */
static int read_lists(Loaded *pack, const Com_Json *content, const char *path, char *why, size_t capacity)
{
    int status = read_pools(pack, Com_JsonMember(content, "ammo_pools"), path, why, capacity);
    if (status != MOTECH_OK) return status;
    take_characters(pack, Com_JsonMember(content, "characters"));
    status = read_list(pack, Com_JsonMember(content, "arenas"), PACK_LIST_ARENAS);
    if (status == MOTECH_OK) status = read_list(pack, Com_JsonMember(content, "weapons"), PACK_LIST_WEAPONS);
    return status == MOTECH_OK ? check_pool_users(&pack->info, path, why, capacity) : status;
}

/** Fills the pack from the parsed pack.json. */
static int read_members(Loaded *pack, const Com_Json *root, const char *kind, const char *path, char *why, size_t capacity)
{
    const Com_Json *content = Com_JsonMember(root, "content");
    const Com_Json *characters = Com_JsonMember(content, "characters"), *arenas = Com_JsonMember(content, "arenas");
    const Com_Json *weapons = Com_JsonMember(content, "weapons");
    Pack_Additive *info = &pack->info;
    if (!envelope_fits(pack, content, kind))
        return refuse(why, capacity, "%s: not a motech.pack/1 %s named %s", path, kind, info->id);
    Com_Text(info->title, sizeof info->title, "%s", pack->envelope.title);
    const size_t most[PACK_LIST_COUNT] = {Com_JsonSize(characters), Com_JsonSize(arenas), Com_JsonSize(weapons)};
    const size_t numbers = PACK_LEVEL_LAST - PACK_LEVEL_FIRST + 1;
    if (most[PACK_LIST_ARENAS] > numbers - arena_total)
        return refuse(why, capacity, "%s: %u arenas are too many, %u level numbers are free", path,
                      (unsigned)most[PACK_LIST_ARENAS], (unsigned)(numbers - arena_total));
    pack->characters = calloc(most[PACK_LIST_CHARACTERS] + 1, sizeof *pack->characters);
    pack->arenas = calloc(most[PACK_LIST_ARENAS] + 1, sizeof *pack->arenas);
    pack->weapons = calloc(most[PACK_LIST_WEAPONS] + 1, sizeof *pack->weapons);
    pack->hidden = calloc(most[PACK_LIST_CHARACTERS] + most[PACK_LIST_ARENAS] + most[PACK_LIST_WEAPONS] + 1,
                          sizeof *pack->hidden);
    const bool entries = pack->characters && pack->arenas && pack->weapons;
    if (!entries || !pack->hidden) return MOTECH_ERR_NOMEM;
    info->characters = pack->characters;
    info->arenas = pack->arenas;
    info->weapons = pack->weapons;
    info->hidden = pack->hidden;
    int status = read_lists(pack, content, path, why, capacity);
    if (status != MOTECH_OK) return status;
    sort_lists(pack);
    status = read_earned_only(info, content, path, why, capacity);
    return status == MOTECH_OK ? read_unlocks(pack, content, path, why, capacity) : status;
}

static int read_manifest(Loaded *pack, const char *kind, char *why, size_t capacity)
{
    char path[PACK_DIR_BYTES];
    if (!Com_Format(path, sizeof path, "data/%s/pack.json", pack->info.id))
        return refuse(why, capacity, "%s: the path of its pack.json is too long", pack->info.id);
    void *bytes = nullptr;
    size_t size = 0;
    const int read = motech_archive_read_unchecked(pack->pk3, path, COM_JSON_MAX_DOCUMENT_BYTES, &bytes, &size);
    if (read == MOTECH_ERR_NOMEM) return read;
    if (read != MOTECH_OK) return refuse(why, capacity, "%s: cannot be read", path);
    MoTechPackFault fault = {0};
    int status = motech_character_pack_read(bytes, size, &GAME_LISTS, &pack->envelope, &fault);
    Com_Json *root = status == MOTECH_OK ? Com_JsonParse(bytes, size) : nullptr;
    free(bytes);
    if (status == MOTECH_ERR_NOMEM) return status;
    if (status != MOTECH_OK) return refuse(why, capacity, "%s: %s", path, fault.text);
    status = read_members(pack, root, kind, path, why, capacity);
    Com_JsonFree(root);
    return status;
}

/* ---- paths and the catalog ---- */

/** True for a canonical path whose second part is the pack id. */
static bool below_pack(const char *path, const char *id)
{
    const char *slash = strchr(path, '/');
    if (motech_pack_validate_path(path) != MOTECH_OK || !slash) return false;
    const size_t length = strlen(id);
    return strncmp(slash + 1, id, length) == 0 && slash[1 + length] == '/';
}

/** Every path of the archive is canonical and has the pack id as its second part. */
static int check_paths(const Loaded *pack, char *why, size_t capacity)
{
    for (size_t i = 0; i < motech_archive_count(pack->pk3); ++i) {
        const char *path = motech_archive_name(pack->pk3, i);
        if (!below_pack(path, pack->info.id))
            return refuse(why, capacity, "%s: not a pack path below <folder>/%s/", path, pack->info.id);
    }
    return MOTECH_OK;
}

/** Lets MoTech merge the files, arenas and characters of the pack over the paths that the game editions hold. */
static int merge(const Loaded *pack, const MoTechArchive *const *editions, size_t edition_count, char *why, size_t capacity)
{
    const size_t files = motech_archive_count(pack->pk3);
    const size_t total = files + pack->info.arena_count + pack->info.character_count;
    MoTechEntry *entries = calloc(total + files + 1, sizeof *entries);
    MoTechMergedEntry *merged = calloc(total + files + 1, sizeof *merged);
    int status = entries && merged ? MOTECH_OK : MOTECH_ERR_NOMEM;
    if (status == MOTECH_OK) {
        size_t n = 0, held = 0;
        MoTechEntry *base = entries + total;
        for (size_t i = 0; i < files; ++i) {
            const char *path = motech_archive_name(pack->pk3, i);
            entries[n++] = (MoTechEntry){.kind = MOTECH_ENTRY_ASSET, .id = path};
            for (size_t e = 0; e < edition_count; ++e)
                if (motech_archive_holds(editions[e], path)) {
                    base[held++] = entries[n - 1];
                    break;
                }
        }
        for (size_t i = 0; i < pack->info.arena_count; ++i)
            entries[n++] = (MoTechEntry){.kind = MOTECH_ENTRY_ARENA, .id = pack->arenas[i].name};
        for (size_t i = 0; i < pack->info.character_count; ++i)
            entries[n++] = (MoTechEntry){.kind = MOTECH_ENTRY_ROSTER, .id = pack->characters[i].name};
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
    if (motech_archive_holds(self, rel)) return MOTECH_FS_FILE;
    return !*rel || motech_archive_holds_dir(self, rel) ? MOTECH_FS_DIR : MOTECH_FS_MISSING;
}

int Pack_ArchiveRead(const MoTechArchive *archive, const char *path, size_t max, void **data, size_t *size)
{
    const int status = motech_archive_read_unchecked(archive, path, max, data, size);
    return status == MOTECH_ERR_FULL ? MOTECH_ERR_FORMAT : status;
}

static int one_read(void *self, const char *path, size_t max, void **data, size_t *size)
{
    const char *rel = inside(path);
    return rel ? Pack_ArchiveRead(self, rel, max, data, size) : MOTECH_ERR_NOT_FOUND;
}

static int one_list(void *self, const char *dir, MoTechFsNameFn fn, void *user)
{
    const char *rel = inside(dir);
    return rel ? motech_archive_list(self, rel, fn, user) : MOTECH_ERR_NOT_FOUND;
}

static int look_again(Loaded *pack, char *why, size_t capacity)
{
    if (!second_look) return MOTECH_OK;
    const MoTechFs fs = {.self = pack->pk3, .kind = one_kind, .read = one_read, .list = one_list};
    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs) return MOTECH_ERR_NOMEM;
    motech_vfs_set_fs(vfs, &fs);
    int status = motech_vfs_add_layer(vfs, pack->info.id, CHECK_ROOT);
    judged = pack;
    if (status == MOTECH_OK && !second_look(second_user, vfs, &pack->info, why, capacity)) status = MOTECH_ERR_FORMAT;
    judged = nullptr;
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
    if (!Com_Format(archive, sizeof archive, "%s.%s", id, kind))
        return refuse(why, capacity, "%s: the name of its archive is too long", id);
    DIR *dir = opendir(directory);
    if (!dir) return refuse(why, capacity, "%s: the folder cannot be listed", directory);
    int status = MOTECH_OK;
    for (const struct dirent *e; status == MOTECH_OK && (e = readdir(dir)) != nullptr;)
        if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0 && strcmp(e->d_name, archive) != 0)
            status = refuse(why, capacity, "%s: a loose file beside %s", e->d_name, archive);
    closedir(dir);
    return status;
}

/** Refuses a folder whose name can be no pack id. */
static int check_id(const char *id, const char *path, char *why, size_t capacity)
{
    if (!motech_pack_name_valid(id) || id[0] == '_' || id[0] == '-')
        return refuse(why, capacity, "%s: the folder name is not a pack id", path);
    if (strlen(id) >= PACK_ID_BYTES) return refuse(why, capacity, "%s: the folder name is too long", path);
    return MOTECH_OK;
}

/** Judges one folder. MOTECH_OK takes its pack, MOTECH_ERR_FORMAT refuses it with a reason. */
static int load(const char *directory, const char *id, const MoTechArchive *const *editions, size_t edition_count, char *why,
                size_t capacity)
{
    char path[PATH_BYTES];
    const char *kind = nullptr;
    const int archives = find_archive(directory, id, path, &kind);
    if (!archives) return refuse(why, capacity, "%s: holds no %s.rompack and no %s.modpak", directory, id, id);
    if (archives > 1) return refuse(why, capacity, "%s: holds both a rompack and a modpak", directory);
    int status = check_id(id, path, why, capacity);
    if (status == MOTECH_OK) status = check_folder(directory, id, kind, why, capacity);
    if (status != MOTECH_OK) return status;
    Loaded **grown = (Loaded **)realloc((void *)packs, (pack_count + 1) * sizeof *grown);
    Loaded *pack = calloc(1, sizeof *pack);
    if (grown) packs = grown;
    if (!grown || !pack) {
        free(pack);
        return MOTECH_ERR_NOMEM;
    }
    memcpy(pack->info.id, id, strlen(id) + 1);
    pack->info.rompack = !strcmp(kind, "rompack");
    pack->info.off = !wanted(id, nullptr);
    const int opened = motech_archive_open_file(path, true, &pack->pk3);
    status = opened == MOTECH_OK ? check_paths(pack, why, capacity)
                                 : refuse(why, capacity, "%s: %s", path, motech_status_name(opened));
    if (status == MOTECH_OK) status = read_manifest(pack, kind, why, capacity);
    if (status == MOTECH_OK) status = merge(pack, editions, edition_count, why, capacity);
    if (status == MOTECH_OK) status = look_again(pack, why, capacity);
    if (status != MOTECH_OK) {
        loaded_free(pack);
        return status;
    }
    drop_hidden(pack);
    settle_unlocks(pack);
    turn(pack, !pack->info.off);
    for (size_t i = 0; i < pack->info.arena_count; ++i)
        pack->arenas[i].level = (uint32_t)(PACK_LEVEL_FIRST + arena_total + i);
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

/** Tells whether the pack of an id is accepted already. */
static bool held(const char *id)
{
    for (size_t i = 0; i < pack_count; ++i)
        if (!strcmp(packs[i]->info.id, id)) return true;
    return false;
}

static void forget_refusals(void)
{
    free(refusals);
    refusals = nullptr;
    refusal_count = 0;
}

/** Keeps why a folder was left out. A folder whose name is too long for an id is the pack of nobody. */
static int keep_refusal(const char *id, const char *why)
{
    if (strlen(id) >= PACK_ID_BYTES) return MOTECH_OK;
    Refusal *grown = realloc(refusals, (refusal_count + 1) * sizeof *grown);
    if (!grown) return MOTECH_ERR_NOMEM;
    refusals = grown;
    Refusal *refusal = &refusals[refusal_count++];
    Com_Text(refusal->id, sizeof refusal->id, "%s", id);
    Com_Text(refusal->why, sizeof refusal->why, "%s", why);
    return MOTECH_OK;
}

const char *Pack_AdditiveRefusal(const char *id)
{
    for (size_t i = 0; i < refusal_count; ++i)
        if (!strcmp(refusals[i].id, id)) return refusals[i].why;
    return nullptr;
}

int Pack_AdditiveOpen(const char *user_dir, const MoTechArchive *const *editions, size_t edition_count)
{
    const bool unbacked = edition_count && !editions;
    if (!user_dir || !*user_dir || unbacked) return MOTECH_ERR_INVALID;
    char folder[PATH_BYTES];
    if (snprintf(folder, sizeof folder, "%s/" PACK_ADDITIVE_DIR, user_dir) >= PATH_BYTES) return MOTECH_ERR_INVALID;
    follow_switch();
    forget_refusals(); /* every folder that is not held is judged again */
    const size_t before = pack_count;
    char **names = nullptr;
    size_t count = 0;
    int status = sorted_names(folder, &names, &count);
    for (size_t i = 0; status == MOTECH_OK && i < count; ++i) {
        if (held(names[i])) continue;
        char directory[PATH_BYTES], why[WHY_BYTES] = "";
        status = snprintf(directory, sizeof directory, "%s/%s", folder, names[i]) < PATH_BYTES
                     ? load(directory, names[i], editions, edition_count, why, sizeof why)
                     : refuse(why, sizeof why, "%s: the folder path is too long", names[i]);
        if (status != MOTECH_OK && status != MOTECH_ERR_NOMEM) {
            const char *reason = why[0] ? why : motech_status_name(status);
            (void)fprintf(stderr, "pack: %s is refused: %s\n", names[i], reason);
            status = keep_refusal(names[i], reason);
        }
    }
    for (size_t i = 0; i < count; ++i) free(names[i]);
    free((void *)names);
    if (status != MOTECH_OK) Pack_AdditiveDrop(before);
    return status;
}

void Pack_AdditiveDrop(size_t keep)
{
    while (pack_count > keep) {
        Loaded *pack = packs[--pack_count];
        arena_total -= pack->info.arena_count;
        loaded_free(pack);
    }
    if (pack_count) return;
    free((void *)packs);
    packs = nullptr;
}

void Pack_AdditiveClose(void)
{
    forget_refusals();
    Pack_AdditiveDrop(0);
}

void Pack_AdditiveSetCheck(Pack_AdditiveCheckFn check, void *user)
{
    second_look = check;
    second_user = user;
}

void Pack_AdditiveSetSwitch(Pack_AdditiveSwitchFn on, void *user)
{
    pack_switch = on;
    switch_user = user;
}

size_t Pack_AdditiveCount(void)
{
    return pack_count;
}

const Pack_Additive *Pack_AdditiveAt(size_t index)
{
    return index < pack_count ? &packs[index]->info : nullptr;
}

MoTechArchive *Pack_AdditiveArchive(size_t index)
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
            if (!packs[i]->arenas[a].hidden && !strcmp(packs[i]->arenas[a].name, name))
                return (int)packs[i]->arenas[a].level;
    return -1;
}

const char *Pack_ArenaName(int level)
{
    const Pack_Arena *arena = level < 0 ? nullptr : Pack_ArenaByLevel((uint32_t)level);
    return arena ? arena->name : nullptr;
}
