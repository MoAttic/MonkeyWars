/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bundle check over a written program tree. The Host_Run linked here answers for readelf. */
#include "tool_test.h"
#include <errno.h>

#include <unistd.h>

#define main bundle_check_main
#include "bundle_check.c"
#undef main

#define NEEDED(name) " 0x0000000000000001 (NEEDED)             Shared library: [" name "]\n"
#define RUNPATH " 0x000000000000001d (RUNPATH)            Library runpath: [$ORIGIN/lib]\n"

static const char *dynamic_entries(const char *path) {
    if (strcmp(path, "monkeywars.bin") == 0)
        return NEEDED("libtest.so") NEEDED("libc.so.6") RUNPATH;
    if (strcmp(path, "badpath") == 0)
        return NEEDED("libtest.so") NEEDED("libc.so.6");
    if (strcmp(path, "lib/libtest.so") == 0)
        return NEEDED("libleaf.so");
    return NEEDED("libc.so.6");
}

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    Test_Check(strcmp(arguments[0], "readelf") == 0 && strcmp(arguments[1], "-dW") == 0,
               "readelf reads the dynamic entries");
    return fputs(dynamic_entries(arguments[3]), out) >= 0 && fflush(out) == 0;
}

static int check_tree(const char *tree, const char *exe) {
    char *argv[] = {(char *)"bundle_check", (char *)tree, (char *)"--exe", (char *)exe, nullptr};
    return bundle_check_main(exe != nullptr ? 4 : 2, argv);
}

/** A little-endian 64-bit ELF header of the given machine. */
static void elf(const char *path, unsigned char machine_number) {
    const unsigned char header[20] = {0x7f, 'E', 'L', 'F', 2, 1, [18] = machine_number};
    tool_test_write(path, header, sizeof header);
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    const char *tree = argv[1];
    tool_test_folder(tree);
    Test_Check(chdir(tree) == 0, "the work folder opens");
    tool_test_folder("lib");
    tool_test_folder("licenses");
    tool_test_folder("licenses/libtest");
    tool_test_folder("licenses/libleaf");
    tool_test_text("licenses/libtest/copyright", "");
    tool_test_text("licenses/libleaf/copyright", "");
    Test_Check(remove("lib/redundant.so") == 0 || errno == ENOENT, "the file is removed");
    elf("monkeywars.bin", 62);
    elf("badpath", 62);
    elf("lib/libtest.so", 62);
    elf("lib/libleaf.so", 62);
    Test_Check(check_tree(tree, nullptr) == 0, "a whole tree passes");
    Test_Check(check_tree(tree, "badpath") == 1, "a program without $ORIGIN/lib is refused");
    Test_Check(remove("lib/libleaf.so") == 0, "the leaf library goes");
    Test_Check(check_tree(tree, nullptr) == 1, "a missing library is refused");
    elf("lib/libleaf.so", 62);
    elf("lib/redundant.so", 62);
    Test_Check(check_tree(tree, nullptr) == 1, "a library nothing needs is refused");
    Test_Check(remove("lib/redundant.so") == 0, "the spare library goes");
    Test_Check(remove("licenses/libleaf/copyright") == 0, "the copyright goes");
    Test_Check(check_tree(tree, nullptr) == 1, "a library without its copyright is refused");
    tool_test_text("licenses/libleaf/copyright", "");
    elf("lib/libleaf.so", 0);
    Test_Check(check_tree(tree, nullptr) == 1, "a library of another machine is refused");
    return EXIT_SUCCESS;
}
