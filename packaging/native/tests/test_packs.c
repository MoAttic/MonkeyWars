/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The audit of the installed packs (inst_packs.h): what the start does with a whole, a lost and a broken pack, with and
 * without its ROM, what the files of a player stand in for, and that no ROM is ever written. usage: test_packs WORK_DIR
 *
 * Every pack is written by the test. CMake wraps moa_mods_identify, so a text file can stand for the cartridge of a mod.
 */
#define _XOPEN_SOURCE 700
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "motech/fs.h"
#include "motech/status.h"
#include "pack_made.h"
#include "packaging/native/inst_inbox.h"
#include "packaging/native/inst_packs.h"
#include "packaging/native/inst_record.h"

static const char *const k_levels[] = {"levels/0007/level.json", "textures/world/0007.png"};
enum { LEVELS = sizeof k_levels / sizeof k_levels[0] };

static char user[INST_PATH];
static InstPacks packs;
static InstPackImporter importer;
static MoTechPackResult results[INST_PACKS_COUNT];
static int extractions;
static bool extraction_fails;

MoaModsStatus stub_moa_mods_identify(const char *path, MoaModsRom *out) __asm__("__wrap_moa_mods_identify");

/* ---- files ---- */

static const char *under(const char *rel)
{
    static char path[4][INST_PATH];
    static unsigned next;
    char *out = path[next++ % 4u];
    Test_Text(out, INST_PATH, "%s/%s", user, rel);
    return out;
}

static void folder(const char *rel)
{
    char path[INST_PATH];
    Test_Text(path, sizeof path, "%s", under(rel));
    for (char *c = path + strlen(user) + 1u; *c; ++c) {
        if (*c != '/') continue;
        *c = '\0';
        (void)mkdir(path, 0755);
        *c = '/';
    }
    (void)mkdir(path, 0755);
    Test_Check(access(path, F_OK) == 0, "a folder is made");
}

static void put(const char *rel, const char *text)
{
    FILE *file = fopen(under(rel), "wb");
    Test_Check(file && fputs(text, file) >= 0, rel);
    Test_Close(file);
}

static bool holds(const char *rel, const char *text)
{
    char got[128] = "";
    FILE *file = fopen(under(rel), "rb");
    if (!file) return false;
    got[fread(got, 1, sizeof got - 1u, file)] = '\0';
    Test_Close(file);
    return strcmp(got, text) == 0;
}

/* ---- the game of the test ---- */

static const char ROM[] = "the ROM of us-rev1", MOD_ROM[] = "the cartridge of turok1";

MoaModsStatus stub_moa_mods_identify(const char *path, MoaModsRom *out)
{
    char got[64] = "";
    FILE *file = fopen(path, "rb");
    if (file) {
        got[fread(got, 1, sizeof got - 1u, file)] = '\0';
        Test_Close(file);
    }
    if (strcmp(got, MOD_ROM) != 0) return MOA_MODS_UNKNOWN;
    *out = (MoaModsRom){.id = "turok1", .title = "Turok", .serial = "NUS-NTUP-EUR"};
    return MOA_MODS_OK;
}

static bool identify(const char *path, void **media, char *edition, size_t edition_cap, char *label, size_t label_cap, char *err,
                     size_t err_cap, void *ctx)
{
    (void)ctx, (void)media;
    char got[64] = "";
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, "a file of the inbox is read");
    got[fread(got, 1, sizeof got - 1u, file)] = '\0';
    Test_Close(file);
    Test_Text(edition, edition_cap, "us-rev1");
    Test_Text(label, label_cap, "USA");
    Test_Text(err, err_cap, "no ROM of the game");
    return strcmp(got, ROM) == 0;
}

static int extract(const void *media, const char *folder_of, InstImportProgressFn progress, void *progress_ctx, char *out,
                   size_t out_cap, char *err, size_t err_cap, void *ctx)
{
    (void)media, (void)progress, (void)progress_ctx, (void)ctx;
    Test_Text(err, err_cap, "the disk is full");
    if (extraction_fails) return -1;
    pack_made(folder_of, "us-rev1", PACK_US_REV1, nullptr, k_levels, LEVELS);
    inst_edition_renew(&inst_game, folder_of, "us-rev1");
    pack_made_path(out, folder_of, "us-rev1");
    Test_Check(strlen(out) < out_cap, "the path of the pack fits");
    return 0;
}

