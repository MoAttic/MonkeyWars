/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A real ROM import makes the light of all 36 levels, the reader of the game takes each, and a light of the player's own wins over it.
 * usage: test_light_import WORK_DIR [ROM]. RAGE_TEST_ROM names the ROM when the argument is empty. Without one the test skips. */
#define _XOPEN_SOURCE 700
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_text.h"
#include "assets/pack_light.h"
#include "motech/pack_archive.h"
#include "assets/pack_plugin.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_light.h"
#include "packaging/native/inst_step.h"
#include "qcommon/com_sha256.h"

enum { SKIPPED = 77, LEVELS = 36, FILE_LIMIT = 256 << 20 };

static const MoTechLightStyle k_plain = {{1, 1, 1}, {1, 1, 1}, {1, 1, 1}, {1, 1, 1}, 1.0f, 1.0f};

/** Notes the progress, which never runs backwards. */
static void tell(float fraction, const char *stage, void *ctx)
{
    float *last = ctx;
    InstStep step;
    Test_Check(stage && inst_step_parse(stage, &step), "the extraction screen reads every step back");
    Test_Check(fraction >= *last && fraction <= 1.0f, "the progress of the import only grows");
    *last = fraction;
}

static void digest_of(const char *path, char digest[static 65])
{
    FILE *file = fopen(path, "rb");
    Test_Check(file != nullptr, "the light pack stands beside the pack of the game");
    static uint8_t part[1 << 16];
    ComSHA256 state;
    Com_SHA256Begin(&state);
    for (size_t read; (read = fread(part, 1, sizeof part, file)) > 0;) Com_SHA256Update(&state, part, read);
    Com_SHA256End(&state, digest);
    Test_Close(file);
}

/** Loads the light of a level as the game does. */
static int load(const char *user, uint32_t level, Pack_BakedLight *out, char *why, size_t capacity)
{
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs && Pack_MountGame(vfs, user, inst_game.game_id, nullptr) == MOTECH_OK, "the packs are mounted");
    const int status = Pack_BakedLightLoad(vfs, level, &k_plain, out, why, capacity);
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
    return status;
}

/** Puts a document with another ceiling where the overrides of the player stand. */
static void override_ceiling(const char *user, const char *light)
{
    char why[256] = "", path[INST_PATH];
    void *bytes = nullptr;
    size_t size = 0;
    MoTechArchive *pack = nullptr;
    Test_Check(motech_archive_open_file(light, true, &pack) == MOTECH_OK, light);
    Test_Check(pack && motech_archive_read_unchecked(pack, "levels/ragewars-light/0000/baked-light.json", FILE_LIMIT, &bytes, &size) == MOTECH_OK, why);
    motech_archive_close(pack);
    char *at = strstr(bytes, "\"ceiling\":0.9");
    Test_Check(at != nullptr, "the document states the ceiling");
    at[strlen("\"ceiling\":0.")] = '5';
    Test_Text(path, sizeof path, "%s/overrides/%s", user, inst_game.game_id);
    Test_Check(motech_fs_write_file(motech_fs_host(), path, "levels/ragewars-light/0000/baked-light.json", bytes, size) == MOTECH_OK,
               "the override is written");
    free(bytes);
}

int main(int argc, char **argv)
{
    const char *path = argc > 2 && argv[2][0] ? argv[2] : getenv("RAGE_TEST_ROM");
    if (argc < 2 || !path || !path[0]) {
        puts("light import: no ROM given, skipped");
        return SKIPPED;
    }
    char user[INST_PATH], light[INST_PATH], pack[INST_PATH], first[65], again[65], err[512] = "";
    Test_Text(user, sizeof user, "%s/user", argv[1]);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, user) == MOTECH_OK, "the work folder is empty");
    Test_Check((!mkdir(argv[1], 0777) || errno == EEXIST) && !inst_user_prepare(user), "the user folder is made");
    Test_Check(!inst_assets_light(&inst_game, user, nullptr, nullptr, err, sizeof err), "without a pack there is nothing to light");

    InstRom rom;
    Test_Check(inst_rom_load(&rom, &inst_game, path) == INST_ROM_SUPPORTED, "a supported ROM");
    const char *edition = rom.dump->id;
    float last = 0.0f;
    Test_Check(!inst_assets_extract_pk3(&inst_game, user, &rom, nullptr, tell, &last, pack, sizeof pack, err, sizeof err), err);
    Test_Check(last == 1.0f, "the import ends whole");
    inst_rom_free(&rom);
    Test_Text(light, sizeof light, "%s/games/%s/ragewars-light.pk3", user, inst_game.game_id);
    Test_Check(access(light, F_OK) != 0, "the extraction leaves the light to a step of its own");
    Test_Check(!inst_assets_light(&inst_game, user, nullptr, nullptr, err, sizeof err), err);
    Test_Check(inst_light_current(light, edition) && !inst_light_current(light, "another"), "the light names its edition");
    digest_of(light, first);

    for (uint32_t level = 0; level < LEVELS; ++level) {
        Pack_BakedLight baked;
        const int status = load(user, level, &baked, err, sizeof err);
        if (status != MOTECH_OK) (void)fprintf(stderr, "level %u: %s\n", (unsigned)level, err);
        Test_Check(status == MOTECH_OK && baked.piece_count && baked.light_scale > 0.0f && baked.air.probes, "the game takes the light of a level");
        Pack_BakedLightFree(&baked);
    }

    struct stat before, after;
    Test_Check(!stat(light, &before) && !inst_assets_light(&inst_game, user, nullptr, nullptr, err, sizeof err) && !stat(light, &after) &&
                   before.st_ino == after.st_ino,
               "a current light pack is left alone");
    Test_Remove(light);
    InstAssets assets;
    Test_Check(inst_assets_check(&assets, &inst_game, user, nullptr) == INST_ASSETS_OK, "a pack without its light still plays");
    Test_Check(!inst_assets_light(&inst_game, user, nullptr, nullptr, err, sizeof err), err);
    digest_of(light, again);
    Test_Check(!strcmp(first, again), "an installed pack gets the same light without its ROM");

    override_ceiling(user, light);
    Pack_BakedLight baked;
    Test_Check(load(user, 0, &baked, err, sizeof err) == MOTECH_OK && fabsf(baked.ceiling - 0.5f) < 1e-6f, "the light of the player's own wins");
    Pack_BakedLightFree(&baked);

    Test_Remove(pack);
    Test_Check(inst_assets_check(&assets, &inst_game, user, nullptr) == INST_ASSETS_MISSING, "a light pack alone is no game pack");
    printf("light import: %s, %lld bytes of light, sha256 %s\n", edition, (long long)before.st_size, first);
    return 0;
}
