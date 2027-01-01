/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The packs of several editions beside each other: which ROM needs an extraction, which pack plays and what a pack
 * beside another holds. usage: test_multi_rom WORK_DIR [ROM_DIR]
 *
 * Without ROM_DIR the packs are written by the test. With it the five ROMs baserom.<edition>.z64 go through the inbox, and
 * the test skips when one is missing. Every pack the inbox writes is audited entry by entry, each edition as one case.
 */
#define _XOPEN_SOURCE 700
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_text.h"
#include "assets/pack_pk3.h"
#include "audit/blob_audit.h"
#include "audit/rom_matrix.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_import.h"
#include "packaging/native/inst_inbox.h"
#include "packaging/native/inst_light.h"
#include "packaging/native/inst_zip.h"

enum { SKIPPED = 77, EDITIONS = 5, FILE_LIMIT = 256 << 20 };

#define US_REV1 "ragewars-us-rev1-recipe-4"
#define US "ragewars-us-recipe-4"
#define EU "ragewars-eu-recipe-4"
#define DE "ragewars-de-recipe-4"

static const char *const k_editions[EDITIONS] = {"us-rev1", "us", "eu", "eu-x", "de"};

static void pack_path(char out[INST_PATH], const char *user, const char *edition)
{
    Test_Text(out, INST_PATH, "%s/games/%s/%s.pk3", user, inst_game.game_id, edition);
}

static void drop_pack(const char *user, const char *edition)
{
    char path[INST_PATH];
    pack_path(path, user, edition);
    Test_Remove(path);
}

static void new_user(char out[INST_PATH], const char *work, const char *name)
{
    Test_Text(out, INST_PATH, "%s/%s", work, name);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, out) == MOTECH_OK, "the user folder is empty");
    Test_Check(!inst_user_prepare_game(out, inst_game.game_id), "the user folder is made");
}

/* ---- packs written by the test ---- */

/** Installs a pack of an edition that holds pack.json and, when it is whole, every file a playing pack must hold. */
static void put_pack(const char *user, const char *edition, const char *version, const char *beside)
{
    static const char *const required[] = {
        "data/catalog.json", "data/audio/cues.json", "audio/music/0052.mid", "data/music/0052.json", "textures/ui/0000.png",
        "fonts/menu_font.png", "fonts/prompt_font.png", "fonts/hud_font.png", "data/ui/buttons/atlas.json", "data/ui/buttons/cap-metrics.json",
        "data/ui_menu_font.bin", "data/ui_prompt_font.bin", "data/ui_hud_font_widths.bin", "textures/ui/focus_bar.png",
        "textures/ui/cursor.png", "textures/ui/cursor_hover.png", "textures/ui/cursor_tekbow.png",
        "textures/ui/cursor_tekbow_hover.png", "textures/ui/logo.png", "textures/ui/rock.png", "textures/ui/rock_inset.png",
        "textures/ui/whoosh_00.png", "textures/world/index.txt", "levels/0000/level.json",
    };
    const InstDump *dump = inst_dump_by_id(&inst_game, edition);
    Test_Check(dump != nullptr, "the game knows the edition");
    InstManifest m = {.format = INST_FORMAT};
    Test_Text(m.game, sizeof m.game, "%s", inst_game.game_id);
    Test_Text(m.dump, sizeof m.dump, "%s", dump->id);
    Test_Text(m.dump_sha256, sizeof m.dump_sha256, "%s", dump->sha256);
    Test_Text(m.extracted, sizeof m.extracted, "%s 2026-12-28T00:00:00Z test", version);
    Test_Text(m.beside, sizeof m.beside, "%s", beside ? beside : "");
    char path[INST_PATH], text[1024], err[256] = "";
    pack_path(path, user, edition);
    const size_t length = inst_manifest_format(&m, text, sizeof text);
    InstZipWriter *writer = inst_zip_writer_create(path, err, sizeof err);
    Test_Check(length && writer && !inst_zip_writer_add(writer, INST_PACK_FILE, text, length), "a pack is started");
    for (size_t i = 0; !beside && i < sizeof required / sizeof required[0]; ++i)
        Test_Check(!inst_zip_writer_add(writer, required[i], "x", 1), required[i]);
    Test_Check(!inst_zip_writer_finish(writer, err, sizeof err), err);
}

static bool kept(const char *user, const char *edition)
{
    return inst_assets_pack_kept(&inst_game, user, edition);
}

