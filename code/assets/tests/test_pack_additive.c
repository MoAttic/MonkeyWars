/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the catalog of the additive packs (assets/pack_additive.h) on small packs that the test writes. */
#include "assets/pack_additive.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_arsenal.h"
#include "assets/pack_cast.h"
#include "motech/pack_archive.h"
#include "assets/pack_unlock.h"
#include "motech/fs.h"
#include "pack_weapon_fixture.h"
#include "packaging/native/inst_zip.h"
#include "tests/test_check.h"

static char root[512];
static size_t taken_at_check = 99;
static const char *schema = "motech.pack/1";

static void add(InstZipWriter *zip, const char *path, const char *text)
{
    Test_Check(inst_zip_writer_add(zip, path, text, strlen(text)) == 0, path);
}

/** Formats text that must fit and returns its length. */
[[gnu::format(printf, 3, 4)]] static int put(char *out, size_t capacity, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(out, capacity, format, args);
    va_end(args);
    Test_Check(length >= 0 && (size_t)length < capacity, "the text fits its buffer");
    return length;
}

/* Writes <user>/<rel> as a stored ZIP of one named pack. extra is one more path, nullptr for none. */
static void pack(const char *user, const char *rel, const char *id, int arenas, const char *extra)
{
    char path[1024], error[160] = "";
    put(path, sizeof path, "%s/%s", user, rel);
    char *slash = strrchr(path, '/');
    *slash = '\0';
    Test_Check(motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK, path);
    *slash = '/';
    InstZipWriter *zip = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(zip != nullptr, error);
    static char json[16384];
    int n = put(json, sizeof json,
                     "{\"schema\":\"%s\",\"id\":\"%s\",\"kind\":\"rompack\",\"title\":\"Fixture\","
                     "\"content\":{\"characters\":[{\"id\":\"scout\",\"title\":\"Scout\",\"order\":1,"
                     "\"model\":\"models/%s/scout.glb\",\"moves\":[\"idle_breath\"],"
                     "\"portrait\":\"images/%s/scout.png\"}],\"weapons\":[],\"ammo_pools\":[],\"arenas\":[",
                     schema, id, id, id);
    for (int i = 0; i < arenas; ++i) {
        char arena[16] = "yard", level[128];
        if (i) put(arena, sizeof arena, "yard%d", i);
        put(level, sizeof level, "levels/%s/%s/level.json", id, arena);
        add(zip, level, "{}");
        n += put(json + n, sizeof json - (size_t)n,
                      "%s{\"id\":\"%s\",\"title\":\"Yard\",\"order\":%d,\"level\":\"%s\",\"modes\":[\"frag\"]}",
                      i ? "," : "", arena, i, level);
    }
    put(json + n, sizeof json - (size_t)n, "]}}");
    char name[128];
    put(name, sizeof name, "data/%s/pack.json", id);
    add(zip, name, json);
    put(name, sizeof name, "models/%s/scout.glb", id);
    add(zip, name, "glb");
    put(name, sizeof name, "images/%s/scout.png", id);
    add(zip, name, "png");
    if (extra) add(zip, extra, "x");
    Test_Check(inst_zip_writer_finish(zip, error, sizeof error) == 0, error);
}

/* A hand with a preview. */
#define SEEN(id, order, preview)                                                                                       \
    "{\"id\":\"" id "\",\"title\":\"Hand\",\"order\":" order ",\"model\":\"models/zest/scout.glb\","                    \
    "\"moves\":[\"idle_breath\"],\"preview\":" preview "}"
#define HAND(id, order, file)                                                                                          \
    "{\"id\":\"" id "\",\"title\":\"Hand\",\"order\":" order ",\"model\":\"models/zest/" file                             \
    ".glb\",\"moves\":[\"idle_breath\"]}"
/* A hand with more members, whose model of the matches is the scout. */
#define SHOWN(id, order, more)                                                                                         \
    "{\"id\":\"" id "\",\"title\":\"Hand\",\"order\":" order ",\"model\":\"models/zest/scout.glb\","                    \
    "\"moves\":[\"idle_breath\"]," more "}"
#define GROUND(id, order)                                                                                              \
    "{\"id\":\"" id "\",\"title\":\"Ground\",\"order\":" order ",\"level\":\"levels/zest/" id                             \
    "/level.json\",\"modes\":[\"frag\"]}"

/* A pack in which one entry after the other does not fit. Its first step opens a missing character and a good one, its second
 * a missing arena and the one that is left when the check hides the yard. */
static void patchy_pack(const char *user)
{
    static const char json[] =
        "{\"schema\":\"motech.pack/1\",\"id\":\"zest\",\"kind\":\"rompack\",\"title\":\"Zest\",\"content\":{\"characters\":["
        HAND("scout", "1", "scout") "," HAND("brute", "2", "gone") "," HAND("scout", "3", "scout") ","
        HAND("late", "1", "scout") ","
        SEEN("guard", "4", "{\"yaw\":-12.5,\"zoom\":1.25,\"up\":0.1},\"boss\":true") ","
        SEEN("far", "5", "{\"zoom\":9}") "," SEEN("odd", "6", "{\"tilt\":1}") "," SEEN("word", "7", "{\"yaw\":\"1\"}") ","
        SEEN("list", "8", "[]") "," SEEN("maybe", "9", "{},\"boss\":1") ","
        SHOWN("star", "10", "\"preview_model\":\"models/zest/high.glb\",\"preview_clips\":\"data/zest/star/show.json\"") ","
        SHOWN("blank", "11", "\"preview_model\":\"models/zest/gone.glb\"") ","
        SHOWN("mute", "12", "\"preview_model\":\"models/zest/high.glb\",\"preview_clips\":\"data/zest/mute/show.json\"") ","
        SHOWN("bare", "13", "\"preview_clips\":\"data/zest/star/show.json\"") ",{\"id\":5}],\"weapons\":[],\"ammo_pools\":[],\"arenas\":["
        GROUND("yard", "0") "," GROUND("pit", "1") "," GROUND("dock", "2") "],\"unlocks\":["
        "{\"id\":\"first\",\"title\":\"First\",\"needs\":{\"of\":\"wins\",\"count\":1},"
        "\"opens\":[{\"list\":\"characters\",\"id\":\"brute\"},{\"list\":\"characters\",\"id\":\"guard\"}]},"
        "{\"id\":\"next\",\"title\":\"Next\",\"needs\":{\"of\":\"wins\",\"count\":2,\"after\":\"first\"},"
        "\"opens\":[{\"list\":\"arenas\",\"id\":\"dock\"},{\"list\":\"arenas\",\"id\":\"pit\"}]}]}}";
    char path[1024], error[160] = "";
    Test_Check(snprintf(path, sizeof path, "%s/packs/zest", user) > 0 &&
                   motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK &&
                   snprintf(path, sizeof path, "%s/packs/zest/zest.rompack", user) > 0,
               "the folder of the patchy pack");
    InstZipWriter *zip = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(zip != nullptr, error);
    add(zip, "data/zest/pack.json", json);
    add(zip, "models/zest/scout.glb", "glb");
    add(zip, "models/zest/high.glb", "glb");
    add(zip, "data/zest/star/show.json", "{}");
    add(zip, "levels/zest/yard/level.json", "{}");
    add(zip, "levels/zest/dock/level.json", "{}");
    Test_Check(inst_zip_writer_finish(zip, error, sizeof error) == 0, error);
}

