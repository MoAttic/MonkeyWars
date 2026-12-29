/* SPDX-License-Identifier: GPL-3.0-or-later */
/* inst_inbox.c: what the first launch refuses, keeps and consumes. usage: test_inbox WORK_DIR */
#include "../test_text.h"
#include "packaging/native/inst_inbox.h"
#include "support.h"

static uint8_t plain[ROM_BYTES], recipe[ROM_BYTES];
static InstDump dumps[2];
static const InstGame game = {.game = "monkeywars",
                              .game_id = "ragewars",
                              .title = "Synthetic Game",
                              .product = "MonkeyWars",
                              .version = "monkeywars 0.0.0 test",
                              .dumps = dumps,
                              .dump_count = 2};
static InstInboxResult result;

static int scan(const char *user, const MoTechPackImporter *importer) {
    memset(&result, 0xA5, sizeof result);
    return inst_inbox_process(user, NULL, importer, 1, NULL, NULL, &result);
}

static int refuse_pack(const char *pk3, char *id, size_t id_cap, char *err, size_t err_cap,
                       void *context) {
    (void)pk3, (void)id, (void)id_cap, (void)context;
    Test_Text(err, err_cap, "synthetic verification failure");
    return -1;
}

static void refused_arguments(const MoTechPackImporter *importer) {
    char err[512] = "", staged[INST_PATH] = "";
    CHECK(scan(NULL, importer) == -1 && result.io_error);
    CHECK(inst_inbox_process(work, NULL, NULL, 1, NULL, NULL, NULL) == -1);
    CHECK(inst_inbox_process(work, NULL, importer, 0, NULL, NULL, NULL) == -1);
    const char *file = path_of("%s/user_is_a_file", work);
    spill_text(file, "x");
    CHECK(scan(file, importer) == -1 && strstr(result.error, "cannot prepare user folder"));
    CHECK(!inst_inbox_has_pending(NULL, NULL, importer, 1) &&
          !inst_inbox_has_pending(file, NULL, importer, 1));

    CHECK(inst_inbox_stage_rom(NULL, file, staged, sizeof staged, err, sizeof err) == -1);
    CHECK(inst_inbox_stage_rom(work, "", staged, sizeof staged, err, sizeof err) == -1);
    CHECK(inst_inbox_stage_rom(file, file, staged, sizeof staged, err, sizeof err) == -1);
    const char *user = path_of("%s/stage", work);
    const char *roms = path_of("%s/roms", user);
    CHECK(inst_inbox_stage_rom(user, path_of("%s/absent.z64", work), staged, sizeof staged, err,
                               sizeof err) == -1);
    CHECK(strstr(err, "cannot open") != NULL && entries(roms) == 0);
    CHECK(inst_inbox_stage_rom(user, work, staged, sizeof staged, err, sizeof err) == -1);
    CHECK(strstr(err, "cannot stage ROM") != NULL && entries(roms) == 0);
    CHECK(!inst_inbox_has_pending(user, NULL, importer, 1));

    /* A file without a ROM extension is staged under one, the original stays, and a staged file is
     * not copied again. */
    CHECK(inst_inbox_stage_rom(user, file, staged, sizeof staged, err, sizeof err) == 0);
    CHECK(!strcmp(staged, path_of("%s/user_is_a_file.rom", roms)) && holds(staged, "x", 1) &&
          exists(file));
    char again[INST_PATH] = "";
    CHECK(inst_inbox_stage_rom(user, staged, again, sizeof again, err, sizeof err) == 0);
    CHECK(!strcmp(again, staged) && entries(roms) == 1 &&
          inst_inbox_has_pending(user, NULL, importer, 1));
}

