/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Portable mode and the first launch extraction (packaging/native/inst_portable.h) over a generated program folder.
 * usage: test_portable WORK_DIR */
#include "../test_check.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_portable.h"
#include "qcommon/com_format.h"
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[INST_PATH];

static const char *path(const char *dir, const char *name) {
    static char buf[8][INST_PATH];
    static int slot;
    char *out = buf[slot++ % 8];
    Test_Check(snprintf(out, INST_PATH, "%s/%s", dir, name) < INST_PATH, "test path fits");
    return out;
}

static void spit(const char *file) {
    FILE *f = fopen(file, "wb");
    Test_Check(f != NULL && fputs("x", f) >= 0 && !fclose(f), "fixture written");
}

static const char *fresh(const char *name) {
    const char *dir = path(root, name);
    Test_Check(!mkdir(dir, 0755), "program folder created");
    return dir;
}

static int remove_entry(const char *entry, const struct stat *st, int flag, struct FTW *ftw) {
    (void)st, (void)flag, (void)ftw;
    return remove(entry);
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_portable WORK_DIR");
    Test_Check(snprintf(root, sizeof root, "%s", argv[1]) < (int)sizeof root, "work dir fits");
    /* Every program folder below is made new, so what an earlier run left goes first. */
    Test_Check(access(root, F_OK) != 0 || nftw(root, remove_entry, 16, FTW_DEPTH | FTW_PHYS) == 0, "empty the work directory");
    Test_Check(!mkdir(root, 0755), "work directory");
    char rom[INST_PATH];
    char user[INST_PATH];

    /* Portable mode: the flag, or the marker beside the executable. */
    const char *prog = fresh("portable");
    Test_Check(!inst_portable_requested(prog, false), "a plain program folder is a standard install");
    Test_Check(inst_portable_requested(prog, true), "--portable asks for portable mode");
    Test_Check(!inst_portable_requested(NULL, false) && !inst_portable_requested("", false), "no folder, no marker");
    spit(path(prog, INST_PORTABLE_MARKER));
    Test_Check(inst_portable_requested(prog, false), "portable.txt asks for portable mode");
    char trailing[INST_PATH];
    Com_Text(trailing, sizeof trailing, "%s/", prog);
    Test_Check(inst_portable_requested(trailing, false), "a folder with a trailing slash finds the marker");

    /* Its user folder is <program>/user, where settings, saves, logs and the extracted packs go. */
    Test_Check(!inst_portable_user_dir(trailing, user, sizeof user) && !strcmp(user, path(prog, "user")),
               "portable data lives beside the executable");
    Test_Check(inst_portable_user_dir(prog, user, 8) == -1 && inst_portable_user_dir("", user, sizeof user) == -1,
               "a folder that does not fit or is empty is refused");
    const char *plain = fresh("marker_dir");
    (void)mkdir(path(plain, INST_PORTABLE_MARKER), 0755);
    Test_Check(!inst_portable_requested(plain, false), "a folder named portable.txt is no marker");

    /* Archive install: the first launch takes the ROM beside the program, once. */
    const char *empty = fresh("empty");
    Test_Check(!inst_portable_auto_rom(empty, false, rom, sizeof rom), "no ROM beside the program, nothing to extract");
    spit(path(empty, "readme.txt"));
    spit(path(empty, "monkeywars.z64.bak"));
    (void)mkdir(path(empty, "folder.z64"), 0755);
    Test_Check(!inst_portable_auto_rom(empty, false, rom, sizeof rom), "other files and a folder named like a ROM are skipped");

    const char *archive = fresh("archive");
    spit(path(archive, "monkey.v64"));
    spit(path(archive, "Monkey.Z64"));
    spit(path(archive, "other.n64"));
    Test_Check(inst_portable_auto_rom(archive, false, rom, sizeof rom) && !strcmp(rom, path(archive, "Monkey.Z64")),
               "the first ROM by name is taken, in any letter case");
    Test_Check(!inst_portable_auto_rom(archive, true, rom, sizeof rom), "extracted data means the first launch is over");
    Test_Check(!inst_portable_auto_rom(archive, false, rom, 8), "a path that does not fit is refused");
    Test_Check(!inst_portable_auto_rom(NULL, false, rom, sizeof rom) && !inst_portable_auto_rom(archive, false, NULL, 10) &&
                   !inst_portable_auto_rom("/nonexistent/program/folder", false, rom, sizeof rom),
               "no folder, no buffer or a missing folder is no ROM");
    Com_Text(trailing, sizeof trailing, "%s/", archive);
    Test_Check(inst_portable_auto_rom(trailing, false, rom, sizeof rom) && !strcmp(rom, path(archive, "Monkey.Z64")),
               "a trailing slash gives the same path");
    return 0;
}
