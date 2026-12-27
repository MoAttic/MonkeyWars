/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The release audit over written link maps, switch lists and build paths. The Host_Run linked here answers for nm. */
#include "tool_test.h"

#include <unistd.h>

#define main release_audit_main
#include "release_audit.c"
#undef main

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    if (strstr(arguments[0], "missing") != nullptr)
        return false;
    Test_Check(strcmp(arguments[1], "--format=posix") == 0 && strcmp(arguments[2], "--defined-only") == 0 &&
                   arguments[4] == nullptr,
               "nm lists the defined symbols of one file");
    return fputs("main T 0000000000001000 0000000000000010\nallowed t 0000000000001010\n", out) >= 0 &&
           fflush(out) == 0;
}

static int audit(const char *const *arguments) {
    char *argv[8] = {(char *)"release_audit"};
    int argc = 1;
    while (arguments[argc - 1] != nullptr) {
        argv[argc] = (char *)arguments[argc - 1];
        argc++;
    }
    return release_audit_main(argc, argv);
}

#define EXPECT(status, ...) \
    Test_Check(audit((const char *const[]){__VA_ARGS__, nullptr}) == (status), "audit " #__VA_ARGS__ " answers " #status)

#define HEADER "Discarded input sections\n 0x0 0x10 bad.o\nMemory Configuration\nLinker script and memory map\n"
#define GOOD_MAP HEADER " 0x10 0x20 lib.a(good.o)\n 0x10 allowed\nOUTPUT(game)\n"
#define BAD_MAP HEADER " 0x10 0x20 dir/lib.a(bad.o)\n 0x10 allowed\nOUTPUT(game)\n"
#define PE_IMPORT " 0x12 __imp__sdk_forbidden_provider@4\n"

/* lld link maps: ELF (VMA LMA) and COFF (Address) headers, eight columns of indent per level. */
#define ELF_HEADER "             VMA              LMA     Size Align Out     In      Symbol\n"
#define ELF_TEXT "          400000           400000      200     8 .text\n"
#define ELF_CLEAN                                                                             \
    ELF_HEADER ELF_TEXT                                                                       \
    "          400000           400000       10    16         /w/a/good.o:(.text)\n"         \
    "          400000           400000       10     1                 allowed\n"              \
    "          400010           400010        0     1         <internal>:(.comment)\n"        \
    "          400010           400010       20    16         /w/lib.a(good2.o):(.text.fn)\n" \
    "          400010           400010       20     1                 allowed_too\n"
#define ELF_ROW ELF_CLEAN "          400030           400030"
#define COFF_CLEAN                                                              \
    "  Address     Size Align Out     In      Symbol\n"                          \
    "00001000 00000100  4096 .text\n"                                           \
    "00001000 00000010    16         C:\\w\\good.obj:(.text)\n"                 \
    "00001000 00000010     1                 allowed\n"

static void gnu_maps(void) {
    tool_test_text("deny", "symbol forbidden.*\nsymbol sdk_forbidden_provider\nobject bad.o\n");
    tool_test_text("link.map", GOOD_MAP);
    EXPECT(0, "sdk", "link.map", "deny");
    tool_test_text("link.map", GOOD_MAP PE_IMPORT);
    EXPECT(1, "sdk", "link.map", "deny", "--pe-map");
    EXPECT(0, "sdk", "link.map", "deny");
    tool_test_text("link.map", GOOD_MAP PE_IMPORT " 0x11 forbidden.constprop.1\n");
    EXPECT(1, "sdk", "link.map", "deny");
    tool_test_text("link.map", BAD_MAP);
    EXPECT(1, "sdk", "link.map", "deny");
    tool_test_text("link.map", BAD_MAP HEADER);
    EXPECT(2, "sdk", "link.map", "deny");
}

static void lld_maps(void) {
    tool_test_text("link.map", ELF_CLEAN);
    EXPECT(0, "sdk", "link.map", "deny");
    tool_test_text("link.map", ELF_ROW "        4     1                 forbidden.constprop.1\n");
    EXPECT(1, "sdk", "link.map", "deny");
    tool_test_text("link.map", ELF_ROW "        0     1         sdk_forbidden_provider = 0x400030\n");
    EXPECT(1, "sdk", "link.map", "deny");
    tool_test_text("link.map", ELF_ROW "       20    16         /w/dir/lib.a(bad.o):(.text)\n");
    EXPECT(1, "sdk", "link.map", "deny");
    tool_test_text("link.map", ELF_ROW "       20    16         /w/dir/bad.o:(.data)\n");
    EXPECT(1, "sdk", "link.map", "deny");
    tool_test_text("link.map", ELF_ROW "        4     1                 __imp__sdk_forbidden_provider@4\n");
    EXPECT(1, "sdk", "link.map", "deny", "--pe-map");
    EXPECT(0, "sdk", "link.map", "deny");
    tool_test_text("link.map", COFF_CLEAN);
    EXPECT(0, "sdk", "link.map", "deny", "--pe-map");
    tool_test_text("link.map", COFF_CLEAN "00001010 00000010    16         C:\\w\\bad.o:(.text)\n");
    EXPECT(1, "sdk", "link.map", "deny", "--pe-map");
    tool_test_text("link.map", ELF_HEADER ELF_TEXT);
    EXPECT(2, "sdk", "link.map", "deny");
}

static void binaries(void) {
    tool_test_text("game", "\177ELF");
    EXPECT(0, "sdk", "game", "deny");
    tool_test_text("deny", "symbol main\n");
    EXPECT(1, "sdk", "game", "deny");
    EXPECT(2, "sdk", "game", "deny", "--nm", "missing");
    tool_test_text("deny", "bogus glob\n");
    EXPECT(2, "sdk", "game", "deny");
}

static void switch_lists(void) {
    tool_test_text("keep", "HOME\n");
    tool_test_text("census", "HOME\nRW_DEBUG\nUNPREFIXED\n");
    tool_test_text("binary", "HOME RW_NEW XRW_DEBUG NOT_UNPREFIXED");
    EXPECT(0, "switches", "binary", "census", "keep");
    tool_test_text("binary", "HOME RW_NEW XRW_DEBUG NOT_UNPREFIXED RW_DEBUG");
    EXPECT(1, "switches", "binary", "census", "keep");
    tool_test_text("binary", "UNPREFIXED");
    EXPECT(1, "switches", "binary", "census", "keep");
}

static void build_paths(const char *work) {
    tool_test_text("binary", "a release with no build path");
    EXPECT(0, "paths", "binary", work, "");
    /* A scan with no build path to look for proves nothing, so it fails. */
    EXPECT(2, "paths", "binary", "");
    tool_test_text("binary", work);
    EXPECT(1, "paths", "binary", work);
    EXPECT(1, "paths", "binary", "/not/in/the/file", work);
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    gnu_maps();
    lld_maps();
    binaries();
    switch_lists();
    build_paths(argv[1]);
    return EXIT_SUCCESS;
}
