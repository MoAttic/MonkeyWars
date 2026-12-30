/* SPDX-License-Identifier: GPL-3.0-or-later */
/* code/qcommon/pack_mods.c and the mod tiers of code/assets/pack_plugin.c: the list, the choice and
 * the precedence. */
#include "fixture.h"

#include "../test_text.h"
#include "assets/pack_plugin.h"
#include "qcommon/com_game.h"
#include "motech/pack.h"
#include "qcommon/pack_mods.h"

static char saved[64];
static bool save_refuses;

static bool save_mod(const char *game) {
    if (save_refuses)
        return false;
    Test_Text(saved, sizeof saved, "%s", game);
    return true;
}

static void mod_metadata(const char *root) {
    /* Written in neither id order nor its reverse. */
    fx_text(root, "mods/zeta/data/a.json", "{}");
    fx_text(root, "mods/alpha/data/a.json", "{}");
    fx_text(root, "mods/named/mod.json", "{\"version\":\"1.1\",\"name\":\"Fancy Name\"}");
    fx_text(root, "mods/noname/mod.json", "{\"version\":\"1.1\"}");
    fx_text(root, "mods/old/mod.json", "{\"version\":\"1.0\",\"name\":\"Old\"}");
    fx_text(root, "mods/noversion/mod.json", "{\"name\":\"x\"}");
    fx_text(root, "mods/array/mod.json", "[\"1.1\"]");
    fx_text(root, "mods/notjson/mod.json", "{\"version\":");
    fx_text(root, "mods/emptyfile/mod.json", "");
    fx_text(root, "mods/emptyname/mod.json", "{\"version\":\"1.1\",\"name\":\"\"}");
    fx_text(root, "mods/control/mod.json", "{\"version\":\"1.1\",\"name\":\"a\\nb\"}");
    fx_text(root, "mods/number/mod.json", "{\"version\":\"1.1\",\"name\":7}");
    fx_text(root, "mods/folderjson/mod.json/x", "x");
    char *big = malloc(70000);
    if (!big)
        exit(2);
    memset(big, ' ', 70000);
    fx_put(root, "mods/big/mod.json", big, 70000);
    free(big);
    fx_text(root, "mods/Upper/data/a.json", "{}");
    fx_text(root, "mods/stray.txt", "not a mod");

    CHECK(Mods_Open(root, "", save_mod) == MOTECH_OK);
    static const char *const ids[] = {"", "alpha", "named", "noname", "zeta"};
    static const char *const names[] = {"Vanilla", "alpha", "Fancy Name", "noname", "zeta"};
    enum { LISTED = sizeof ids / sizeof ids[0] };
    CHECK(Mods_Count() == LISTED);
    for (int i = 0; i < LISTED && i < Mods_Count(); ++i)
        CHECK(strcmp(Mods_Id(i), ids[i]) == 0 && strcmp(Mods_Name(i), names[i]) == 0);
    CHECK(!Mods_Id(-1) && !Mods_Id(LISTED) && !Mods_Name(-1) && !Mods_Name(LISTED));
}

static void choice(const char *root) {
    CHECK(Mods_Current() == 0 && !Mods_Saving());
    Mods_Select(4);
    CHECK(Mods_Current() == 4 && strcmp(saved, "zeta") == 0 && !Mods_Saving());
    Mods_Select(1);
    CHECK(Mods_Current() == 1 && strcmp(saved, "alpha") == 0);
    Mods_Select(-1);
    Mods_Select(99);
    CHECK(Mods_Current() == 1 && strcmp(saved, "alpha") == 0);
    save_refuses = true;
    Mods_Select(2);
    CHECK(Mods_Current() == 1 && !Mods_Saving() && strcmp(saved, "alpha") == 0);
    save_refuses = false;
    Mods_Select(0);
    CHECK(Mods_Current() == 0 && !*saved);

    CHECK(Mods_Follow("noname") == MOTECH_OK && Mods_Current() == 3);
    CHECK(Mods_Follow("old") == MOTECH_ERR_NOT_FOUND && Mods_Current() == 3);
    CHECK(Mods_Follow(nullptr) == MOTECH_OK && Mods_Current() == 0);
    CHECK(Mods_Open(root, "named", nullptr) == MOTECH_OK && Mods_Current() == 2);
    Mods_Select(1); /* no save seam: the choice stays */
    CHECK(Mods_Current() == 2);
    CHECK(Mods_Open(root, "old", nullptr) == MOTECH_ERR_NOT_FOUND && Mods_Count() == 0);
    CHECK(Mods_Open("", "", nullptr) == MOTECH_ERR_INVALID && Mods_Count() == 0);

    char bare[FX_PATH];
    fx_join(bare, root, "nothing");
    CHECK(Mods_Open(bare, "", nullptr) == MOTECH_OK && Mods_Count() == 1);
    Mods_Close();
    CHECK(Mods_Count() == 0 && Mods_Current() == 0 && !Mods_Name(0));
}