/** Every entry that does not fit is hidden alone, and the numbers and the steps are those of the entries that are left. */
static void check_boss_body(const Pack_Additive *zest)
{
    Test_Check(Pack_CharacterOffered(&zest->characters[0]) && zest->characters[1].boss &&
                   !Pack_CharacterOffered(&zest->characters[1]),
               "a body for bosses alone loads and is offered nowhere");
}

/** A character names a model and clips for the bays, or has empty paths there and shows its own. */
static void check_shown(const Pack_Additive *zest)
{
    const Pack_Character *star = &zest->characters[2], *scout = &zest->characters[0];
    Test_Check(!strcmp(star->id, "star") && !strcmp(star->model, "models/zest/scout.glb") &&
                   !strcmp(star->preview_model, "models/zest/high.glb") && !strcmp(star->preview_clips, "data/zest/star/show.json"),
               "a preview model stands beside the model of the matches");
    Test_Check(!scout->preview_model[0] && !scout->preview_clips[0], "a character with one model has no other");
}

static void check_patchy(const Pack_Additive *zest)
{
    Test_Check(zest && !strcmp(zest->id, "zest") && zest->character_count == 3 &&
                   !strcmp(zest->characters[0].id, "scout") && zest->characters[0].order == 1 &&
                   !strcmp(zest->characters[1].id, "guard"),
               "a missing file, a second id, a second order and a malformed entry are hidden, the good characters stay");
    Test_Check(zest->arena_count == 1 && Pack_ArenaFind("zest:dock") == 100 && Pack_ArenaFind("zest:yard") == -1 &&
                   Pack_ArenaFind("zest:pit") == -1,
               "the arena that is left takes the first free number");
    check_boss_body(zest);
    check_shown(zest);
    const Pack_Preview own = zest->characters[0].preview, seen = zest->characters[1].preview;
    Test_Check(own.yaw == 0 && own.zoom == 1 && own.right == 0 && own.up == 0, "a character without a preview has its own crop");
    Test_Check(seen.yaw == -12.5f && seen.zoom == 1.25f && seen.right == 0 && seen.up == 0.1f, "a preview is read");
    static const char *const hidden[] = {"brute", "scout", "late", "far",  "odd", "word", "list",
                                         "maybe", "blank", "mute", "bare", "",    "pit",  "yard"};
    Test_Check(zest->hidden_count == sizeof hidden / sizeof hidden[0], "every hidden entry is noted");
    for (size_t i = 0; i < zest->hidden_count; ++i)
        Test_Check(!strcmp(zest->hidden[i].id, hidden[i]) &&
                       zest->hidden[i].list == (i < 12 ? PACK_LIST_CHARACTERS : PACK_LIST_ARENAS),
                   "with its list and its id");
    Test_Check(zest->unlock_count == 2 && zest->unlocks[0].open_count == 1 &&
                   !strcmp(zest->unlocks[0].opens[0].id, "guard"),
               "a step opens no hidden entry");
    Test_Check(zest->unlocks[1].open_count == 0, "a list whose open entry is hidden opens its first one");

    Pack_EntryHide("zest", PACK_LIST_CHARACTERS, "guard", "the test says so");
    Pack_EntryHide("zest", PACK_LIST_CHARACTERS, "nobody", "the test says so");
    Test_Check(zest->character_count == 3 && zest->characters[1].hidden && !zest->characters[0].hidden &&
                   zest->hidden_count == sizeof hidden / sizeof hidden[0],
               "an entry hidden later is marked and keeps its place");

    Pack_EntryHide("zest", PACK_LIST_ARENAS, "dock", "the test says so");
    Test_Check(Pack_ArenaFind("zest:dock") == -1 && Pack_ArenaByLevel(100) && Pack_ArenaByLevel(100)->hidden,
               "an arena hidden later is found by no name and keeps its number");
}

static bool check(void *user, const MoTechVfs *vfs, const Pack_Additive *info, char *why, size_t capacity)
{
    (void)user;
    char path[PACK_DIR_BYTES];
    put(path, sizeof path, "data/%s/pack.json", info->id);
    Test_Check(motech_vfs_exists(vfs, path), "the check sees the pack");
    Test_Check(!motech_vfs_exists(vfs, "data/fixture/pack.json") || !strcmp(info->id, "fixture"), "and no other");
    if (!strcmp(info->id, "picky")) {
        put(why, capacity, "%s: not wanted", path);
        return false;
    }
    if (!strcmp(info->id, "second")) taken_at_check = Pack_AdditiveCount();
    if (!strcmp(info->id, "zest")) Pack_EntryHide("zest", PACK_LIST_ARENAS, "yard", "the check does not want it");
    return true;
}

