/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The content header of a mounted user folder (assets/pack_manifest.h): what each file changes in it, and that a pack
 * counts only where it belongs. */
#include "assets/pack_manifest.h"

#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_plugin.h"
#include "qcommon/com_game.h"
#include "motech/fs.h"
#include "packaging/native/inst_zip.h"
#include "qcommon/com_format.h"
#include "qcommon/com_identity.h"
#include "tests/test_check.h"

/* The build writes these for the game. */
const char com_engine_version[] = "1.1.0";
const char com_sim_abi[] = "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc";

/* Formats text that must fit its array. */
#define FORMAT(out, ...) Test_Check(Com_Format(out, sizeof(out), __VA_ARGS__), "the text fits its buffer")

static char root[512];
static MoTechVfs *vfs;

/**
 * Writes one file of the user folder.
 * @param rel Its path.
 * @param text Its text.
 */
static void put(const char *rel, const char *text)
{
    Test_Check(motech_fs_write_file(motech_fs_host(), root, rel, text, strlen(text)) == MOTECH_OK, rel);
}

/**
 * Writes one archive of the user folder.
 * @param rel Its path. The folder must exist.
 * @param files Pairs of path and text.
 * @param count The number of pairs.
 */
static void archive(const char *rel, const char *const files[][2], size_t count)
{
    char path[1024], error[160] = "";
    put(rel, ""); /* makes the folder */
    FORMAT(path, "%s/%s", root, rel);
    InstZipWriter *zip = inst_zip_writer_create(path, error, sizeof error);
    Test_Check(zip != nullptr, error);
    for (size_t i = 0; i < count; ++i)
        Test_Check(inst_zip_writer_add(zip, files[i][0], files[i][1], strlen(files[i][1])) == 0, files[i][0]);
    Test_Check(inst_zip_writer_finish(zip, error, sizeof error) == 0, error);
}

/**
 * Writes an additive pack with one rules file and one picture.
 * @param folder The folder in the user folder that takes it.
 * @param id Its id.
 * @param kind "rompack" or "modpak".
 */
static void additive(const char *folder, const char *id, const char *kind)
{
    char rel[256], manifest[256], rules[128], picture[128];
    FORMAT(rel, "%s/%s/%s.%s", folder, id, id, kind);
    FORMAT(manifest,
           "{\"schema\":\"motech.pack/1\",\"id\":\"%s\",\"kind\":\"%s\",\"title\":\"The %s\",\"content\":{\"characters\":[],"
           "\"arenas\":[],\"weapons\":[],\"ammo_pools\":[]}}",
           id, kind, id);
    char document[128];
    FORMAT(document, "data/%s/pack.json", id);
    FORMAT(rules, "data/%s/rules.json", id);
    FORMAT(picture, "textures/%s/a.png", id);
    const char *const files[][2] = {{document, manifest}, {rules, "{}"}, {picture, "png"}};
    archive(rel, files, 3);
}

/**
 * Mounts the user folder or reloads it, and builds the header.
 * @param mod The active mod, nullptr for none.
 * @return The header, which the caller frees.
 */
static Com_ContentManifest content(const char *mod)
{
    Test_Check(Pack_MountGame(vfs, root, COM_GAME_RAGEWARS, mod) == MOTECH_OK, "the user folder mounts");
    Com_ContentManifest header;
    char why[256] = "";
    const int status = Pack_ContentManifest(&header, why, sizeof why);
    Test_Check(status == MOTECH_OK && !why[0], why);
    return header;
}

/**
 * Finds a pack of a header.
 * @param header The header.
 * @param kind Its kind.
 * @param id Its id.
 * @return The pack, nullptr for none.
 */
static const Com_ContentPack *find(const Com_ContentManifest *header, Com_ContentKind kind, const char *id)
{
    for (size_t i = 0; i < header->pack_count; ++i)
        if (header->packs[i].kind == kind && !strcmp(header->packs[i].id, id)) return &header->packs[i];
    return nullptr;
}

/**
 * Checks which parts of a pack changed since an earlier header.
 * @param before The pack of the earlier header.
 * @param mod The active mod.
 * @param gameplay The gameplay part must have changed.
 * @param cosmetic The cosmetic part must have changed.
 * @param what The change that was made.
 */
static void expect_change(const Com_ContentPack *before, const char *mod, bool gameplay, bool cosmetic, const char *what)
{
    Com_ContentManifest now = content(mod);
    const Com_ContentPack *after = find(&now, before->kind, before->id);
    Test_Check(after && (strcmp(after->gameplay, before->gameplay) != 0) == gameplay &&
                   (strcmp(after->cosmetic, before->cosmetic) != 0) == cosmetic,
               what);
    Com_ContentFree(&now);
}