#define JSON(from) "{\"from\":\"" from "\"}"

static void expect_text(const MoTechVfs *vfs, const char *path, const char *want) {
    void *data = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(vfs, path, &data, &size);
    if (status != MOTECH_OK || !data || size != strlen(want) || memcmp(data, want, size) != 0) {
        (void)fprintf(stderr, "%s: expected %s, got status %d %.*s\n", path, want, status,
                      (int)size, data ? (const char *)data : "");
        fx_failures++;
    }
    motech_vfs_free(data);
}

/* data/1.json is in every layer, data/2.json in all but the highest, and so on: each names the
 * layer that must win. */
static void layered_tree(const char *root) {
    const FxEntry games[] = {{.name = "data/1.json", .body = JSON("games")},
                             {.name = "data/2.json", .body = JSON("games")},
                             {.name = "data/3.json", .body = JSON("games")},
                             {.name = "data/4.json", .body = JSON("games")},
                             {.name = "data/5.json", .body = JSON("games")}};
    fx_pk3(root, "games/ragewars/us.pk3", games, 5);
    fx_text(root, "overrides/ragewars/data/1.json", JSON("override"));
    fx_text(root, "overrides/ragewars/data/2.json", JSON("override"));
    fx_text(root, "overrides/ragewars/data/3.json", JSON("override"));
    fx_text(root, "overrides/ragewars/data/4.json", JSON("override"));
    const FxEntry low[] = {{.name = "data/1.json", .body = JSON("B")},
                           {.name = "data/2.json", .body = JSON("B")},
                           {.name = "data/3.json", .body = JSON("B")}};
    const FxEntry high[] = {{.name = "data/1.json", .body = JSON("a")},
                            {.name = "data/2.json", .body = JSON("a")}};
    /* Byte order, not case blind order: "B.PK3" sorts below "a.pk3". */
    fx_pk3(root, "mods/top/a.pk3", high, 2);
    fx_pk3(root, "mods/top/B.PK3", low, 3);
    fx_text(root, "mods/top/data/1.json", JSON("loose"));
    fx_text(root, "mods/top/.hidden.pk3", "never opened");
    const FxEntry other[] = {{.name = "data/5.json", .body = JSON("other")}};
    fx_pk3(root, "mods/other/o.pk3", other, 1);
}

static void expect_vanilla(const MoTechVfs *vfs) {
    expect_text(vfs, "data/1.json", JSON("override"));
    expect_text(vfs, "data/4.json", JSON("override"));
    expect_text(vfs, "data/5.json", JSON("games"));
}

static void expect_top(const MoTechVfs *vfs) {
    expect_text(vfs, "data/1.json", JSON("loose"));
    expect_text(vfs, "data/2.json", JSON("a"));
    expect_text(vfs, "data/3.json", JSON("B"));
    expect_text(vfs, "data/4.json", JSON("override"));
    expect_text(vfs, "data/5.json", JSON("games"));
}

typedef struct {
    char text[512];
} Listing;

static void list_path(void *user, const char *path, size_t layer) {
    (void)layer;
    Listing *listing = user;
    const size_t used = strlen(listing->text);
    Test_Text(listing->text + used, sizeof listing->text - used, "%s;", path);
}