/** Writes the pack of a mod whose manifest lists two files. It leaves out the ones that are not asked for. */
static void put_mod(bool manifest, bool model)
{
    static const char listed[] = "{\"files\":{\"models/turok1/a.glb\":{},\"textures/turok1/a.png\":{}}}";
    char err[256] = "";
    folder("packs/turok1");
    InstZipWriter *writer = inst_zip_writer_create(under("packs/turok1/turok1.rompack"), err, sizeof err);
    Test_Check(writer && !inst_zip_writer_add(writer, "textures/turok1/a.png", "x", 1), err);
    if (manifest)
        Test_Check(!inst_zip_writer_add(writer, "data/turok1/extract-manifest.json", listed, strlen(listed)), "the manifest");
    if (model) Test_Check(!inst_zip_writer_add(writer, "models/turok1/a.glb", "x", 1), "the model");
    Test_Check(!inst_zip_writer_finish(writer, err, sizeof err), err);
}

static int make_again(void *ctx, size_t pack, const MoaModsRom *rom)
{
    (void)ctx;
    ++extractions;
    if (pack != INST_PACK_RAGE_WARS) {
        Test_Check(rom && !strcmp(rom->id, "turok1") && strstr(rom->path, "/roms/turok.z64"), "the cartridge of the mod");
        put_mod(true, true);
        return MOTECH_OK;
    }
    Test_Check(!rom, "the inbox finds the ROMs of the game");
    static InstInboxResult result;
    return inst_inbox_process(user, nullptr, &importer, 1, nullptr, nullptr, &result) == 0 ? MOTECH_OK : MOTECH_ERR_IO;
}

static void new_user(const char *work, const char *name)
{
    Test_Text(user, sizeof user, "%s/%s", work, name);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK, "the user folder is empty");
    Test_Check(!inst_user_prepare_game(user, inst_game.game_id), "the user folder is made");
    extractions = 0;
    extraction_fails = false;
}

/** One start: a look at every pack and a repair of those that can be made again. */
static MoTechPackVerdict start(const char *mod)
{
    packs = (InstPacks){.game = &inst_game, .importer = &importer, .user = user, .mod = mod, .extract = make_again};
    Test_Check(inst_packs_look(&packs, results) == MOTECH_OK, "the packs are looked at");
    for (size_t i = 0; i < INST_PACKS_COUNT; ++i)
        if (inst_packs_repairable(&packs, i, &results[i]))
            Test_Check(inst_packs_repair(&packs, i, &results[i]) == MOTECH_OK, "a pack is audited again");
    return inst_packs_verdict(&packs, results);
}

static const MoTechPackResult *rage(void)
{
    return &results[INST_PACK_RAGE_WARS];
}

/* ---- Rage Wars ---- */

static void first_start_is_no_lost_pack(const char *work)
{
    char pack[INST_PATH];
    new_user(work, "first");
    Test_Check(start("") == MOTECH_PACK_FIRST_START && rage()->state == MOTECH_PACK_NEW, "a player who never had it is asked");
    Test_Check(!inst_edition_recorded(&inst_game, user), "and nothing is recorded");

    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, k_levels, LEVELS);
    Test_Check(start("") == MOTECH_PACK_BOOT && extractions == 0, "a whole pack boots with no ROM");
    const InstDump *recorded = inst_edition_recorded(&inst_game, user);
    Test_Check(recorded && !strcmp(recorded->id, "us-rev1"), "the config records it");
    Test_Check(start("") == MOTECH_PACK_BOOT && extractions == 0, "and the next start does too");

    pack_made_path(pack, user, "us-rev1");
    Test_Remove(pack);
    Test_Check(start("") == MOTECH_PACK_EXIT && rage()->whole && rage()->status == MOTECH_ERR_NOT_FOUND,
               "a pack that the player had is lost");
    Test_Check(!strcmp(inst_packs_edition(&packs, rage())->id, "us-rev1"), "the record names its edition");
}