/* A pack with the arenas yard, which has the given music, and quiet, which has none. */
static void tuned_pack(const char *user, const char *id, const char *music, bool bank)
{
    char path[1024], error[160] = "", name[128];
    static char json[4096];
    put(path, sizeof path, "%s/packs/%s", user, id);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK, path);
    put(path, sizeof path, "%s/packs/%s/%s.modpak", user, id, id);
    InstZipWriter *zip = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(zip != nullptr, error);
    put(json, sizeof json,
                   "{\"schema\":\"motech.pack/1\",\"id\":\"%s\",\"kind\":\"modpak\",\"title\":\"Tuned\",\"content\":{\"characters\":[],"
                   "\"weapons\":[],\"ammo_pools\":[],\"arenas\":[{\"id\":\"yard\",\"title\":\"Yard\",\"order\":1,"
                   "\"level\":\"levels/%s/yard/level.json\",\"modes\":[\"frag\"],\"music\":%s},"
                   "{\"id\":\"quiet\",\"title\":\"Quiet\",\"order\":2,\"level\":\"levels/%s/quiet/level.json\","
                   "\"modes\":[\"frag\"]}]}}",
                   id, id, music, id);
    put(name, sizeof name, "data/%s/pack.json", id);
    add(zip, name, json);
    static const char *const files[][2] = {{"levels", "yard/level.json"}, {"levels", "quiet/level.json"},
                                           {"music", "a.mid"}, {"music", "b.mid"}, {"data", "music.bin"}};
    for (size_t i = 0; i < (bank ? 5 : 4); ++i) {
        put(name, sizeof name, "%s/%s/%s", files[i][0], id, files[i][1]);
        add(zip, name, "{}");
    }
    Test_Check(inst_zip_writer_finish(zip, error, sizeof error) == 0, error);
}

#define TUNE(path, gain, fade) "{\"path\":\"" path "\",\"gain\":" gain ",\"fade_ms\":" fade "}"

/** The music of an arena: the tracks are kept in order, and music that does not fit hides its arena alone. */
static void check_music(void)
{
    static const struct {
        const char *id, *music;
        bool bank;
    } bad[] = {{"bada", "[]", true},
               {"badb", "\"music/badb/a.mid\"", true},
               {"badc", "[" TUNE("music/badc/gone.mid", "1", "0") "]", true},
               {"badd", "[" TUNE("music/badd/a.mid", "1.5", "0") "]", true},
               {"bade", "[" TUNE("music/bade/a.mid", "1", "-1") "]", true},
               {"badf", "[" TUNE("music/badf/a.mid", "1", "0") ",{\"path\":\"music/badf/b.mid\"}]", true},
               {"badg", "[" TUNE("music/badg/a.mid", "1", "0") "]", false},
               {"badh", "[" TUNE("levels/badh/yard/level.json", "1", "0") "]", true}};
    enum { BAD = sizeof bad / sizeof bad[0] };
    char user[600];
    put(user, sizeof user, "%s/tunes", root);
    for (size_t i = 0; i < BAD; ++i) tuned_pack(user, bad[i].id, bad[i].music, bad[i].bank);
    tuned_pack(user, "good", "[" TUNE("music/good/b.mid", "0.25", "1500") "," TUNE("music/good/a.mid", "1", "0") "]", true);
    Test_Check(Pack_AdditiveOpen(user, nullptr, 0) == MOTECH_OK && Pack_AdditiveCount() == BAD + 1, "the tuned packs open");
    for (size_t i = 0; i < BAD; ++i) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        Test_Check(pack && pack->arena_count == 1 && !strcmp(pack->arenas[0].id, "quiet") && pack->track_count == 0 &&
                       pack->hidden_count == 1 && !strcmp(pack->hidden[0].id, "yard"),
                   bad[i].music);
    }
    const Pack_Additive *good = Pack_AdditiveAt(BAD);
    Test_Check(good && good->arena_count == 2 && good->track_count == 2 && !good->rompack, "good music stays");
    const Pack_Track *tracks = good->tracks;
    Test_Check(!strcmp(tracks[0].arena, "yard") && !strcmp(tracks[0].path, "music/good/b.mid") && tracks[0].gain == 0.25f &&
                   tracks[0].fade_ms == 1500 && !strcmp(tracks[1].path, "music/good/a.mid") && tracks[1].gain == 1.0f &&
                   tracks[1].fade_ms == 0,
               "in the order of pack.json");
    Pack_AdditiveClose();
}

/* Adds the document of a weapon that names the files of the pack zest, with the id of another pack in their paths. */
static void add_document(InstZipWriter *zip, const char *name, const char *document, const char *id)
{
    static const char other[] = "/zest/";
    static char out[8192];
    size_t used = 0;
    for (const char *at = document; *at;) {
        const bool path = !strncmp(at, other, sizeof other - 1);
        if (path) {
            put(out + used, sizeof out - used, "/%s/", id);
            used += strlen(out + used);
            at += sizeof other - 1;
            continue;
        }
        Test_Check(used + 1 < sizeof out, "the document fits");
        out[used++] = *at++;
    }
    out[used] = '\0';
    add(zip, name, out);
}

/* Writes <user>/packs/<id> with its pools and a good weapon and one of the power keys. With a twin there are three more: one whose
 * document is wrong, the twin, whose order is taken, and one that names a document which is not there. */