/** Only files that are known to change no more than looks and sound are cosmetic. */
static void cosmetic_paths(void)
{
    static const struct {
        const char *path, *pack;
        bool cosmetic;
    } rows[] = {{"textures/ui/a.png", nullptr, true},
                {"fonts/font.png", nullptr, true},
                {"audio/sfx/00000001.wav", nullptr, true},
                {"music/fixture/a.mid", "fixture", true},
                {"data/ui/pages/01.bin", nullptr, true},
                {"data/ui_menu_font.bin", nullptr, true},
                {"data/audio/cues.json", nullptr, true},
                {"levels/0003/lights.json", nullptr, true},
                {"levels/ragewars-light/0003/baked-light.bin", nullptr, true},
                {"data/fixture/music.bin", "fixture", true},
                {"data/fixture/pickups.json", "fixture", true},
                {"data/fixture/extract-manifest.json", "fixture", true},
                {"levels/0003/level.json", nullptr, false},
                {"levels/0003/collision.bin", nullptr, false},
                {"levels/0003/nav.bin", nullptr, false},
                {"models/0007.glb", nullptr, false},
                {"data/world/scene_geometry.bin", nullptr, false},
                {"data/catalog.json", nullptr, false},
                {"data/fixture/pack.json", "fixture", false},
                {"data/fixture/deep/music.bin", "fixture", false},
                {"data/audio/pack.json", "audio", false}}; /* a pack may have the name of a folder of the game */
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i)
        Test_Check(Pack_PathCosmetic(rows[i].path, rows[i].pack) == rows[i].cosmetic, rows[i].path);
}

/** The header names the build, the game and each pack of packs/, and no pack of another folder. */
static void whole_header(void)
{
    Com_ContentManifest header = content(nullptr);
    Test_Check(!strcmp(header.engine_version, "1.1.0") && header.net_protocol == COM_NET_PROTOCOL &&
                   !strcmp(header.sim_abi, com_sim_abi) && !header.fs_game[0] && !header.strict,
               "the build");
    const Com_ContentPack *cart = find(&header, COM_CONTENT_ROMPACK, "cart"),
                          *yard = find(&header, COM_CONTENT_MODPAK, "yard");
    Test_Check(header.pack_count == 3 && find(&header, COM_CONTENT_GAME, "ragewars"), "the game is one pack");
    Test_Check(cart && yard && !strcmp(cart->title, "The cart"), "the packs have their kind and title");
    Test_Check(!find(&header, COM_CONTENT_MODPAK, "sent") && !find(&header, COM_CONTENT_MODPAK, "lost"),
               "a download and a pack in mods/ are not mounted");
    Test_Check(Pack_AdditiveCount() == 2, "and not read");
    Com_ContentManifest again = content(nullptr);
    Com_ContentAnswer answer;
    Test_Check(Com_ContentCompare(&header, &again, &answer) == COM_CONTENT_MATCH, "the same folder matches itself");
    Com_ContentFree(&again);
    Com_ContentFree(&header);
}

/** Turns the pack yard off, as a Pack_AdditiveSwitchFn. */
static bool without_yard(void *user, const char *id, const Pack_Additive *held)
{
    (void)user;
    (void)held;
    return strcmp(id, "yard") != 0;
}

/** A pack that is off is in no header, so a match that needs it says that it is missing. */
static void turned_off_pack(void)
{
    Com_ContentManifest whole = content(nullptr);
    Pack_AdditiveSetSwitch(without_yard, nullptr);
    Com_ContentManifest less = content(nullptr);
    Com_ContentAnswer answer;
    Test_Check(less.pack_count == 2 && !find(&less, COM_CONTENT_MODPAK, "yard") && find(&less, COM_CONTENT_ROMPACK, "cart"),
               "the header leaves the pack out");
    Test_Check(Com_ContentCompare(&whole, &less, &answer) == COM_CONTENT_MISSING_MODPAK && !strcmp(answer.id, "yard"),
               "a match with the pack names it");
    Test_Check(Com_ContentCompare(&less, &whole, &answer) == COM_CONTENT_MATCH, "a match without it is open to all");
    Pack_AdditiveSetSwitch(nullptr, nullptr);
    Com_ContentManifest back = content(nullptr);
    Test_Check(Com_ContentCompare(&whole, &back, &answer) == COM_CONTENT_MATCH && back.pack_count == 3, "and it comes back whole");
    Com_ContentFree(&back);
    Com_ContentFree(&less);
    Com_ContentFree(&whole);
}

/** A file changes the part it belongs to, and a file that another layer hides changes nothing. */
static void editions(void)
{
    Com_ContentManifest header = content(nullptr);
    const Com_ContentPack *game = find(&header, COM_CONTENT_GAME, "ragewars");
    static const char *const hidden[][2] = {{"levels/0000/level.json", "[1]"}, {"textures/ui/a.png", "other"}};
    archive("games/ragewars/de.pk3", hidden, 2);
    expect_change(game, nullptr, false, false, "an edition below another one is hidden by it");
    static const char *const more[][2] = {{"textures/ui/b.png", "b"}};
    archive("games/ragewars/de.pk3", more, 1);
    expect_change(game, nullptr, false, true, "a new picture changes the cosmetic part");
    static const char *const level[][2] = {{"levels/0001/level.json", "{}"}};
    archive("games/ragewars/de.pk3", level, 1);
    expect_change(game, nullptr, true, false, "a new level changes the gameplay part");
    char path[1024];
    FORMAT(path, "%s/games/ragewars/de.pk3", root);
    Test_Check(remove(path) == 0, "the edition is removed");
    expect_change(game, nullptr, false, false, "the first files give the first digests");
    Com_ContentFree(&header);
}