static void lost_file(const char *work)
{
    new_user(work, "lost");
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, k_levels, LEVELS);
    Test_Check(start("") == MOTECH_PACK_BOOT, "a whole pack");
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, k_levels + 1, LEVELS - 1);
    Test_Check(start("") == MOTECH_PACK_EXIT && rage()->missing == 1 && rage()->corrupt == 0, "one file is gone");
    Test_Check(!strcmp(rage()->items[0], "us-rev1.pk3/levels/0007/level.json") && !rage()->rom_found, "the result names it");

    /* The ROM is read, the pack is whole again and nothing in roms/ is written. */
    put("roms/rage.z64", ROM);
    put("roms/other.z64", "no ROM at all");
    struct stat before, after;
    Test_Check(!stat(under("roms/rage.z64"), &before), "the ROM");
    extraction_fails = true;
    Test_Check(start("") == MOTECH_PACK_EXIT && rage()->reextracted && rage()->missing == 1, "a failed extraction repairs nothing");
    extraction_fails = false;
    Test_Check(start("") == MOTECH_PACK_BOOT && extractions == 2 && rage()->reextracted, "the ROM brings the file back");
    Test_Check(start("") == MOTECH_PACK_BOOT && extractions == 2, "and is not read again");
    Test_Check(!stat(under("roms/rage.z64"), &after) && before.st_ino == after.st_ino && before.st_mtime == after.st_mtime &&
                   holds("roms/rage.z64", ROM),
               "the ROM is the same file");
    Test_Check(holds("roms/other.z64", "no ROM at all") && access(under("roms/rejected"), F_OK) != 0, "a refused file stays too");
}

static void broken_pack(const char *work)
{
    new_user(work, "broken");
    put("games/ragewars/us-rev1.pk3", "this is no zip");
    Test_Check(start("") == MOTECH_PACK_EXIT && rage()->whole && rage()->status == MOTECH_ERR_FORMAT, "a pack that is no archive");
    put("roms/rage.z64", ROM);
    Test_Check(start("") == MOTECH_PACK_BOOT && extractions == 1 && holds("roms/rage.z64", ROM), "its ROM makes it again");

    /* A pack of before the records that lacks a file every pack holds. */
    new_user(work, "unrecorded");
    char path[INST_PATH], err[256] = "", bytes[1024];
    pack_made(user, "de", PACK_DE, PACK_US_REV1, nullptr, 0);
    pack_made_path(path, user, "de");
    Test_Check(start("") == MOTECH_PACK_BOOT, "a pack beside another lacks nothing of its own");
    const InstDump *dump = inst_dump_by_id(&inst_game, "us-rev1");
    InstManifest m = {.format = INST_FORMAT};
    Test_Text(m.game, sizeof m.game, "%s", inst_game.game_id);
    Test_Text(m.dump, sizeof m.dump, "%s", dump->id);
    Test_Text(m.dump_sha256, sizeof m.dump_sha256, "%s", dump->sha256);
    Test_Text(m.extracted, sizeof m.extracted, PACK_US_REV1 " now test");
    const size_t length = inst_manifest_format(&m, bytes, sizeof bytes);
    pack_made_path(path, user, "us-rev1");
    InstZipWriter *writer = inst_zip_writer_create(path, err, sizeof err);
    Test_Check(writer && !inst_zip_writer_add(writer, INST_PACK_FILE, bytes, length) && !inst_zip_writer_finish(writer, err, sizeof err),
               "a pack of its index alone");
    size_t required = 0;
    (void)inst_assets_required(&required);
    Test_Check(start("") == MOTECH_PACK_EXIT && rage()->missing == required, "it lacks every file that the game asks for");
}