static void armed_pack(const char *user, const char *id, const char *pools, const char *good, const char *power, const char *twin)
{
#define ARMS(name, order) "{\"id\":\"" name "\",\"title\":\"Zap\",\"order\":" order ",\"weapon\":\"data/%s/" name "/weapon.json\"}"
    static char json[4096];
    static const char *const files[] = {"models/%s/view.glb", "models/%s/held.glb", "models/%s/shot.glb", "images/%s/icon.png",
                                        "data/%s/zapper/view.bin"};
    char path[1024], error[160] = "", name[128];
    put(path, sizeof path, "%s/packs/%s", user, id);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK, path);
    put(path, sizeof path, "%s/packs/%s/%s.modpak", user, id, id);
    InstZipWriter *zip = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(zip != nullptr, error);
    put(json, sizeof json,
        "{\"schema\":\"motech.pack/1\",\"id\":\"%s\",\"kind\":\"modpak\",\"title\":\"Armed\",\"content\":{\"characters\":[],\"arenas\":[],"
        "%s,\"weapons\":[" ARMS("bolt", "2") "," ARMS("zapper", "1") "%s",
        id, pools, id, id, twin ? "" : "]}}");
    const size_t length = strlen(json);
    if (twin)
        put(json + length, sizeof json - length, "," ARMS("wrong", "3") "," ARMS("twin", "2") "," ARMS("gone", "9") "]}}", id, id, id);
#undef ARMS
    put(name, sizeof name, "data/%s/pack.json", id);
    add(zip, name, json);
    for (size_t i = 0; i < sizeof files / sizeof *files; ++i) {
        put(name, sizeof name, files[i], id);
        add(zip, name, "x");
    }
    const char *const documents[][2] = {{"zapper", good}, {"bolt", power}, {"wrong", good}, {"twin", twin}};
    for (size_t i = 0; i < (twin ? 4 : 2); ++i) {
        put(name, sizeof name, "data/%s/%s/weapon.json", id, documents[i][0]);
        add_document(zip, name, documents[i][1], id);
    }
    Test_Check(inst_zip_writer_finish(zip, error, sizeof error) == 0, error);
}

#define BODY FX_ARMS_FILES FX_ARMS_HIGH FX_ARMS_PLACES FX_ARMS_AMMO FX_ARMS_MODES FX_ARMS_BOT "}"
static const char zapper[] = "{" FX_ARMS_HEAD("zapper") FX_ARMS_USE("cells") BODY;
static const char bolt[] = "{" FX_ARMS_HEAD("bolt") FX_ARMS_USE("power") BODY;
static const char twin[] = "{" FX_ARMS_HEAD("twin") FX_ARMS_USE("cells") BODY;
#undef BODY
#define FED_BOLT                                                                                                       \
    "{" FX_ARMS_HEAD("bolt") "\"ammo_pool\":\"energy\",\"slot_group\":\"energy\",\"suppressed\":false,"  \
    FX_ARMS_FILES FX_ARMS_HIGH FX_ARMS_PLACES                                                               \
    "\"ammo\":{\"magazine\":0,\"reload_seconds\":0,\"start\":10,\"pickup\":10}," FX_ARMS_MODES FX_ARMS_BOT "}"

/** The pools of a pack: a wrong one, one with too few weapons and one that an accepted pack describes otherwise refuse the pack. */
static void check_pools(void)
{
#define POOL(id, max, start, pickup, rest)                                                                             \
    "{\"id\":\"" id "\",\"title\":\"Cells\",\"max\":" max ",\"start\":" start ",\"pickup_amount\":" pickup "," rest "}"
#define SHARED "\"kind\":\"shared\",\"fallback_pool\":\"bullets\""
#define LIST(pools) "\"ammo_pools\":[" pools "]"
#define CELLS POOL("cells", "60", "24", "12", SHARED)
    static const char *const bad[] = {
        "\"ammo_pools\":null",
        "\"ammo_pools\":{}",
        LIST(POOL("cells", "0", "0", "1", SHARED)),
        LIST(POOL("cells", "60", "61", "12", SHARED)),
        LIST(POOL("cells", "60", "24", "0", SHARED)),
        LIST(POOL("cells", "60", "24", "12", "\"kind\":\"own\"")),
        LIST(POOL("cells", "60", "24", "12", "\"kind\":\"shared\"")),
        LIST(POOL("cells", "60", "24", "12", "\"kind\":\"power_pickup\",\"fallback_pool\":\"bullets\"")),
        LIST(POOL("cells", "60", "24", "12", "\"kind\":\"shared\",\"fallback_pool\":\"cells\"")),
        LIST(POOL("cells", "60", "24", "12", "\"kind\":\"shared\",\"fallback_pool\":\"none\"")),
        LIST(POOL("cells", "60", "24", "12", "\"note\":1," SHARED)),
        LIST(CELLS "," CELLS),
        LIST(CELLS "," POOL("energy", "60", "24", "12", SHARED)),
        LIST(CELLS "," POOL("spare", "60", "24", "12", SHARED)),
        LIST(CELLS "," POOL("sun", "3", "1", "1", "\"kind\":\"power_pickup\"")),
    };
    char user[600], id[16];
    put(user, sizeof user, "%s/pools", root);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        put(id, sizeof id, "bad%02u", (unsigned)i);
        armed_pack(user, id, bad[i], zapper, bolt, nullptr);
    }
    armed_pack(user, "good", FX_ARMS_POOLS, zapper, bolt, nullptr);
    armed_pack(user, "lone", FX_ARMS_POOLS, zapper, FED_BOLT, nullptr); /* one weapon alone for a shared pool */
    armed_pack(user, "other", LIST(POOL("cells", "50", "24", "12", SHARED)), zapper, bolt, nullptr);
    armed_pack(user, "same", LIST(CELLS), zapper, bolt, nullptr);
    Test_Check(Pack_AdditiveOpen(user, nullptr, 0) == MOTECH_OK && Pack_AdditiveCount() == 2, "only the packs with good pools are taken");
    const Pack_Additive *good = Pack_AdditiveAt(0), *same = Pack_AdditiveAt(1);
    Test_Check(!strcmp(good->id, "good") && !strcmp(same->id, "same") && good->pool_count == 1 && good->pools[0].max == 60 &&
                   good->pools[0].fallback == PACK_AMMO_BULLETS,
               "two packs may say the same of a pool");
    Test_Check(good->weapons[0].spec.ammo.pool == &good->pools[0] && good->weapons[1].spec.ammo.pool == &good->pools[0],
               "each weapon knows its pool");
    Pack_AdditiveClose();
#undef CELLS
#undef LIST
#undef SHARED
#undef POOL
}