static void controller_paks(void) {
    static uint8_t pak[32768 + 4160];
    char err[256] = "", saved[INST_PATH] = "";
    bool dex = true;
    CHECK(!inst_inbox_validate_cpak("", &dex, err, sizeof err) && !dex);
    CHECK(!inst_inbox_validate_cpak(work, &dex, err, sizeof err));
    const char *cut = path_of("%s/cut.mpk", work);
    spill(cut, pak, 32767);
    CHECK(!inst_inbox_validate_cpak(cut, &dex, err, sizeof err) && strstr(err, "not a 32 KiB"));
    const char *wrong = path_of("%s/wrong.dex", work);
    spill(wrong, pak, sizeof pak);
    CHECK(!inst_inbox_validate_cpak(wrong, &dex, err, sizeof err) &&
          strstr(err, "DexDrive Controller Pak header"));

    const char *user = path_of("%s/paks", work);
    CHECK(inst_inbox_import_cpak(user, cut, saved, sizeof saved, err, sizeof err) == -1 &&
          !exists(user));
    CHECK(inst_inbox_import_cpak(NULL, cut, saved, sizeof saved, err, sizeof err) == -1);
    static const uint8_t magic[] = {'1', '2', '3', '-', '4', '5', '6', '-', 'S', 'T', 'D'};
    memcpy(pak, magic, sizeof magic);
    const char *good = path_of("%s/slot.dex", work);
    spill(good, pak, sizeof pak);
    CHECK(inst_inbox_validate_cpak(good, &dex, err, sizeof err) && dex);
    CHECK(inst_inbox_import_cpak(user, good, saved, sizeof saved, err, sizeof err) == 0);
    CHECK(!strcmp(saved, path_of("%s/saves/slot.mpk", user)) && holds(saved, pak, sizeof pak));
    CHECK(inst_inbox_import_cpak(user, saved, saved, sizeof saved, err, sizeof err) == 0);
    CHECK(entries(path_of("%s/saves", user)) == 1);

    /* Another pak of the same name takes a name of its own, and the same pak again takes no second place. */
    static uint8_t other[sizeof pak];
    memcpy(other, pak, sizeof other);
    other[sizeof other - 1] = 0x5A;
    spill(good, other, sizeof other);
    for (int again = 0; again < 2; ++again) {
        CHECK(inst_inbox_import_cpak(user, good, saved, sizeof saved, err, sizeof err) == 0);
        CHECK(!strcmp(saved, path_of("%s/saves/slot-1.mpk", user)) && holds(saved, other, sizeof other));
        CHECK(holds(path_of("%s/saves/slot.mpk", user), pak, sizeof pak) && entries(path_of("%s/saves", user)) == 2);
    }

    /* A name that is taken by other bytes clashes, and replacing writes over that pak alone. */
    CHECK(inst_inbox_cpak_clashes(user, good) && !inst_inbox_cpak_clashes(user, path_of("%s/free.mpk", work)));
    CHECK(!inst_inbox_cpak_clashes(NULL, good) && !inst_inbox_cpak_clashes(user, path_of("%s/saves/slot.mpk", user)));
    CHECK(inst_inbox_replace_cpak(user, cut, saved, sizeof saved, err, sizeof err) == -1);
    CHECK(inst_inbox_replace_cpak("", good, saved, sizeof saved, err, sizeof err) == -1);
    CHECK(inst_inbox_replace_cpak(user, good, saved, sizeof saved, err, sizeof err) == 0);
    CHECK(!strcmp(saved, path_of("%s/saves/slot.mpk", user)) && holds(saved, other, sizeof other));
    CHECK(!inst_inbox_cpak_clashes(user, good) && entries(path_of("%s/saves", user)) == 2 && holds(good, other, sizeof other));
}

static void rejected_and_consumed(const MoTechPackImporter *importer) {
    const char *user = path_of("%s/inbox", work);
    const char *roms = path_of("%s/roms", user);
    CHECK(inst_user_prepare(user) == 0);
    CHECK(scan(user, importer) == 0 && result.candidates_found == 0 && !result.io_error);

    /* Refused files are moved aside whole, never deleted and never over an earlier one. */
    for (int round = 0; round < 2; ++round) {
        spill_text(path_of("%s/junk.z64", roms), round ? "second" : "first");
        CHECK(scan(user, importer) == 0 && result.rejected_count == 1 &&
              result.installed_count == 0);
    }
    CHECK(holds(path_of("%s/rejected/junk.z64", roms), "first", 5));
    CHECK(holds(path_of("%s/rejected/junk.z64.1", roms), "second", 6));
    spill(path_of("%s/cut.z64", roms), plain, sizeof plain / 2);
    CHECK(scan(user, importer) == 0 && result.rejected_count == 1);
    CHECK(strstr(result.rejected[0].reason, "truncated") != NULL);
    CHECK(scan(user, importer) == 0 && result.candidates_found == 0);

    /* An extraction that fails keeps the ROM for the next launch. */
    const char *kept = path_of("%s/recipe.z64", roms);
    spill(kept, recipe, sizeof recipe);
    CHECK(scan(user, importer) == -1 && result.io_error && result.error[0] != '\0');
    CHECK(holds(kept, recipe, sizeof recipe));
    CHECK(entries(path_of("%s/games/ragewars", user)) == 0);
    CHECK(remove(kept) == 0);

    const char *good = path_of("%s/plain.z64", roms);
    spill(good, plain, sizeof plain);
    MoTechPackImporter failing = *importer;
    failing.verify_pk3 = refuse_pack;
    CHECK(scan(user, &failing) == -1 && strstr(result.error, "synthetic verification failure"));
    CHECK(holds(good, plain, sizeof plain) && entries(path_of("%s/games/ragewars", user)) == 0);

    CHECK(scan(user, importer) == 0 && result.installed_count == 1 && !result.io_error);
    CHECK(!strcmp(result.installed[0].edition_id, "plain") && holds(good, plain, sizeof plain));
    CHECK(exists(path_of("%s/games/ragewars/plain.pk3", user)));
    CHECK(scan(user, importer) == 0 && result.current_count == 1 && result.installed_count == 0);
}

int main(int argc, char **argv) {
    work_open(argc, argv, "inbox");
    static RomHashes hashes[2];
    rom_fill(plain, sizeof plain, "NRWE", 1);
    rom_fill(recipe, sizeof recipe, "NRWE", 2);
    dumps[0] = rom_dump("plain", plain, sizeof plain, true, &hashes[0]);
    dumps[1] = rom_dump("us-rev1", recipe, sizeof recipe, true, &hashes[1]);
    const MoTechPackImporter importer = inst_ragewars_importer(&game);
    refused_arguments(&importer);
    controller_paks();
    rejected_and_consumed(&importer);
    work_close();
    return 0;
}
