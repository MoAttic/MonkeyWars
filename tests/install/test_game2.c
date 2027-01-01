/* SPDX-License-Identifier: GPL-3.0-or-later */
/* "BT = manifest only": the installer built from a second, fake game's manifest (game2/manifest.json.in) and
 * nothing else identifies, extracts and verifies that game's dump and refuses the first game's. */
#include "../test_check.h"
#include "../test_text.h"
#include "motech/pack_archive.h"
#include "packaging/native/inst.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static char user[INST_PATH];

static InstRomClass load(const char *fixtures, const char *kind, InstRom *rom) {
    char path[INST_PATH];
    Test_Text(path, sizeof path, "%s/%s.z64", fixtures, kind);
    return inst_rom_load(rom, &inst_game, path);
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "usage: test_game2 FIXTURES WORK");
    Test_Check(!strcmp(inst_game.game, "fakegame") && !strcmp(inst_game.package, "fake-ports") &&
                   !strcmp(inst_game.user_dir, "fake-ports") && inst_game.dump_count == 2,
               "the facts are the second manifest's");
    InstRom rom;
    Test_Check(load(argv[1], "game2", &rom) == INST_ROM_SUPPORTED && !strcmp(rom.dump->id, "fg-us"), "its dump");
    inst_rom_free(&rom);
    Test_Check(load(argv[1], "zip", &rom) == INST_ROM_OTHER_GAME && strstr(rom.message, "Fake Game Two"),
               "the first game's zipped ROM is another game's, message in this game's words");
    inst_rom_free(&rom);
    Test_Check(load(argv[1], "good", &rom) == INST_ROM_OTHER_GAME, "the first game's ROM is another game's");
    inst_rom_free(&rom);
    Test_Text(user, sizeof user, "%s/user", argv[2]);
    Test_Check(!inst_user_prepare(user), "user tree");
    Test_Check(load(argv[1], "game2", &rom) == INST_ROM_SUPPORTED, "reload");
    char err[512] = "";
    Test_Check(!inst_assets_extract_pk3(&inst_game, user, &rom, NULL, NULL, NULL, NULL, 0, err, sizeof err), err);
    InstAssets a;
    Test_Check(inst_assets_check(&a, &inst_game, user, NULL) == INST_ASSETS_OK && !strcmp(a.dump->id, "fg-us") &&
                   strstr(a.cart, "/games/fakegame/fg-us.pk3"),
               "extracted and verified as atomic pk3");
    MoTechArchive *pk3 = nullptr;
    Test_Check(motech_archive_open_file(a.cart, true, &pk3) == MOTECH_OK, a.cart);
    Test_Check(!motech_archive_holds(pk3, "rom.z64"), "zero rom.z64 retained inside pk3");
    void *json = NULL;
    size_t json_len = 0;
    Test_Check(motech_archive_read_unchecked(pk3, "pack.json", (size_t)1024 * 1024, &json, &json_len) == MOTECH_OK && json != NULL &&
                   json_len > 0,
               "pack.json in pk3");
    Test_Check(strstr((const char *)json, "\"game\": \"fakegame\"") && strstr((const char *)json, "\"id\": \"fg-us\""),
               "pack.json names the second game");
    free(json);
    motech_archive_close(pk3);
    inst_rom_free(&rom);
    puts("second game: ok");
    return 0;
}