/** Weapons are numbered through all packs, one that does not fit is hidden alone, and the menus get the open ones by their keys. */
static void check_arms(void)
{
    char user[600];
    put(user, sizeof user, "%s/arms", root);
    armed_pack(user, "zest", FX_ARMS_POOLS, zapper, bolt, twin);
    Test_Check(Pack_AdditiveOpen(user, nullptr, 0) == MOTECH_OK && Pack_AdditiveCount() == 1, "the armed pack opens");
    const Pack_Additive *zest = Pack_AdditiveAt(0);
    Test_Check(zest->weapon_count == 2 && !strcmp(zest->weapons[0].name, "zest:zapper") && !strcmp(zest->weapons[1].id, "bolt"),
               "the good weapons, by their order");
    static const char *const hidden[] = {"wrong", "twin", "gone"};
    Test_Check(zest->hidden_count == 3, "the others are hidden");
    for (size_t i = 0; i < 3; ++i)
        Test_Check(!strcmp(zest->hidden[i].id, hidden[i]) && zest->hidden[i].list == PACK_LIST_WEAPONS, hidden[i]);
    Test_Check(Pack_ArsenalCount() == 2 && Pack_ArsenalFind("zest:bolt") == PACK_WEAPON_FIRST + 1 && Pack_ArsenalFind("zest:wrong") == -1 &&
                   Pack_ArsenalFind(nullptr) == -1,
               "the numbers of the weapons");
    Test_Check(Pack_ArsenalByNumber(21) == nullptr && Pack_ArsenalByNumber(PACK_WEAPON_FIRST + 2) == nullptr &&
                   !strcmp(Pack_ArsenalName(PACK_WEAPON_FIRST), "zest:zapper"),
               "a number of the cartridge and one past the row name none");
    Test_Check(Pack_ArsenalOpen(PACK_KEYS_BULLETS, 0) == PACK_WEAPON_FIRST && Pack_ArsenalOpen(PACK_KEYS_BULLETS, 1) == -1 &&
                   Pack_ArsenalOpen(PACK_KEYS_POWER, 0) == PACK_WEAPON_FIRST + 1 && Pack_ArsenalOpen(PACK_KEYS_EXPLOSIVES, 0) == -1 &&
                   Pack_ArsenalOpenCount(PACK_KEYS_BULLETS) == 1 && Pack_ArsenalOpenCount(PACK_KEYS_ENERGY) == 0,
               "the open weapons of each pair of keys");
    const int icon = Pack_ArsenalPictureOf(PACK_WEAPON_FIRST + 1, PACK_PICTURE_ICON);
    Test_Check(!strcmp(Pack_ArsenalPicture(icon), "images/zest/icon.png") &&
                   Pack_ArsenalPicture(Pack_ArsenalPictureOf(PACK_WEAPON_FIRST, PACK_PICTURE_CROSSHAIR)) == nullptr &&
                   Pack_ArsenalPicture(35) == nullptr,
               "the pictures");
    Pack_ArsenalHide(PACK_WEAPON_FIRST, "the test says so");
    Test_Check(Pack_ArsenalCount() == 2 && Pack_ArsenalOpen(PACK_KEYS_BULLETS, 0) == -1 && Pack_ArsenalFind("zest:bolt") == PACK_WEAPON_FIRST + 1,
               "a weapon hidden later keeps its number and no menu gets it");
    Pack_AdditiveClose();
}

static bool all_off(void *user, const char *id, Pack_List list, const char *entry)
{
    (void)user;
    (void)id;
    (void)list;
    (void)entry;
    return false;
}

static bool done(void *user, const char *id, const char *step)
{
    (void)id;
    return !strcmp(step, user);
}

/** An entry is closed only while Unlock All is off and the step that opens it is not done. */
static void unlock_question(void)
{
    static Pack_Opened opened[] = {{PACK_LIST_CHARACTERS, "brute"}};
    static const Pack_Unlock steps[] = {{.id = "first", .count = 1, .opens = opened, .open_count = 1}};
    const Pack_Additive info = {.id = "fixture", .unlocks = steps, .unlock_count = 1};
    Test_Check(Pack_EntryOpen(&info, PACK_LIST_CHARACTERS, "brute"), "Unlock All is on until a source says otherwise");
    Pack_UnlockSwitches(all_off, nullptr);
    Test_Check(!Pack_EntryOpen(&info, PACK_LIST_CHARACTERS, "brute") &&
                   Pack_EntryOpen(&info, PACK_LIST_CHARACTERS, "scout") &&
                   Pack_EntryOpen(&info, PACK_LIST_ARENAS, "brute"),
               "only the entry that a step names is closed");
    static char first[] = "first";
    Pack_UnlockProgress(done, first);
    Test_Check(Pack_EntryOpen(&info, PACK_LIST_CHARACTERS, "brute"), "a done step opens it");
    Pack_UnlockSwitches(nullptr, nullptr);
    Pack_UnlockProgress(nullptr, nullptr);
    Pack_Additive earned = info;
    earned.earned_only[PACK_LIST_CHARACTERS] = true;
    Test_Check(!Pack_EntryOpen(&earned, PACK_LIST_CHARACTERS, "brute") && Pack_EntryOpen(&earned, PACK_LIST_CHARACTERS, "scout"),
               "Unlock All opens no entry of a list that its pack keeps to its steps");
    Pack_UnlockProgress(done, first);
    Test_Check(Pack_EntryOpen(&earned, PACK_LIST_CHARACTERS, "brute"), "a done step does");
    Pack_UnlockSwitches(nullptr, nullptr);
    Pack_UnlockProgress(nullptr, nullptr);
}