/** Overrides stay with their owner while they change only the look, and a gameplay file in them is found. */
static void overrides(void)
{
    Com_ContentManifest server = content(nullptr);
    Com_ContentAnswer answer;
    put("overrides/ragewars/textures/ui/a.png", "mine");
    put("overrides/ragewars/data/cart/music.bin", "tune");
    put("overrides/ragewars/readme.md", "the game never reads this");
    Com_ContentManifest mine = content(nullptr);
    const Com_ContentPack *own = find(&mine, COM_CONTENT_OVERRIDES, "ragewars");
    Test_Check(own && !strcmp(own->gameplay, COM_CONTENT_NO_FILES), "a picture and the music of a pack are no gameplay files");
    Test_Check(Com_ContentCompare(&server, &mine, &answer) == COM_CONTENT_MATCH, "a picture of my own may stay");
    server.strict = true;
    Test_Check(Com_ContentCompare(&server, &mine, &answer) == COM_CONTENT_CONTENT_MISMATCH, "but not on a strict server");
    server.strict = false;
    Com_ContentFree(&mine);
    put("overrides/ragewars/levels/0000/nav.bin", "walls");
    mine = content(nullptr);
    Test_Check(Com_ContentCompare(&server, &mine, &answer) == COM_CONTENT_CONTENT_MISMATCH &&
                   answer.kind == COM_CONTENT_OVERRIDES,
               "a level file of my own is refused");
    Com_ContentFree(&mine);
    Com_ContentFree(&server);
}

/** A mod counts with its archives and its loose files as one, and mod.json is no part of it. */
static void mod(void)
{
    static const char *const files[][2] = {{"levels/0000/level.json", "[2]"}, {"textures/ui/a.png", "mod"}};
    archive("mods/arcade/a.pk3", files, 2);
    put("mods/looks/textures/ui/a.png", "look");
    Com_ContentManifest looks = content("looks");
    Test_Check(Pack_GameplayMod() == nullptr, "a mod of pictures changes no rules");
    Com_ContentFree(&looks);
    looks = content(nullptr);
    Test_Check(Pack_GameplayMod() == nullptr, "no mod changes no rules, with overrides or without");
    Com_ContentFree(&looks);
    Com_ContentManifest header = content("arcade");
    Test_Check(Pack_GameplayMod() && !strcmp(Pack_GameplayMod(), "arcade"), "a mod with a level changes the rules");
    const Com_ContentPack *arcade = find(&header, COM_CONTENT_MOD, "arcade");
    Test_Check(arcade && !strcmp(header.fs_game, "arcade"), "the active mod is named");
    put("mods/arcade/mod.json", "{\"version\":\"1.1\"}");
    put("mods/arcade/levels/0000/level.json", "[2]");
    expect_change(arcade, "arcade", false, false, "a loose copy of the same file changes nothing");
    put("mods/arcade/levels/0000/level.json", "[3]");
    expect_change(arcade, "arcade", true, false, "a loose file wins over the archive");
    Com_ContentFree(&header);
}

/**
 * Runs the checks in a folder of their own.
 * @return 0 when every check passed.
 */
int main(void)
{
    cosmetic_paths();
    Com_ContentManifest none;
    char why[64] = "";
    Test_Check(Pack_ContentManifest(&none, why, sizeof why) == MOTECH_ERR_NOT_FOUND && strstr(why, "no packs") &&
                   !none.packs,
               "nothing is mounted");
    const char *temporary = getenv("TMPDIR");
    FORMAT(root, "%s/pack_manifest_XXXXXX", temporary ? temporary : "/tmp");
    Test_Check(mkdtemp(root) != nullptr, "work folder");
    static const char *const base[][2] = {
        {"pack.json", "{}"}, {"levels/0000/level.json", "{}"}, {"textures/ui/a.png", "a"}, {"data/audio/cues.json", "{}"}};
    archive("games/ragewars/us.pk3", base, 4);
    additive("packs", "cart", "rompack");
    additive("packs", "yard", "modpak");
    additive("downloads", "sent", "modpak");
    additive("mods", "lost", "modpak");
    vfs = motech_vfs_create();
    Test_Check(vfs != nullptr, "vfs");
    whole_header();
    turned_off_pack();
    editions();
    overrides();
    mod();
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, root) == MOTECH_OK, "clean");
    return 0;
}
