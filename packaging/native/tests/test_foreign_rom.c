/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module ROMs of other games are refused by the exporter, never extracted as an edition of this one.
 * usage: test_foreign_rom ROM_DIR
 *
 * Every *.z64 file of ROM_DIR is one case. The test skips when ROM_DIR is empty.
 */
#define _XOPEN_SOURCE 700
#include <dirent.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_text.h"
#include "audit/rom_matrix.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_inbox.h"

enum { SKIPPED = 77, NAME_LIMIT = 256 };

static bool refused(const char *name, void *user)
{
    char path[INST_PATH], edition[64] = "", label[128] = "", err[512] = "";
    Test_Text(path, sizeof path, "%s/%s", (const char *)user, name);
    const MoTechPackImporter importer = inst_ragewars_importer(&inst_game);
    void *media = nullptr;
    const bool accepted = importer.identify(path, &media, edition, sizeof edition, label, sizeof label, err, sizeof err,
                                            importer.ctx);
    if (accepted) importer.release(media, importer.ctx);
    printf("%s: %s\n", name, accepted ? edition : err);
    InstRom rom;
    const InstRomClass kind = inst_rom_load(&rom, &inst_game, path);
    inst_rom_free(&rom);
    return !accepted && err[0] && kind == INST_ROM_OTHER_GAME;
}

static bool is_rom(const char *name)
{
    const char *ending = strrchr(name, '.');
    return ending && !strcmp(ending, ".z64");
}

int main(int argc, char **argv)
{
    Test_Check(argc == 2, "usage: test_foreign_rom ROM_DIR");
    if (!argv[1][0]) {
        puts("foreign rom: no folder, skipped");
        return SKIPPED;
    }
    static char names[ROM_MATRIX_LIMIT][NAME_LIMIT];
    const char *table[ROM_MATRIX_LIMIT];
    size_t count = 0;
    DIR *dir = opendir(argv[1]);
    Test_Check(dir != nullptr, "the ROM folder opens");
    for (const struct dirent *entry = readdir(dir); entry; entry = readdir(dir)) {
        if (!is_rom(entry->d_name)) continue;
        Test_Check(count < ROM_MATRIX_LIMIT, "the folder holds no more ROMs than a table");
        Test_Text(names[count], NAME_LIMIT, "%s", entry->d_name);
        table[count] = names[count];
        ++count;
    }
    Test_Check(!closedir(dir), "the ROM folder closes");
    Test_Check(rom_matrix_run(table, count, refused, argv[1]), "every ROM of another game is refused");
    printf("foreign rom: %zu refused\n", count);
    return 0;
}