static void precedence(const char *root) {
    layered_tree(root);
    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs)
        exit(2);
    CHECK(Pack_MountGame(vfs, root, COM_GAME_RAGEWARS, "top") == MOTECH_OK);
    expect_top(vfs);
    /* The mod's archives are layers, not files of its loose folder. */
    Listing listing = {""};
    CHECK(motech_vfs_list(vfs, "", list_path, &listing) == MOTECH_OK);
    CHECK(strcmp(listing.text, "data/1.json;data/2.json;data/3.json;data/4.json;data/5.json;") ==
          0);

    CHECK(Pack_Reload(vfs, root, "ragewars", "other") == MOTECH_OK);
    expect_text(vfs, "data/5.json", JSON("other"));
    expect_text(vfs, "data/1.json", JSON("override"));
    CHECK(Pack_Reload(vfs, root, "ragewars", "") == MOTECH_OK);
    expect_vanilla(vfs);
    CHECK(Pack_Reload(vfs, root, "ragewars", "top") == MOTECH_OK);
    expect_top(vfs);

    /* Every refused reload leaves the live stack as it was. */
    CHECK(Pack_Reload(vfs, root, "ragewars", "absent") == MOTECH_ERR_NOT_FOUND);
    CHECK(Pack_Reload(vfs, root, "ragewars", "Bad") == MOTECH_ERR_INVALID);
    CHECK(Pack_Reload(vfs, root, "ragewars", "../top") == MOTECH_ERR_INVALID);
    CHECK(Pack_Reload(vfs, root, "Bad", "top") == MOTECH_ERR_INVALID);
    CHECK(Pack_Reload(vfs, root, "nogame", nullptr) == MOTECH_ERR_NOT_FOUND);
    fx_mkdir(root, "games/hollow");
    CHECK(Pack_Reload(vfs, root, "hollow", nullptr) == MOTECH_ERR_NOT_FOUND);
    fx_text(root, "mods/broken/bad.pk3", "this is long enough to be read and is not a zip archive");
    CHECK(Pack_Reload(vfs, root, "ragewars", "broken") == MOTECH_ERR_FORMAT);
    expect_top(vfs);
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
}

/* Catalog editions outrank every other pack. Unknown packs rank by name, the later name higher. */
static void edition_order(const char *root) {
    static const char *const files[] = {"eu.pk3",  "mmm.pk3",  "de.pk3", "us-rev1.pk3",
                                        "aaa.pk3", "eu-x.pk3", "us.pk3"};
    static const char *const order[] = {"us-rev1", "us", "eu", "eu-x", "de", "mmm", "aaa"};
    enum { PACKS = sizeof files / sizeof files[0] };
    for (int i = 0; i < PACKS; ++i) {
        char rel[64];
        Test_Text(rel, sizeof rel, "games/editions/%s", files[i]);
        fx_pk3(root, rel, nullptr, 0);
    }
    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs)
        exit(2);
    CHECK(Pack_MountGame(vfs, root, "editions", nullptr) == MOTECH_OK);
    char got[PACKS][64];
    CHECK(Pack_MountedEditions(vfs, got, PACKS) == PACKS);
    for (int i = 0; i < PACKS; ++i)
        CHECK(strcmp(got[i], order[i]) == 0);
    CHECK(Pack_MountedEditions(vfs, got, 2) == PACKS &&
          Pack_MountedEditions(vfs, nullptr, 0) == PACKS);
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
}

/* Several mods at once, the engine mount: the later name wins. */
static void ordered_mods(const char *root) {
    fx_text(root, "base/data/s.json", JSON("base"));
    fx_text(root, "base/data/only.json", JSON("base"));
    fx_text(root, "mods/one/data/s.json", JSON("one"));
    fx_text(root, "mods/two/data/s.json", JSON("two"));
    static const char *const forward[] = {"one", "two"};
    static const char *const backward[] = {"two", "one"};
    MoTechVfs *vfs = motech_vfs_create();
    if (!vfs)
        exit(2);
    CHECK(motech_vfs_mount(vfs, root, forward, 2) == MOTECH_OK);
    expect_text(vfs, "data/s.json", JSON("two"));
    CHECK(motech_vfs_remount(vfs, root, backward, 2) == MOTECH_OK);
    expect_text(vfs, "data/s.json", JSON("one"));
    CHECK(motech_vfs_remount(vfs, root, nullptr, 0) == MOTECH_OK);
    expect_text(vfs, "data/s.json", JSON("base"));
    expect_text(vfs, "data/only.json", JSON("base"));
    motech_vfs_destroy(vfs);
}

void mods_suite(void) {
    char root[FX_PATH];
    fx_tree(root);
    mod_metadata(root);
    choice(root);
    fx_drop(root);
    fx_tree(root);
    precedence(root);
    edition_order(root);
    ordered_mods(root);
    fx_drop(root);
}
