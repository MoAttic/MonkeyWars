/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the catalog of the additive packs (assets/pack_additive.h) on small packs that the test writes. */
#include "assets/pack_additive.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_pk3.h"
#include "assets/pack_unlock.h"
#include "motech/fs.h"
#include "packaging/native/inst_zip.h"
#include "tests/test_check.h"

static char root[512];
static size_t taken_at_check = 99;
static const char *schema = "motech.pack/2";

static void add(InstZipWriter *zip, const char *path, const char *text)
{
    Test_Check(inst_zip_writer_add(zip, path, text, strlen(text)) == 0, path);
}

/* Writes <user>/<rel> as a stored ZIP of one named pack. extra is one more path, nullptr for none. */
static void pack(const char *user, const char *rel, const char *id, int arenas, const char *extra)
{
    char path[1024], error[160] = "";
    (void)snprintf(path, sizeof path, "%s/%s", user, rel);
    char *slash = strrchr(path, '/');
    *slash = '\0';
    Test_Check(motech_fs_mkdirs(motech_fs_host(), path) == MOTECH_OK, path);
    *slash = '/';
    InstZipWriter *zip = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(zip != nullptr, error);
    static char json[16384];
    int n = snprintf(json, sizeof json,
                     "{\"schema\":\"%s\",\"id\":\"%s\",\"kind\":\"rompack\",\"title\":\"Fixture\","
                     "\"characters\":[{\"id\":\"scout\",\"title\":\"Scout\",\"order\":1,"
                     "\"model\":\"models/%s/scout.glb\",\"moves\":[\"idle_breath\"],"
                     "\"portrait\":\"images/%s/scout.png\"}],\"weapons\":[],\"arenas\":[",
                     schema, id, id, id);
    for (int i = 0; i < arenas; ++i) {
        char arena[16] = "yard", level[128];
        if (i) (void)snprintf(arena, sizeof arena, "yard%d", i);
        (void)snprintf(level, sizeof level, "levels/%s/%s/level.json", id, arena);
        add(zip, level, "{}");
        n += snprintf(json + n, sizeof json - (size_t)n,
                      "%s{\"id\":\"%s\",\"title\":\"Yard\",\"order\":%d,\"level\":\"%s\",\"modes\":[\"frag\"]}",
                      i ? "," : "", arena, i, level);
    }
    (void)snprintf(json + n, sizeof json - (size_t)n, "]}");
    char name[128];
    (void)snprintf(name, sizeof name, "data/%s/pack.json", id);
    add(zip, name, json);
    (void)snprintf(name, sizeof name, "models/%s/scout.glb", id);
    add(zip, name, "glb");
    (void)snprintf(name, sizeof name, "images/%s/scout.png", id);
    add(zip, name, "png");
    if (extra) add(zip, extra, "x");
    Test_Check(inst_zip_writer_finish(zip, error, sizeof error) == 0, error);
}

static bool check(void *user, const MoTechVfs *vfs, const Pack_Additive *info, char *why, size_t capacity)
{
    (void)user;
    char path[PACK_DIR_BYTES];
    (void)snprintf(path, sizeof path, "data/%s/pack.json", info->id);
    Test_Check(motech_vfs_exists(vfs, path), "the check sees the pack");
    Test_Check(!motech_vfs_exists(vfs, "data/fixture/pack.json") || !strcmp(info->id, "fixture"), "and no other");
    if (!strcmp(info->id, "picky")) {
        (void)snprintf(why, capacity, "%s: not wanted", path);
        return false;
    }
    if (!strcmp(info->id, "second")) taken_at_check = Pack_AdditiveCount();
    return true;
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
    Pack_UnlockSources(all_off, nullptr, nullptr);
    Test_Check(!Pack_EntryOpen(&info, PACK_LIST_CHARACTERS, "brute") &&
                   Pack_EntryOpen(&info, PACK_LIST_CHARACTERS, "scout") &&
                   Pack_EntryOpen(&info, PACK_LIST_ARENAS, "brute"),
               "only the entry that a step names is closed");
    static char first[] = "first";
    Pack_UnlockSources(all_off, done, first);
    Test_Check(Pack_EntryOpen(&info, PACK_LIST_CHARACTERS, "brute"), "a done step opens it");
    Pack_UnlockSources(nullptr, nullptr, nullptr);
}

int main(void)
{
    (void)snprintf(root, sizeof root, "%s/pack_additive_XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
    unlock_question();
    Test_Check(mkdtemp(root) != nullptr, "work folder");
    pack(root, "base.pk3", "edition", 0, "textures/clash/0000.png");
    pack(root, "mods/fixture/fixture.rompack", "fixture", 1, nullptr);
    pack(root, "mods/second/second.rompack", "second", 2, nullptr);
    pack(root, "mods/wide/wide.rompack", "wide", 33, nullptr); /* more arenas than any fixed table held */
    pack(root, "mods/clash/clash.rompack", "clash", 1, "textures/clash/0000.png");
    pack(root, "mods/stray/stray.rompack", "stray", 1, "textures/fixture/0000.png");
    pack(root, "mods/loose/loose.rompack", "loose", 1, nullptr);
    pack(root, "mods/loose/note.pk3", "note", 0, nullptr);
    pack(root, "mods/two/two.rompack", "two", 1, nullptr);
    pack(root, "mods/two/two.modpak", "two", 1, nullptr);
    pack(root, "mods/named/named.rompack", "other", 1, nullptr);
    pack(root, "mods/disc/disc.modpak", "disc", 1, nullptr); /* its pack.json calls it a rompack */
    pack(root, "mods/picky/picky.rompack", "picky", 1, nullptr);
    pack(root, "mods/plain/plain.pk3", "plain", 0, nullptr); /* an override mod */
    schema = "motech.pack/1"; /* the version before is refused, never read as it was */
    pack(root, "mods/old/old.rompack", "old", 1, nullptr);
    schema = "motech.pack/2";

    char path[1024], error[160] = "";
    (void)snprintf(path, sizeof path, "%s/base.pk3", root);
    Pack_Pk3 *base = Pack_Pk3Open(path, error, sizeof error);
    Test_Check(base != nullptr, error);
    const Pack_Pk3 *editions[] = {base};

    Pack_AdditiveSetCheck(check, nullptr);
    Test_Check(Pack_AdditiveOpen(root, editions, 1) == MOTECH_OK, "open");
    Test_Check(Pack_AdditiveOpen(root, editions, 1) == MOTECH_ERR_EXISTS, "the packs are read once");
    Test_Check(Pack_AdditiveCount() == 3 && !strcmp(Pack_AdditiveAt(0)->id, "fixture") &&
                   !strcmp(Pack_AdditiveAt(1)->id, "second") && !strcmp(Pack_AdditiveAt(2)->id, "wide") &&
                   !Pack_AdditiveAt(3),
               "only the good packs, by id");
    Test_Check(taken_at_check == 1, "a check sees the packs taken before");
    Test_Check(Pack_AdditiveArchive(0) && !Pack_AdditiveArchive(3), "archives");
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
                   !Pack_ArenaByLevel(100),
               "names");
    Pack_AdditiveClose();
    Test_Check(!Pack_AdditiveCount() && Pack_ArenaFind("fixture:yard") == -1, "closed");
    Test_Check(Pack_AdditiveOpen(path, nullptr, 0) == MOTECH_ERR_IO, "a user folder that is a file");
    Pack_AdditiveClose();
    Pack_Pk3Close(base);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, root) == MOTECH_OK, "clean");
    return 0;
}
