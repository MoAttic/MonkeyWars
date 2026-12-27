/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The artifact smoke test over a faked game. The Host_Spawn and Host_Reap linked here answer for
 * the game, the fixture tool, rm and ldd, so no program runs. Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#define main install_smoke_main
#include "install_smoke.c"
#undef main

#define VERSION_TEXT                                                                               \
    "MonkeyWars 1\nsupports us-rev1 sum\nsupports us sum\nsupports de sum\nsupports eu sum\n"      \
    "supports eu-x sum\n"

/* How the faked programs behave. */
static const char *version_text = VERSION_TEXT;
static const char *libraries = "libc.so.6 => /lib/libc.so.6\n";
static bool accepts_noise;
static bool makes_base;
static int fixtures_made;
static int interrupts;
static int last_status;

/** The game's answer to its arguments, and its exit status. */
static int game(char *const arguments[], FILE *out) {
    const char *first = arguments[1];
    if (strcmp(first, "--version") == 0) {
        (void)fputs(version_text, out);
        return 0;
    }
    if (strcmp(first, "--user-dir") != 0) {
        (void)fputs("the ROM is passed with --rom PATH\n", out);
        return 2;
    }
    if (arguments[3] == nullptr) {
        (void)fputs(NO_DATA "\n", out);
        return 3;
    }
    const char *rom = strrchr(arguments[4], '/') + 1;
    if (makes_base) {
        char base[PATH_ROOM];
        Test_Check(Com_Format(base, sizeof base, "%s/base", arguments[2]), "a path");
        tool_test_folder(arguments[2]);
        tool_test_folder(base);
    }
    if (strcmp(rom, "noise.z64") == 0) {
        (void)fputs("not a Nintendo 64 ROM\n", out);
        return accepts_noise ? 0 : 3;
    }
    if (strcmp(rom, "other-game.z64") == 0)
        (void)fputs("it is not this game\n", out);
    else if (strcmp(rom, "badzip.z64") == 0)
        (void)fputs("x is a damaged zip archive\n", out);
    else
        (void)fputs(UNKNOWN_DUMP ", it may be from Europe\n", out);
    return 3;
}

long Host_Spawn(char *const arguments[], FILE *out, FILE *errors) {
    Test_Check(out == errors, "both outputs land in one capture");
    last_status = 0;
    if (strcmp(arguments[0], "game") == 0) {
        Test_Check(strcmp(getenv("SDL_VIDEODRIVER"), "offscreen") == 0 &&
                       strstr(getenv("HOME"), "/home") != nullptr &&
                       strstr(getenv("XDG_DATA_HOME"), "/home/.local/share") != nullptr &&
                       strstr(getenv("XDG_CONFIG_HOME"), "/home/.config") != nullptr,
                   "the game runs headless in its own home");
        last_status = game(arguments, out);
    } else if (strcmp(arguments[0], "fixtures") == 0) {
        Test_Check(strcmp(arguments[1], "fake-rom") == 0 && strstr(arguments[5], ".z64"),
                   "a fake ROM is asked for");
        fixtures_made++;
    } else if (strcmp(arguments[0], "ldd") == 0) {
        (void)fputs(libraries, out);
    } else {
        Test_Check(strcmp(arguments[0], "rm") == 0 && strstr(arguments[3], "/user") != nullptr,
                   "only the old user folder is removed");
    }
    return 1;
}

int Host_Reap(long process) {
    Test_Check(process == 1, "the started program is reaped");
    if (interrupts > 0) {
        interrupts--;
        return -1;
    }
    return last_status;
}

/** Runs the tool in a fresh work folder, and checks its status and a part of what it says. */
static void expect_run(const char *mode, int status, FILE *stream, const char *text) {
    static int runs;
    char work[64];
    Test_Check(Com_Format(work, sizeof work, "run%d", runs++), "a path");
    char installer[] = "installer";
    Test_Check(mode == nullptr || strcmp(mode, installer) == 0, "a known mode");
    char *argv[] = {(char *)"install_smoke", (char *)"game", work, (char *)"fixtures",
                    mode == nullptr ? nullptr : installer,   nullptr};
    static char said[32768];
    int got = 0;
    tool_test_capture(install_smoke_main, mode == nullptr ? 4 : 5, argv, "said", stream, said,
                      sizeof said, &got);
    Test_Check(got == status, text);
    Test_Check(strstr(said, text) != nullptr, text);
}

static void reset(void) {
    version_text = VERSION_TEXT;
    libraries = "libc.so.6 => /lib/libc.so.6\n";
    accepts_noise = false;
    makes_base = false;
    fixtures_made = 0;
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder is given");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0, "the work folder opens");
    /* An earlier run of this test may have left base/ folders behind, so each case names its own. */
    char fresh[] = "case.XXXXXX";
    Test_Check(mkdtemp(fresh) != nullptr && chdir(fresh) == 0, "a fresh case folder opens");

    reset();
    interrupts = 2;
    expect_run(nullptr, 0, stdout, "smoke: 0 failures");
    Test_Check(fixtures_made == 9 && interrupts == 0, "nine fake ROMs are made");

    reset();
    expect_run("installer", 1, stdout, "smoke: 1 failures");
    version_text = "MonkeyWars installer 1\n";
    expect_run("installer", 0, stdout, "smoke: 0 failures");

    reset();
    libraries = "libx.so => not found\n";
    expect_run(nullptr, 1, stderr, "unresolved libraries");

    reset();
    accepts_noise = true;
    expect_run(nullptr, 1, stderr, "noise.z64 -> exit 0 (want 3)");

    reset();
    version_text = "supports us-rev1 sum\nsupports us sum\nsupports de sum\nsupports eu sum\n";
    expect_run(nullptr, 1, stderr, "--version does not list eu-x");

    reset();
    version_text = VERSION_TEXT "supports fake-good sum\n";
    expect_run(nullptr, 1, stderr, "lists a test fixture dump");

    reset();
    makes_base = true;
    expect_run(nullptr, 1, stderr, "a refused ROM created base/");
    return 0;
}