/* A pack with no entry whose pack.json has the given earned_only. */
static void earned_pack(const char *user, const char *id, const char *earned)
{
    char path[1024], error[160] = "", name[128], json[512];
    put(path, sizeof path, "%s/packs/%s", user, id);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK, path);
    put(path, sizeof path, "%s/packs/%s/%s.modpak", user, id, id);
    InstZipWriter *zip = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(zip != nullptr, error);
    put(json, sizeof json,
        "{\"schema\":\"motech.pack/1\",\"id\":\"%s\",\"kind\":\"modpak\",\"title\":\"Earned\",\"content\":{\"characters\":[],"
        "\"arenas\":[],\"weapons\":[],\"ammo_pools\":[],\"earned_only\":%s}}",
        id, earned);
    put(name, sizeof name, "data/%s/pack.json", id);
    add(zip, name, json);
    Test_Check(inst_zip_writer_finish(zip, error, sizeof error) == 0, error);
}

/** The lists that only their steps open: known names, each once. Anything else refuses the pack. */
static void check_earned_only(void)
{
    static const char *const bad[] = {"[]", "\"weapons\"", "[\"weapon\"]", "[1]", "[\"weapons\",\"weapons\"]", "null"};
    char user[600], id[8];
    put(user, sizeof user, "%s/earned", root);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        put(id, sizeof id, "bad%u", (unsigned)i);
        earned_pack(user, id, bad[i]);
    }
    earned_pack(user, "good", "[\"weapons\",\"characters\"]");
    Test_Check(Pack_AdditiveOpen(user, nullptr, 0) == MOTECH_OK && Pack_AdditiveCount() == 1, "only the good list is taken");
    const Pack_Additive *good = Pack_AdditiveAt(0);
    Test_Check(!strcmp(good->id, "good") && good->earned_only[PACK_LIST_CHARACTERS] && good->earned_only[PACK_LIST_WEAPONS] &&
                   !good->earned_only[PACK_LIST_ARENAS],
               "the named lists are kept to their steps");
    Pack_AdditiveClose();
}

/* Writes a pack of arenas a0, a1 and on, each with one list of modes. */
static void moded_pack(const char *user, const char *const *modes, int count)
{
    char path[1024], error[160] = "";
    static char json[4096];
    put(path, sizeof path, "%s/packs/moded", user);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK, path);
    put(path, sizeof path, "%s/packs/moded/moded.modpak", user);
    InstZipWriter *zip = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(zip != nullptr, error);
    int n = put(json, sizeof json,
                "{\"schema\":\"motech.pack/1\",\"id\":\"moded\",\"kind\":\"modpak\",\"title\":\"Moded\",\"content\":{\"characters\":[],"
                "\"weapons\":[],\"ammo_pools\":[],\"arenas\":[");
    for (int i = 0; i < count; ++i) {
        char level[64];
        put(level, sizeof level, "levels/moded/a%d/level.json", i);
        add(zip, level, "{}");
        n += put(json + n, sizeof json - (size_t)n,
                 "%s{\"id\":\"a%d\",\"title\":\"A\",\"order\":%d,\"level\":\"%s\",\"modes\":%s}", i ? "," : "", i, i, level,
                 modes[i]);
    }
    put(json + n, sizeof json - (size_t)n, "]}}");
    add(zip, "data/moded/pack.json", json);
    Test_Check(inst_zip_writer_finish(zip, error, sizeof error) == 0, error);
}

/** The modes of an arena: every word of the list is known and stands once, or the arena is hidden alone. */
static void check_modes(void)
{
    static const char *const good[] = {"[\"frag\"]", "[\"team\",\"frag\",\"tag\"]",
                                       "[\"flag\",\"monkey\",\"boss\"]",
                                       "[\"frag\",\"team\",\"tag\",\"flag\",\"monkey\",\"boss\"]"};
    static const char *const bad[] = {"[]", "\"frag\"", "[\"frag\",\"frag\"]", "[\"FRAG\"]", "[\"frags\"]", "[\"\"]", "[2]",
                                      "[\"frag\",null]", "[\"frag\\u0000\"]", "{\"frag\":true}"};
    enum { GOOD = sizeof good / sizeof good[0], BAD = sizeof bad / sizeof bad[0] };
    static const uint32_t read[GOOD] = {1u << PACK_MODE_FRAG,
                                        1u << PACK_MODE_FRAG | 1u << PACK_MODE_TEAM | 1u << PACK_MODE_TAG,
                                        1u << PACK_MODE_FLAG | 1u << PACK_MODE_MONKEY | 1u << PACK_MODE_BOSS,
                                        (1u << PACK_MODE_COUNT) - 1};
    const char *all[GOOD + BAD];
    char user[600];
    put(user, sizeof user, "%s/modes", root);
    memcpy((void *)all, (const void *)good, sizeof good);
    memcpy((void *)(all + GOOD), (const void *)bad, sizeof bad);
    moded_pack(user, all, GOOD + BAD);
    Test_Check(Pack_AdditiveOpen(user, nullptr, 0) == MOTECH_OK && Pack_AdditiveCount() == 1, "the pack opens");
    const Pack_Additive *pack = Pack_AdditiveAt(0);
    Test_Check(pack->arena_count == GOOD && pack->hidden_count == BAD, "a list that does not fit hides its arena alone");
    for (size_t i = 0; i < GOOD; ++i)
        Test_Check(pack->arenas[i].modes == read[i], "every listed mode is kept and no other");
    Test_Check(Pack_ArenaPlays(&pack->arenas[0], PACK_MODE_FRAG) && !Pack_ArenaPlays(&pack->arenas[0], PACK_MODE_TEAM) &&
                   Pack_ArenaPlays(&pack->arenas[1], PACK_MODE_TEAM) && !Pack_ArenaPlays(&pack->arenas[1], PACK_MODE_TAG),
               "an arena plays what it lists, but for Frag Tag, whose pads it cannot have");
    for (uint32_t mode = 0; mode < PACK_MODE_COUNT; ++mode)
        Test_Check(Pack_ArenaPlays(&pack->arenas[2], (Pack_Mode)mode) == (mode == PACK_MODE_FLAG),
                   "Capture the Flag is offered, Ape Tag and a boss match are not");
    Pack_AdditiveClose();
}

/* The packs that are off, by their ids. */
static char off_packs[64];

static bool is_on(void *user, const char *id, const Pack_Additive *held)
{
    Test_Check(user == off_packs && (!held || !strcmp(held->id, id)), "the switch gets the pack it is asked about");
    return !strstr(off_packs, id);
}