static void later_revision_supersedes(const char *work)
{
    char user[INST_PATH];
    new_user(user, work, "supersede");
    Test_Check(!kept(user, "us") && !kept(user, "us-rev1"), "with no pack both revisions are extracted");
    put_pack(user, "us-rev1", US_REV1, nullptr);
    Test_Check(kept(user, "us-rev1") && kept(user, "us"), "the later revision leaves the first one nothing to add");
    Test_Check(!kept(user, "eu") && !kept(user, "de"), "another edition still adds its own files");
    put_pack(user, "us", "ragewars-us-recipe-1", nullptr);
    Test_Check(!kept(user, "us"), "a stale pack of the first one is mounted and so is made again");
    drop_pack(user, "us");
    drop_pack(user, "us-rev1");
    Test_Check(!kept(user, "us"), "without the later revision the first one is extracted");
    put_pack(user, "us", US, nullptr);
    Test_Check(kept(user, "us") && !kept(user, "us-rev1"), "the first revision never stands in for the later one");
}

static void pack_beside_needs_its_whole_one(const char *work)
{
    char user[INST_PATH], path[INST_PATH], err[512] = "";
    InstAssets assets;
    const InstDump *dump = nullptr;
    new_user(user, work, "beside");
    put_pack(user, "us-rev1", US_REV1, nullptr);
    put_pack(user, "de", DE, US_REV1);
    pack_path(path, user, "de");
    Test_Check(inst_assets_verify_pk3(&inst_game, path, &dump, err, sizeof err) == INST_ASSETS_BESIDE && dump &&
                   !strcmp(dump->id, "de"),
               "a pack beside another is sound and says so");
    Test_Check(kept(user, "de"), "it is kept beside the whole pack it names");
    Test_Check(inst_assets_check(&assets, &inst_game, user, nullptr) == INST_ASSETS_OK && !strcmp(assets.dump->id, "us-rev1"),
               "the game starts from the whole pack");

    drop_pack(user, "us-rev1");
    Test_Check(!kept(user, "de"), "without the whole pack its ROM is extracted again");
    Test_Check(inst_assets_check(&assets, &inst_game, user, nullptr) == INST_ASSETS_MISSING, "it never plays alone");
    put_pack(user, "eu", EU, nullptr);
    Test_Check(!kept(user, "de"), "another whole pack does not stand in for the one it names");
    put_pack(user, "us-rev1", "ragewars-us-rev1-recipe-1", nullptr);
    Test_Check(!kept(user, "de"), "a whole pack of an older version does not either");
    put_pack(user, "us-rev1", US_REV1, nullptr);
    put_pack(user, "de", DE, "ragewars-us-rev1-recipe-1");
    Test_Check(inst_assets_verify_pk3(&inst_game, path, &dump, err, sizeof err) == INST_ASSETS_OLDER && !kept(user, "de"),
               "a pack made beside an older version is made again");
    put_pack(user, "de", DE, nullptr);
    Test_Check(kept(user, "de"), "an installed whole pack of a lower edition stays as it is");
}

/* ---- the five ROMs ---- */

static bool rom_path(char out[INST_PATH], const char *roms, const char *edition)
{
    Test_Text(out, INST_PATH, "%s/baserom.%s.z64", roms, edition);
    return access(out, R_OK) == 0;
}

/** What the loading bar was told. */
typedef struct {
    float last;
    bool lighting;
    size_t lights; /* light bakes begun */
    size_t checksums, installed;
} Told;

static void tell(float fraction, const char *stage, void *ctx)
{
    Told *told = ctx;
    Test_Check(fraction >= told->last && fraction <= 1.0f, "the progress of the inbox only grows");
    told->last = fraction;
    const bool lighting = !strncmp(stage, "Building index  ", strlen("Building index  "));
    told->lights += lighting && !told->lighting;
    told->lighting = lighting;
    told->checksums += !strcmp(stage, "Checking checksums  (0 / 1)");
    told->installed += !strncmp(stage, "Checking ", strlen("Checking ")) && strstr(stage, ".pk3  (") != nullptr;
}

static void run_inbox(const char *user, size_t installed, size_t current, Told *told)
{
    static InstInboxResult result;
    const InstPackImporter importer = inst_ragewars_importer(&inst_game);
    *told = (Told){0};
    Test_Check(inst_inbox_process(user, nullptr, &importer, 1, tell, told, &result) == 0, result.error);
    printf("inbox: %zu installed, %zu current, %zu light bakes, %zu checksum passes\n", result.installed_count,
           result.current_count, told->lights, told->checksums);
    Test_Check(result.installed_count == installed && result.current_count == current && !result.rejected_count,
               "the inbox extracts the editions that add something and no other");
    Test_Check(told->installed == installed && told->checksums == installed, "each new pack is verified once");
    Test_Check(told->lights == (installed ? 1u : 0u), "the levels are lit once for the whole run");
    Test_Check(!inst_inbox_has_pending(user, nullptr, &importer, 1), "the next start has nothing to extract");
}

