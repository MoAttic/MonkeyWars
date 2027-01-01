/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The layered mount over the real MoTech VFS and the mod list, on trees built on
 * disk. */
#include "../test_descriptors.h"
#include "../test_text.h"
#include "assets/pack_plugin.h"
#include "qcommon/com_game.h"
#include "fixture.h"
#include "motech/fs.h"
#include "qcommon/pack_mods.h"

#include <pthread.h>
#include <stdatomic.h>

#define GAME "games/ragewars/"
#define OVER "overrides/ragewars/"

/* The value the pack path holds in the mounted stack, "" when it cannot be read. */
static const char *read_text(const MoTechVfs *vfs, const char *path) {
    static _Thread_local char text[64];
    void *data = nullptr;
    size_t size = 0;
    text[0] = '\0';
    if (motech_vfs_read(vfs, path, &data, &size) == MOTECH_OK) {
        Test_Text(text, sizeof text, "%.*s", (int)size, (const char *)data);
        motech_vfs_free(data);
    }
    return text;
}

static int read_status(const MoTechVfs *vfs, const char *path) {
    void *data = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(vfs, path, &data, &size);
    if (status == MOTECH_OK) {
        motech_vfs_free(data);
    }
    return status;
}

/* ---- the layered mount ---- */

static void put_text_pk3(const Tree *tree, const char *rel, const char *path, const char *text) {
    tree_pk3(tree, rel, &(Entry){path, 0, text, strlen(text)}, 1);
}