/** Reloads the packs of a user folder with some of them off. */
static void open_without(const char *user, const char *off)
{
    put(off_packs, sizeof off_packs, "%s", off);
    Test_Check(Pack_AdditiveOpen(user, nullptr, 0) == MOTECH_OK, "the packs reload");
}

/** The numbers that the packs beside alpha keep, whatever alpha does. */
static void check_neighbour(void)
{
    Test_Check(Pack_ArenaFind("beta:yard") == PACK_LEVEL_FIRST + 2 && Pack_CastFind("beta:scout") == PACK_CHARACTER_FIRST + 1 &&
                   Pack_CastOpen(1) && !Pack_ArenaByLevel(PACK_LEVEL_FIRST + 2)->hidden,
               "the other pack keeps its numbers and plays on");
}

/** A pack that is off has no arena and no character for anyone, keeps its place and comes back whole with no restart. */
static void check_switch(void)
{
    char user[600], path[700];
    put(user, sizeof user, "%s/switch", root);
    pack(user, "packs/alpha/alpha.rompack", "alpha", 2, nullptr);
    pack(user, "packs/beta/beta.rompack", "beta", 1, nullptr);
    Pack_UnlockSwitches(nullptr, nullptr);
    Pack_UnlockProgress(nullptr, nullptr);
    Pack_AdditiveSetSwitch(is_on, off_packs);
    open_without(user, "");
    const Pack_Additive *const alpha = Pack_AdditiveAt(0);
    Test_Check(!alpha->off && Pack_ArenaFind("alpha:yard1") == PACK_LEVEL_FIRST + 1 && Pack_CastOpen(0), "both packs are on");
    check_neighbour();

    open_without(user, "alpha");
    Test_Check(Pack_AdditiveCount() == 2 && Pack_AdditiveAt(0) == alpha && alpha->off, "a pack that is off is held");
    Test_Check(Pack_ArenaFind("alpha:yard") == -1 && Pack_ArenaFind("alpha:yard1") == -1 &&
                   Pack_ArenaByLevel(PACK_LEVEL_FIRST)->hidden,
               "its arenas are out");
    Test_Check(Pack_CastFind("alpha:scout") == -1 && !Pack_CastOpen(0) && !Pack_CharacterOffered(Pack_CastAt(0)),
               "its characters are out");
    check_neighbour();
    put(path, sizeof path, "%s/packs/alpha/alpha.rompack", user);
    Test_Check(motech_fs_host()->kind(motech_fs_host()->self, path) == MOTECH_FS_FILE, "its archive stays on the disk");

    Pack_EntryHide("alpha", PACK_LIST_ARENAS, "yard", "the test says so"); /* an entry that fails while the pack is off */
    open_without(user, "");
    Test_Check(!alpha->off && Pack_ArenaFind("alpha:yard1") == PACK_LEVEL_FIRST + 1 && Pack_CastOpen(0) &&
                   Pack_CastFind("alpha:scout") == PACK_CHARACTER_FIRST,
               "the pack is back under its numbers");
    Test_Check(Pack_ArenaFind("alpha:yard") == -1, "an entry that failed stays hidden");

    Pack_AdditiveClose();
    open_without(user, "alpha");
    Test_Check(Pack_AdditiveAt(0)->off && Pack_ArenaFind("alpha:yard") == -1 && !Pack_CastOpen(0),
               "a pack may be off from the start");
    check_neighbour();
    Pack_AdditiveClose();
}

/** The weapons of a pack that is off are out, and it makes room for a pack that says something else of its ammunition. */
static void check_switched_arms(void)
{
    static const char other_cells[] =
        "\"ammo_pools\":[{\"id\":\"cells\",\"title\":\"Cells\",\"max\":50,\"start\":24,\"pickup_amount\":12,"
        "\"kind\":\"shared\",\"fallback_pool\":\"bullets\"}]";
    char user[600];
    put(user, sizeof user, "%s/switch_arms", root);
    armed_pack(user, "guns", FX_ARMS_POOLS, zapper, bolt, nullptr);
    armed_pack(user, "rival", other_cells, zapper, bolt, nullptr);
    open_without(user, "");
    Test_Check(Pack_AdditiveCount() == 1 && Pack_ArsenalFind("guns:zapper") == PACK_WEAPON_FIRST,
               "the rival cannot stand beside it");

    open_without(user, "guns");
    Test_Check(Pack_AdditiveCount() == 2 && Pack_ArsenalFind("guns:zapper") == -1 &&
                   Pack_ArsenalFind("rival:zapper") == PACK_WEAPON_FIRST + 2,
               "the rival comes in after it");
    Test_Check(Pack_ArsenalOpenCount(PACK_KEYS_BULLETS) == 1 && Pack_ArsenalOpen(PACK_KEYS_BULLETS, 0) == PACK_WEAPON_FIRST + 2 &&
                   Pack_ArsenalOpenCount(PACK_KEYS_POWER) == 1,
               "the menus and the draws get the weapons of the rival alone");

    open_without(user, "");
    Test_Check(Pack_AdditiveAt(0)->off && !Pack_AdditiveAt(1)->off, "a pack that clashes with one that is on stays off");
    open_without(user, "rival");
    Test_Check(!Pack_AdditiveAt(0)->off && Pack_AdditiveAt(1)->off && Pack_ArsenalFind("guns:bolt") == PACK_WEAPON_FIRST + 1 &&
                   Pack_ArsenalFind("rival:zapper") == -1,
               "the two change places in one reload");
    Pack_AdditiveClose();
    Pack_AdditiveSetSwitch(nullptr, nullptr);
}