/** What a player puts over or into a pack is never a fault, and stands in for a lost file. */
static void files_of_the_player(const char *work)
{
    static const char *const more[] = {"levels/0007/level.json", "textures/world/0007.png", "textures/mine/new.png"};
    new_user(work, "overrides");
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, k_levels, LEVELS);
    folder("overrides/ragewars/textures/world");
    put("overrides/ragewars/textures/world/0007.png", "my own");
    Test_Check(start("") == MOTECH_PACK_BOOT && rage()->covered == 0, "an override over a whole pack");
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, more, 3);
    Test_Check(start("") == MOTECH_PACK_BOOT, "a file that was put into the pack");

    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, k_levels, 1);
    Test_Check(start("") == MOTECH_PACK_BOOT && rage()->covered == 1, "the override stands in for the lost file");
    Test_Remove(under("overrides/ragewars/textures/world/0007.png"));
    Test_Check(start("") == MOTECH_PACK_EXIT, "without it the file is lost");
    folder("mods/mine/textures/world");
    put("mods/mine/textures/world/0007.png", "of a mod");
    Test_Check(start("mine") == MOTECH_PACK_BOOT && start("") == MOTECH_PACK_EXIT, "the mod that is on does so, and no other");
    Test_Remove(under("mods/mine/textures/world/0007.png"));
    char err[256] = "";
    InstZipWriter *writer = inst_zip_writer_create(under("mods/mine/looks.pk3"), err, sizeof err);
    Test_Check(writer && !inst_zip_writer_add(writer, "textures/world/0007.png", "x", 1) && !inst_zip_writer_finish(writer, err, sizeof err),
               "an archive of a mod");
    Test_Check(start("mine") == MOTECH_PACK_BOOT && rage()->covered == 1, "an archive of the mod does too");

    /* The ROM brings the lost file back beside what the player has. */
    put("overrides/ragewars/textures/world/0007.png", "my own");
    put("roms/rage.z64", ROM);
    Test_Check(start("") == MOTECH_PACK_BOOT && extractions == 1 && rage()->covered == 0, "the pack is whole again");
    Test_Check(holds("overrides/ragewars/textures/world/0007.png", "my own") && access(under("mods/mine/looks.pk3"), F_OK) == 0,
               "the files of the player stay");
}

static void other_editions(const char *work)
{
    static const char *const german[] = {"data/text/de.json"};
    char path[INST_PATH];
    struct stat before, after;
    new_user(work, "editions");
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, k_levels, LEVELS);
    pack_made(user, "de", PACK_DE, PACK_US_REV1, german, 1);
    Test_Check(start("") == MOTECH_PACK_BOOT, "two editions");
    pack_made_path(path, user, "de");
    Test_Check(!stat(path, &before), "the pack of the other edition");
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, k_levels, 1);
    put("roms/rage.z64", ROM);
    Test_Check(start("") == MOTECH_PACK_BOOT && extractions == 1, "the first one is made again");
    Test_Check(!stat(path, &after) && before.st_ino == after.st_ino && before.st_size == after.st_size, "the other one is kept");

    pack_made(user, "de", PACK_DE, PACK_US_REV1, nullptr, 0);
    Test_Check(start("") == MOTECH_PACK_EXIT && !strcmp(rage()->items[0], "de.pk3/data/text/de.json"),
               "a file that the other edition added is asked for too");
    Test_Check(!strcmp(inst_packs_edition(&packs, rage())->id, "de"), "and names its edition");

    /* Another extraction, or one of an older version, has files of its own. */
    new_user(work, "older");
    pack_made(user, "us-rev1", "ragewars-us-rev1-recipe-1", nullptr, k_levels, LEVELS);
    Test_Check(start("") == MOTECH_PACK_BOOT, "a pack of an older version lacks nothing");
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, nullptr, 0);
    Test_Check(start("") == MOTECH_PACK_BOOT, "a pack of another extraction is recorded anew");
}

/* ---- the optional packs ---- */

/** A whole pack that the game refuses to mount fails as a whole with the reason of the loader, and says whether its ROM is
 * there. */
static void refused_pack(const char *work)
{
    MoTechPackResult *mod = &results[INST_PACK_TUROK1];
    char reason[96];
    new_user(work, "refused");
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, k_levels, LEVELS);
    put_mod(true, true);
    Test_Check(start("") == MOTECH_PACK_BOOT && mod->state == MOTECH_PACK_READY, "its files are all there");
    inst_packs_refuse(&packs, INST_PACK_TUROK1, "data/turok1/pack.json: is a.pack/2 and the game reads a.pack/1", mod, reason,
                      sizeof reason);
    Test_Check(mod->state == MOTECH_PACK_FAILED && mod->whole && !mod->missing && !mod->corrupt && !mod->rom_found,
               "the whole pack fails, with no invented file, and no ROM");
    Test_Check(!strcmp(reason, "is a.pack/2 and the game reads a.pack/1"), "with the words of the loader");
    Test_Check(inst_packs_verdict(&packs, results) == MOTECH_PACK_CONTINUE, "the game plays on");

    put("roms/turok.z64", MOD_ROM);
    packs = (InstPacks){.game = &inst_game, .importer = &importer, .user = user, .mod = "", .extract = make_again};
    inst_packs_refuse(&packs, INST_PACK_TUROK1, "caf\xc3\xa9: a loose file", mod, reason, sizeof reason);
    Test_Check(mod->rom_found && !strcmp(reason, "caf??: a loose file"), "its ROM is there, and a screen can print the reason");
}