static void test_layer_priority(void) {
    const Tree tree = tree_make();
    MoTechVfs *vfs = motech_vfs_create();
    CHECK(Pack_MountGame(vfs, tree.path, COM_GAME_RAGEWARS, nullptr) == MOTECH_ERR_NOT_FOUND); /* no games folder */
    char path[128];
    tree_path(&tree, GAME "keep", path, sizeof path);
    CHECK(Pack_MountGame(vfs, tree.path, COM_GAME_RAGEWARS, nullptr) == MOTECH_ERR_NOT_FOUND); /* zero packs */
    CHECK(motech_vfs_layer_count(vfs) == 0);
    CHECK(read_status(vfs, "data/who.txt") == MOTECH_ERR_NOT_FOUND);
    char editions[8][64];
    CHECK(Pack_MountedEditions(vfs, editions, 8) == 0);

    /* lowest first: an extra pack, then de < eu-x < eu < us < us-rev1 */
    static const char *const order[] = {"zz-extra", "de", "eu-x", "eu", "us", "us-rev1"};
    for (size_t i = 0; i < 6; ++i) {
        char file[64];
        Test_Text(file, sizeof file, GAME "%s.pk3", order[i]);
        put_text_pk3(&tree, file, "data/who.txt", order[i]);
        CHECK(Pack_MountGame(vfs, tree.path, COM_GAME_RAGEWARS, nullptr) == MOTECH_OK);
        CHECK(strcmp(read_text(vfs, "data/who.txt"), order[i]) == 0);
        CHECK(Pack_MountedEditions(vfs, editions, 8) == i + 1);
        CHECK(strcmp(editions[0], order[i]) == 0);
    }
    CHECK(Pack_MountedEditions(vfs, nullptr, 0) == 6);
    memset(editions, 'x', sizeof editions);
    CHECK(Pack_MountedEditions(vfs, editions, 1) == 6);
    CHECK(strcmp(editions[0], "us-rev1") == 0 && editions[1][0] == 'x');

    tree_write(&tree, OVER "data/who.txt", "override", 8);
    CHECK(Pack_Reload(vfs, tree.path, "ragewars", nullptr) == MOTECH_OK);
    CHECK(strcmp(read_text(vfs, "data/who.txt"), "override") == 0);
    put_text_pk3(&tree, "mods/m/b.pk3", "data/who.txt", "mod-b");
    put_text_pk3(&tree, "mods/m/a.pk3", "data/who.txt", "mod-a");
    CHECK(Pack_MountGame(vfs, tree.path, COM_GAME_RAGEWARS, "m") == MOTECH_OK);
    CHECK(strcmp(read_text(vfs, "data/who.txt"), "mod-b") == 0);
    put_text_pk3(&tree, "mods/m/c.PK3", "data/who.txt", "mod-c"); /* the extension ignores case */
    CHECK(Pack_Reload(vfs, tree.path, "ragewars", "m") == MOTECH_OK);
    CHECK(strcmp(read_text(vfs, "data/who.txt"), "mod-c") == 0);
    tree_write(&tree, "mods/m/data/who.txt", "loose", 5);
    CHECK(strcmp(read_text(vfs, "data/who.txt"), "loose") == 0); /* loose files are read live */
    CHECK(Pack_MountedEditions(vfs, editions, 8) == 6);          /* mod packs are no editions */

    /* a mod that is not there, and a broken pack, leave the live stack alone */
    CHECK(Pack_Reload(vfs, tree.path, "ragewars", "gone") == MOTECH_ERR_NOT_FOUND);
    tree_write(&tree, "mods/bad/broken.pk3", "PK", 2);
    CHECK(Pack_Reload(vfs, tree.path, "ragewars", "bad") == MOTECH_ERR_FORMAT);
    const Entry twice[] = {{"data/who.txt", 0, "1", 1}, {"data/who.txt", 0, "2", 1}};
    tree_pk3(&tree, "mods/dup/dup.pk3", twice, 2);
    CHECK(Pack_Reload(vfs, tree.path, "ragewars", "dup") == MOTECH_ERR_FORMAT);
    static const char *const invalid[] = {"../m", "M", "m/", "a b", "."};
    for (size_t i = 0; i < sizeof invalid / sizeof *invalid; ++i) {
        CHECK(Pack_Reload(vfs, tree.path, "ragewars", invalid[i]) == MOTECH_ERR_INVALID);
        CHECK(Pack_Reload(vfs, tree.path, invalid[i], nullptr) == MOTECH_ERR_INVALID);
    }
    CHECK(strcmp(read_text(vfs, "data/who.txt"), "loose") == 0);

    CHECK(Pack_MountGame(nullptr, tree.path, COM_GAME_RAGEWARS, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_MountGame(vfs, nullptr, COM_GAME_RAGEWARS, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_MountGame(vfs, "", COM_GAME_RAGEWARS, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_MountGame(vfs, tree.path, nullptr, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_Reload(vfs, tree.path, "", nullptr) == MOTECH_ERR_INVALID);
    char overlong[5000];
    memset(overlong, 'u', sizeof overlong - 1);
    overlong[sizeof overlong - 1] = '\0';
    CHECK(Pack_Reload(vfs, overlong, "ragewars", nullptr) == MOTECH_ERR_INVALID);
    CHECK(Pack_OverrideFileCount(overlong, "ragewars") == 0);
    CHECK(Pack_Plugin(vfs).api != nullptr && Pack_Plugin(nullptr).api == nullptr);

    Pack_Unmount(vfs);
    Pack_Unmount(vfs);
    Pack_Unmount(nullptr);
    CHECK(Pack_MountedEditions(vfs, editions, 8) == 0);
    CHECK(Pack_MountedEditions(nullptr, editions, 8) == 0);
    motech_vfs_destroy(vfs);
    tree_drop(&tree);
}

static void test_paths_and_caps(void) {
    const Tree tree = tree_make();
    /* "data/" + segments + ".txt" at exactly 255 and at 256 bytes */
    char longest[257], over[257];
    memset(longest, 'q', sizeof longest);
    memcpy(longest, "data/", 5);
    for (size_t i = 65; i < 250; i += 60) {
        longest[i] = '/';
    }
    memcpy(over, longest, sizeof over);
    memcpy(longest + 251, ".txt", 5);
    memcpy(over + 252, ".txt", 5);
    uint8_t nul[3] = {'a', 0, 'b'};
    const Entry entries[] = {
        {longest, 0, "255", 3},
        {"data/nul.txt", 0, nul, 3},     {"data/empty.txt", 0, "", 0},
        {"Data/upper.txt", 0, "u", 1},   {"data/dir.bin/inside.txt", 0, "i", 1},
        {"data/shadow.txt", 0, "pk", 2},
    };
    tree_pk3(&tree, GAME "us.pk3", entries, 6);
    tree_write(&tree, OVER "data/shadow.txt/child.txt", "c", 1); /* a directory over a file */
    tree_write(&tree, OVER ".hidden/x.txt", "h", 1);
    tree_write(&tree, OVER "data/.x.txt", "h", 1);

    MoTechVfs *vfs = motech_vfs_create();
    CHECK(Pack_MountGame(vfs, tree.path, COM_GAME_RAGEWARS, "") == MOTECH_OK);
    CHECK(strlen(longest) == 255 && strcmp(read_text(vfs, longest), "255") == 0);
    CHECK(strlen(over) == 256 && read_status(vfs, over) == MOTECH_ERR_INVALID);
    CHECK(read_status(vfs, "data/nul.txt") == MOTECH_ERR_FORMAT);
    CHECK(read_status(vfs, "data/empty.txt") == MOTECH_OK);
    static const char *const unsafe[] = {"Data/upper.txt",
                                         "data\\shadow.txt",
                                         "data//shadow.txt",
                                         "/data/shadow.txt",
                                         "data/../data/shadow.txt",
                                         "data/shadow.txt/",
                                         "./data/shadow.txt",
                                         "",
                                         "@vfs/data"};
    for (size_t i = 0; i < sizeof unsafe / sizeof *unsafe; ++i) {
        CHECK(read_status(vfs, unsafe[i]) == MOTECH_ERR_INVALID);
    }
    CHECK(read_status(vfs, nullptr) == MOTECH_ERR_INVALID);
    CHECK(strcmp(read_text(vfs, "data/shadow.txt"), "pk") == 0); /* the file below still answers */
    CHECK(strcmp(read_text(vfs, "data/shadow.txt/child.txt"), "c") == 0);
    CHECK(Pack_OverrideFileCount(tree.path, "ragewars") == 1); /* hidden names are not counted */
    CHECK(Pack_OverrideFileCount(tree.path, "none") == 0);
    CHECK(Pack_OverrideFileCount(nullptr, "ragewars") == 0);
    CHECK(Pack_OverrideFileCount(tree.path, nullptr) == 0);
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
    tree_drop(&tree);
}

typedef struct {
    size_t count;
    char last[512];
    bool sorted_unique;
} Listing;

static void take_listed(void *user, const char *path, size_t layer) {
    (void)layer;
    Listing *listing = user;
    listing->sorted_unique = listing->sorted_unique && strcmp(listing->last, path) < 0;
    Test_Text(listing->last, sizeof listing->last, "%s", path);
    listing->count++;
}

static void test_many_layers_and_churn(void) {
    enum { LAYERS = 40, CHURN = 150 };
    const Tree tree = tree_make();
    for (int i = 0; i < LAYERS; ++i) {
        char file[64], own[64], text[16];
        Test_Text(text, sizeof text, "%02d", i);
        Test_Text(own, sizeof own, "data/own%02d.txt", i);
        const Entry entries[] = {{"data/who.txt", 0, text, 2}, {own, 0, text, 2}};
        Test_Text(file, sizeof file, GAME "p%02d.pk3", i);
        tree_pk3(&tree, file, entries, 2);
        Test_Text(file, sizeof file, "mods/many/p%02d.pk3", i);
        tree_pk3(&tree, file, entries, i % 2 ? 2 : 1);
    }
    MoTechVfs *vfs = motech_vfs_create();
    CHECK(Pack_MountGame(vfs, tree.path, COM_GAME_RAGEWARS, "many") == MOTECH_OK);
    CHECK(strcmp(read_text(vfs, "data/who.txt"), "39") == 0);
    CHECK(strcmp(read_text(vfs, "data/own00.txt"), "00") == 0);
    CHECK(Pack_MountedEditions(vfs, nullptr, 0) == LAYERS);
    Listing listing = {.sorted_unique = true};
    CHECK(motech_vfs_list(vfs, "data/", take_listed, &listing) == MOTECH_OK);
    CHECK(listing.count == LAYERS + 1 && listing.sorted_unique);
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);

    const size_t before = Test_OpenDescriptors();
    for (int i = 0; i < CHURN; ++i) {
        MoTechVfs *one = motech_vfs_create();
        CHECK(Pack_MountGame(one, tree.path, COM_GAME_RAGEWARS, i % 2 ? "many" : nullptr) == MOTECH_OK);
        Pack_Unmount(one);
        motech_vfs_destroy(one);
    }
    CHECK(Test_OpenDescriptors() == before);

    /* the same VFS taken down and put up again */
    vfs = motech_vfs_create();
    for (int i = 0; i < CHURN; ++i) {
        CHECK(Pack_MountGame(vfs, tree.path, COM_GAME_RAGEWARS, i % 2 ? "many" : nullptr) == MOTECH_OK);
        CHECK(strcmp(read_text(vfs, "data/who.txt"), "39") == 0);
        Pack_Unmount(vfs);
    }
    motech_vfs_destroy(vfs);
    CHECK(Test_OpenDescriptors() == before);

    /* the additive packs hold one stack, so a second one is refused until the first is released */
    MoTechVfs *first = motech_vfs_create();
    MoTechVfs *second = motech_vfs_create();
    CHECK(Pack_MountGame(first, tree.path, COM_GAME_RAGEWARS, nullptr) == MOTECH_OK);
    CHECK(Pack_MountGame(second, tree.path, COM_GAME_RAGEWARS, "many") == MOTECH_ERR_EXISTS);
    Pack_Unmount(first);
    CHECK(Pack_MountGame(second, tree.path, COM_GAME_RAGEWARS, "many") == MOTECH_OK);
    CHECK(strcmp(read_text(second, "data/who.txt"), "39") == 0);
    Pack_Unmount(second);
    motech_vfs_destroy(first);
    motech_vfs_destroy(second);
    CHECK(Test_OpenDescriptors() == before);
    tree_drop(&tree);
}

typedef struct {
    const MoTechVfs *vfs;
    atomic_bool stop;
    atomic_int bad;
} Reader;

static void *read_loop(void *arg) {
    Reader *reader = arg;
    while (!atomic_load(&reader->stop)) {
        const char *text = read_text(reader->vfs, "data/who.txt");
        if (strcmp(text, "base") != 0 && strcmp(text, "mod") != 0) {
            atomic_fetch_add(&reader->bad, 1);
        }
    }
    return nullptr;
}

static void test_reload_under_readers(void) {
    const Tree tree = tree_make();
    put_text_pk3(&tree, GAME "us.pk3", "data/who.txt", "base");
    put_text_pk3(&tree, "mods/m/m.pk3", "data/who.txt", "mod");
    MoTechVfs *vfs = motech_vfs_create();
    CHECK(Pack_Reload(vfs, tree.path, "ragewars", nullptr) == MOTECH_OK); /* first reload mounts */
    Reader reader = {.vfs = vfs};
    pthread_t threads[3];
    for (size_t i = 0; i < 3; ++i) {
        CHECK(pthread_create(&threads[i], nullptr, read_loop, &reader) == 0);
    }
    for (int i = 0; i < 200; ++i) {
        CHECK(Pack_Reload(vfs, tree.path, "ragewars", i % 2 ? "m" : nullptr) == MOTECH_OK);
    }
    atomic_store(&reader.stop, true);
    for (size_t i = 0; i < 3; ++i) {
        CHECK(pthread_join(threads[i], nullptr) == 0);
    }
    CHECK(atomic_load(&reader.bad) == 0);
    CHECK(motech_vfs_layer_count(vfs) == 1);
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
    tree_drop(&tree);
}

/* ---- the mod list ---- */

static char saved_mod[64];
static bool refuse_save;

static bool save_mod(const char *game) {
    if (refuse_save) {
        return false;
    }
    Test_Text(saved_mod, sizeof saved_mod, "%s", game);
    return true;
}

static void put_mod(const Tree *tree, const char *id, const char *json, size_t size) {
    char file[128];
    Test_Text(file, sizeof file, "mods/%s/%s", id, json ? "mod.json" : "keep");
    tree_write(tree, file, json ? json : "", size);
}

#define PUT_JSON(tree, id, text) put_mod(tree, id, text, sizeof(text) - 1)

static void test_mod_list(void) {
    const Tree tree = tree_make();
    CHECK(Mods_Open(nullptr, nullptr, nullptr) == MOTECH_ERR_INVALID);
    CHECK(Mods_Open("", nullptr, nullptr) == MOTECH_ERR_INVALID && Mods_Count() == 0);
    CHECK(Mods_Open(tree.path, nullptr, nullptr) == MOTECH_OK && Mods_Count() == 1);
    CHECK(strcmp(Mods_Id(0), "") == 0 && strcmp(Mods_Name(0), "Vanilla") == 0);

    put_mod(&tree, "plain", nullptr, 0);
    PUT_JSON(&tree, "titled", "{\"version\":\"1.1\",\"name\":\"A Title\"}");
    PUT_JSON(&tree, "nameless", "{\"version\":\"1.1\"}");
    PUT_JSON(&tree, "empty-json", "");
    PUT_JSON(&tree, "cut-json", "{\"version\":\"1.1\",");
    PUT_JSON(&tree, "old-json", "{\"version\":\"1.0\"}");
    PUT_JSON(&tree, "nul-name", "{\"version\":\"1.1\",\"name\":\"a\\u0000b\"}");
    PUT_JSON(&tree, "nul-version", "{\"version\":\"1.1\\u0000\"}");
    PUT_JSON(&tree, "blank-name", "{\"version\":\"1.1\",\"name\":\"\"}");
    PUT_JSON(&tree, "number-name", "{\"version\":\"1.1\",\"name\":7}");
    PUT_JSON(&tree, "array-json", "[\"1.1\"]");
    put_mod(&tree, "Upper", nullptr, 0);
    put_mod(&tree, "dot.ted", nullptr, 0);
    tree_write(&tree, "mods/loose-file", "x", 1);
    const size_t huge = 70000;
    char *big = must_alloc(huge);
    memset(big, ' ', huge);
    put_mod(&tree, "huge-json", big, huge);
    free(big);

    CHECK(Mods_Open(tree.path, "titled", save_mod) == MOTECH_OK);
    CHECK(Mods_Count() == 4); /* vanilla, nameless, plain, titled */
    CHECK(strcmp(Mods_Id(1), "nameless") == 0 && strcmp(Mods_Name(1), "nameless") == 0);
    CHECK(strcmp(Mods_Id(2), "plain") == 0);
    CHECK(strcmp(Mods_Id(3), "titled") == 0 && strcmp(Mods_Name(3), "A Title") == 0);
    CHECK(Mods_Current() == 3);
    CHECK(Mods_Name(-1) == nullptr && Mods_Id(4) == nullptr && Mods_Id(INT32_MAX) == nullptr);
    CHECK(Mods_Follow("Upper") == MOTECH_ERR_NOT_FOUND && Mods_Current() == 3);
    CHECK(Mods_Follow(nullptr) == MOTECH_OK && Mods_Current() == 0);
    CHECK(Mods_Follow("plain") == MOTECH_OK && Mods_Current() == 2);

    Mods_Select(-1);
    Mods_Select(4);
    CHECK(Mods_Current() == 2 && !Mods_Saving());
    Mods_Select(1);
    CHECK(Mods_Current() == 1 && !Mods_Saving() && strcmp(saved_mod, "nameless") == 0);
    refuse_save = true;
    Mods_Select(3);
    CHECK(Mods_Current() == 1 && !Mods_Saving());
    refuse_save = false;

    CHECK(Mods_Open(tree.path, "gone", save_mod) == MOTECH_ERR_NOT_FOUND && Mods_Count() == 0);
    for (int i = 0; i < 40; ++i) {
        CHECK(Mods_Open(tree.path, "", i % 2 ? save_mod : nullptr) == MOTECH_OK);
        CHECK(Mods_Count() == 4);
    }
    Mods_Close();
    Mods_Close();
    CHECK(Mods_Count() == 0 && Mods_Id(0) == nullptr && Mods_Current() == 0);
    tree_drop(&tree);
}

int main(void) {
    test_layer_priority();
    test_paths_and_caps();
    test_many_layers_and_churn();
    test_reload_under_readers();
    test_mod_list();
    (void)printf("assets_roundtrip_mounts: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