int main(void)
{
    put(root, sizeof root, "%s/pack_additive_XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    unlock_question();
    Test_Check(mkdtemp(root) != nullptr, "work folder");
    pack(root, "base.pk3", "edition", 0, "textures/clash/0000.png");
    pack(root, "packs/fixture/fixture.rompack", "fixture", 1, nullptr);
    pack(root, "packs/second/second.rompack", "second", 2, nullptr);
    pack(root, "packs/wide/wide.rompack", "wide", 33, nullptr); /* more arenas than any fixed table held */
    pack(root, "packs/clash/clash.rompack", "clash", 1, "textures/clash/0000.png");
    pack(root, "packs/stray/stray.rompack", "stray", 1, "textures/fixture/0000.png");
    pack(root, "packs/loose/loose.rompack", "loose", 1, nullptr);
    pack(root, "packs/loose/note.pk3", "note", 0, nullptr);
    pack(root, "packs/two/two.rompack", "two", 1, nullptr);
    pack(root, "packs/two/two.modpak", "two", 1, nullptr);
    pack(root, "packs/named/named.rompack", "other", 1, nullptr);
    pack(root, "packs/disc/disc.modpak", "disc", 1, nullptr); /* its pack.json calls it a rompack */
    pack(root, "packs/picky/picky.rompack", "picky", 1, nullptr);
    pack(root, "packs/plain/plain.pk3", "plain", 0, nullptr); /* a folder without an additive archive */
    pack(root, "mods/hidden/hidden.rompack", "hidden", 1, nullptr); /* packs/ is the one folder that is read */
    pack(root, "downloads/sent/sent.modpak", "sent", 1, nullptr);
    patchy_pack(root);
    schema = "motech.pack/2"; /* any other version is refused, never read as this one */
    pack(root, "packs/old/old.rompack", "old", 1, nullptr);
    schema = "motech.pack/1";

    char path[1024];
    put(path, sizeof path, "%s/base.pk3", root);
    MoTechArchive *base = nullptr;
    Test_Check(motech_archive_open_file(path, true, &base) == MOTECH_OK, path);
    const MoTechArchive *editions[] = {base};

    Pack_AdditiveSetCheck(check, nullptr);
    Test_Check(Pack_AdditiveOpen(root, editions, 1) == MOTECH_OK, "open");
    const Pack_Additive *const first = Pack_AdditiveAt(0);
    Test_Check(Pack_AdditiveOpen(root, editions, 1) == MOTECH_OK && Pack_AdditiveAt(0) == first,
               "a held pack is not read again");
    Test_Check(Pack_AdditiveCount() == 4 && !strcmp(Pack_AdditiveAt(0)->id, "fixture") &&
                   !strcmp(Pack_AdditiveAt(1)->id, "second") && !strcmp(Pack_AdditiveAt(2)->id, "wide") &&
                   !Pack_AdditiveAt(4),
               "only the good packs, by id");
    for (size_t i = 0; i < Pack_AdditiveCount(); ++i)
        Test_Check(Pack_AdditiveAt(i)->rompack, "a rompack says that it is one");
    Test_Check(taken_at_check == 1, "a check sees the packs taken before");
    Test_Check(Pack_AdditiveArchive(0) && !Pack_AdditiveArchive(4), "archives");
    const Pack_Additive *fixture = Pack_AdditiveAt(0);
    Test_Check(fixture->character_count == 1 && !strcmp(fixture->characters[0].id, "scout") &&
                   !strcmp(fixture->characters[0].model, "models/fixture/scout.glb"),
               "characters");
    const Pack_Arena *yard = Pack_ArenaByLevel(PACK_LEVEL_FIRST);
    Test_Check(yard && !strcmp(yard->name, "fixture:yard") && !strcmp(yard->directory, "levels/fixture/yard"),
               "the first arena");
    Test_Check(Pack_ArenaFind("fixture:yard") == 64 && Pack_ArenaFind("second:yard1") == 66 &&
                   Pack_ArenaFind("wide:yard") == 67 && Pack_ArenaFind("wide:yard32") == 99,
               "level numbers follow the pack ids");
    Test_Check(!strcmp(Pack_ArenaName(65), "second:yard") && !Pack_ArenaName(0) && !Pack_ArenaName(-1) &&
                   !Pack_ArenaByLevel(101),
               "names");
    check_patchy(Pack_AdditiveAt(3));
    const char *old = Pack_AdditiveRefusal("old");
    Test_Check(old && strstr(old, "is motech.pack/2 and the game reads motech.pack/1"), "the reason of a refusal is kept");
    Test_Check(!Pack_AdditiveRefusal("fixture") && !Pack_AdditiveRefusal("absent"), "and of no other folder");

    /* A pack added later goes after the held ones, though its id sorts first, and takes the next level number. */
    pack(root, "packs/added/added.rompack", "added", 1, nullptr);
    Test_Check(Pack_AdditiveOpen(root, editions, 1) == MOTECH_OK && Pack_AdditiveCount() == 5 &&
                   !strcmp(Pack_AdditiveAt(4)->id, "added") && Pack_AdditiveAt(0) == first,
               "the added pack follows");
    Test_Check(Pack_ArenaFind("added:yard") == 101 && Pack_ArenaFind("fixture:yard") == 64 &&
                   Pack_ArenaFind("wide:yard32") == 99,
               "the held level numbers stay");
    Pack_AdditiveDrop(4);
    Test_Check(Pack_AdditiveCount() == 4 && Pack_ArenaFind("added:yard") == -1 && Pack_AdditiveAt(0) == first,
               "a drop takes the added pack away");
    Test_Check(Pack_AdditiveOpen(root, editions, 1) == MOTECH_OK && Pack_ArenaFind("added:yard") == 101,
               "the dropped pack's numbers are free again");
    Pack_AdditiveClose();
    Test_Check(!Pack_AdditiveCount() && Pack_ArenaFind("fixture:yard") == -1, "closed");
    Test_Check(!Pack_AdditiveRefusal("old"), "with no refusal left");
    Test_Check(Pack_AdditiveOpen(path, nullptr, 0) == MOTECH_ERR_IO, "a user folder that is a file");
    Pack_AdditiveClose();
    motech_archive_close(base);
    check_music();
    check_modes();
    check_earned_only();
    check_pools();
    check_arms();
    check_switch();
    check_switched_arms();
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, root) == MOTECH_OK, "clean");
    return 0;
}