/** The packs of one user that a table of editions is judged over. */
typedef struct {
    const char *user, *whole;
} Packs;

/** Audits every entry of the pack of an edition: a path the importer knows, with bytes of the kind it names. */
static bool entries_fit(const char *edition, void *ctx)
{
    const Packs *packs = ctx;
    char path[INST_PATH], err[256] = "";
    pack_path(path, packs->user, edition);
    Pack_Pk3 *pk3 = Pack_Pk3Open(path, err, sizeof err);
    Test_Check(pk3 != nullptr, err);
    size_t faults = 0;
    for (size_t i = 0; i < Pack_Pk3Count(pk3); ++i) {
        const char *name = Pack_Pk3Name(pk3, i);
        void *data = nullptr;
        size_t size = 0;
        Test_Check(Pack_Pk3Read(pk3, name, FILE_LIMIT, &data, &size) == MOTECH_OK, name);
        const char *fault = blob_audit(name, data, size);
        if (inst_import_classify_path(name) == MOTECH_ASSET_UNKNOWN) fault = "a path the importer does not know";
        if (fault) {
            (void)fprintf(stderr, "%s.pk3: %s: %s\n", edition, name, fault);
            ++faults;
        }
        free(data);
    }
    printf("%s: %zu entries audited, %zu faults\n", edition, Pack_Pk3Count(pk3), faults);
    Pack_Pk3Close(pk3);
    return !faults;
}

/** Audits the pack of an edition and that pack.json names this edition. */
static bool pack_is_edition(const char *edition, void *ctx)
{
    const Packs *packs = ctx;
    char path[INST_PATH], err[512] = "";
    pack_path(path, packs->user, edition);
    const InstDump *dump = nullptr;
    const InstAssetsStatus state =inst_assets_verify_pk3(&inst_game, path, &dump, err, sizeof err);
    const bool sound = state == INST_ASSETS_OK || state == INST_ASSETS_BESIDE;
    if (!sound || !dump || strcmp(dump->id, edition) != 0) {
        (void)fprintf(stderr, "%s.pk3: not a sound pack of %s: %s\n", edition, edition, err);
        return false;
    }
    return entries_fit(edition, ctx);
}

static void audit_packs(const char *user, const char *const *editions, size_t count)
{
    Packs packs = {.user = user};
    Test_Check(rom_matrix_run(editions, count, pack_is_edition, &packs), "every pack holds what its edition names");
}

/** Checks that a pack beside another holds only files that the other one lacks or holds with other bytes. */
static bool check_beside(const char *edition, void *ctx)
{
    const Packs *packs = ctx;
    const char *user = packs->user, *whole = packs->whole;
    char path[INST_PATH], err[256] = "";
    pack_path(path, user, whole);
    Pack_Pk3 *full = Pack_Pk3Open(path, err, sizeof err);
    pack_path(path, user, edition);
    Pack_Pk3 *part = Pack_Pk3Open(path, err, sizeof err);
    Test_Check(full && part, err);
    size_t texts = 0, looks = 0;
    for (size_t i = 0; i < Pack_Pk3Count(part); ++i) {
        const char *name = Pack_Pk3Name(part, i);
        if (!strcmp(name, INST_PACK_FILE)) continue;
        void *mine = nullptr, *theirs = nullptr;
        size_t my_size = 0, their_size = 0;
        Test_Check(Pack_Pk3Read(part, name, FILE_LIMIT, &mine, &my_size) == MOTECH_OK, name);
        const bool held = Pack_Pk3Read(full, name, FILE_LIMIT, &theirs, &their_size) == MOTECH_OK;
        Test_Check(!held || my_size != their_size || memcmp(mine, theirs, my_size) != 0, name);
        Test_Check(strncmp(name, "levels/", 7) != 0 && strncmp(name, "audio/", 6) != 0, name);
        texts += !strncmp(name, "data/text/", 10);
        looks += !strncmp(name, "models/", 7) || !strncmp(name, "textures/", 9);
        free(mine);
        free(theirs);
    }
    struct stat st;
    Test_Check(!stat(path, &st), "the pack is measured");
    printf("%s beside %s: %zu files, %zu of text, %zu pictures and models, %lld bytes\n", edition, whole, Pack_Pk3Count(part),
           texts, looks, (long long)st.st_size);
    Test_Check(strcmp(edition, "de") != 0 || (texts && looks), "the German pack keeps its text and its own models and pictures");
    Test_Check(strcmp(edition, "eu-x") != 0 || Pack_Pk3Exists(part, "data/text/menu_fr.json"), "the other languages are kept");
    Pack_Pk3Close(full);
    Pack_Pk3Close(part);
    return true;
}