static void optional_packs(const char *work)
{
    static const char *const titles[INST_PACKS_COUNT] = {[INST_PACK_RAGE_WARS] = "Turok Rage Wars",
                                                         [INST_PACK_TUROK1] = "Turok 1",
                                                         [INST_PACK_TUROK2] = "Turok 2",
                                                         [INST_PACK_TUROK3] = "Turok 3",
                                                         [INST_PACK_GTASA] = "San Andreas"};
    for (size_t i = 0; i < INST_PACKS_COUNT; ++i)
        Test_Check(!strcmp(inst_packs_entry(i)->title, titles[i]), titles[i]);
    Test_Check(!strcmp(importer.display_name, "Turok Rage Wars"), "the importer names the game alike");
    const MoTechPackResult *mod = &results[INST_PACK_TUROK1];
    for (size_t i = 0; i < INST_PACKS_COUNT; ++i)
        Test_Check((inst_packs_entry(i)->need == MOTECH_PACK_ESSENTIAL) == (i == INST_PACK_RAGE_WARS), "Rage Wars alone is essential");
    new_user(work, "optional");
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, k_levels, LEVELS);
    put("roms/turok.z64", MOD_ROM);
    Test_Check(start("") == MOTECH_PACK_BOOT && mod->state == MOTECH_PACK_ABSENT && extractions == 0, "a pack that is not installed");
    Test_Remove(under("roms/turok.z64"));
    put_mod(true, true);
    Test_Check(start("") == MOTECH_PACK_BOOT && mod->state == MOTECH_PACK_READY, "a whole one");

    put_mod(true, false);
    Test_Check(start("") == MOTECH_PACK_CONTINUE && mod->missing == 1 && !strcmp(mod->items[0], "models/turok1/a.glb"),
               "one that lost a file leaves a game that plays");
    put_mod(false, true);
    Test_Check(start("") == MOTECH_PACK_CONTINUE && !strcmp(mod->items[0], "data/turok1/extract-manifest.json"), "or its manifest");
    put("packs/turok1/turok1.rompack", "this is no zip");
    Test_Check(start("") == MOTECH_PACK_CONTINUE && mod->whole && mod->status == MOTECH_ERR_FORMAT, "or is no archive");

    folder("overrides/ragewars/models/turok1");
    put("overrides/ragewars/models/turok1/a.glb", "my own");
    put_mod(true, false);
    Test_Check(start("") == MOTECH_PACK_BOOT && mod->covered == 1, "a file of the player stands in");
    Test_Remove(under("overrides/ragewars/models/turok1/a.glb"));

    put("roms/junk.z64", "no cartridge");
    put("roms/turok.z64", MOD_ROM);
    Test_Check(start("") == MOTECH_PACK_BOOT && extractions == 1 && mod->reextracted, "its cartridge makes it again");
    Test_Check(holds("roms/turok.z64", MOD_ROM) && holds("roms/junk.z64", "no cartridge"), "the cartridge stays");

    /* Both at once: the essential one decides. */
    Test_Remove(under("roms/turok.z64"));
    put_mod(true, false);
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, nullptr, 0);
    Test_Check(start("") == MOTECH_PACK_EXIT && mod->state == MOTECH_PACK_FAILED, "a lost Rage Wars exits whatever else is lost");
}

int main(int argc, char **argv)
{
    Test_Check(argc == 2, "usage: test_packs WORK_DIR");
    Test_Check(mkdir(argv[1], 0755) == 0 || access(argv[1], W_OK) == 0, "the work folder");
    importer = inst_ragewars_importer(&inst_game);
    importer.identify = identify;
    importer.extract_pk3 = extract;
    importer.finish = nullptr;
    first_start_is_no_lost_pack(argv[1]);
    lost_file(argv[1]);
    broken_pack(argv[1]);
    files_of_the_player(argv[1]);
    other_editions(argv[1]);
    optional_packs(argv[1]);
    refused_pack(argv[1]);
    puts("packs: PASS");
    return 0;
}