static void check_all_beside(const char *user, const char *whole, const char *const *editions, size_t count)
{
    Packs packs = {.user = user, .whole = whole};
    Test_Check(rom_matrix_run(editions, count, check_beside, &packs), "every pack beside another holds only its own");
}

typedef struct {
    const char *user, *roms;
} Inboxed;

static void link_rom(const char *user, const char *roms, const char *edition)
{
    char from[INST_PATH], to[INST_PATH];
    Test_Check(rom_path(from, roms, edition), "the ROM is there");
    Test_Text(to, sizeof to, "%s/roms/baserom.%s.z64", user, edition);
    Test_Check(!symlink(from, to), "a ROM is put into the inbox");
}

static bool put_rom(const char *edition, void *ctx)
{
    const Inboxed *in = ctx;
    link_rom(in->user, in->roms, edition);
    return true;
}

/** The one edition that a later revision leaves without a pack, extracted and audited by itself. */
static void superseded_alone(const char *work, const char *roms)
{
    static const char *const alone[] = {"us"};
    char user[INST_PATH];
    Told told;
    new_user(user, work, "alone");
    link_rom(user, roms, alone[0]);
    run_inbox(user, 1, 0, &told);
    audit_packs(user, alone, 1);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK, "the user folder is removed");
}

static int five_roms(const char *work, const char *roms)
{
    char user[INST_PATH], path[INST_PATH];
    for (size_t i = 0; i < EDITIONS; ++i) {
        if (rom_path(path, roms, k_editions[i])) continue;
        printf("multi rom: no %s, skipped\n", path);
        return SKIPPED;
    }
    Told told;
    new_user(user, work, "five");
    Inboxed inboxed = {.user = user, .roms = roms};
    Test_Check(rom_matrix_run(k_editions, EDITIONS, put_rom, &inboxed), "every ROM is in the inbox");
    run_inbox(user, 4, 1, &told); /* us adds nothing to us-rev1 */
    pack_path(path, user, "us");
    Test_Check(access(path, F_OK) != 0, "the superseded revision gets no pack");
    static const char *const first[] = {"us-rev1", "eu", "eu-x", "de"};
    audit_packs(user, first, sizeof first / sizeof first[0]);
    check_all_beside(user, "us-rev1", first + 1, sizeof first / sizeof first[0] - 1);
    run_inbox(user, 0, EDITIONS, &told);

    /* With both USA editions gone the best that is left becomes whole, and the others stand beside it. */
    static const char *const gone[] = {"us-rev1", "us"};
    drop_pack(user, "us-rev1");
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; ++i) {
        Test_Text(path, sizeof path, "%s/roms/baserom.%s.z64", user, gone[i]);
        Test_Remove(path);
    }
    run_inbox(user, 3, 0, &told);
    InstAssets assets;
    Test_Check(inst_assets_check(&assets, &inst_game, user, nullptr) == INST_ASSETS_OK && !strcmp(assets.dump->id, "eu"),
               "the next edition plays");
    static const char *const second[] = {"eu", "eu-x", "de"};
    audit_packs(user, second, sizeof second / sizeof second[0]);
    check_all_beside(user, "eu", second + 1, sizeof second / sizeof second[0] - 1);
    Test_Text(path, sizeof path, "%s/games/%s/ragewars-light.pk3", user, inst_game.game_id);
    Test_Check(inst_light_current(path, "eu"), "the levels are lit for the edition that plays");
    static const char *const light[] = {"ragewars-light"};
    Packs packs = {.user = user};
    Test_Check(rom_matrix_run(light, 1, entries_fit, &packs), "the light pack holds what its names say");
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK, "the user folder is removed");
    superseded_alone(work, roms);
    return 0;
}

int main(int argc, char **argv)
{
    Test_Check(argc == 2 || argc == 3, "usage: test_multi_rom WORK_DIR [ROM_DIR]");
    Test_Check(!mkdir(argv[1], 0777) || errno == EEXIST, "the work folder is there");
    if (argc == 3) return five_roms(argv[1], argv[2]);
    later_revision_supersedes(argv[1]);
    pack_beside_needs_its_whole_one(argv[1]);
    puts("multi rom: ok");
    return 0;
}
