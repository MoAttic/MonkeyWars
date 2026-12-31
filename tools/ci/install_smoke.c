/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Artifact smoke test (DESIGN 8.3) against a shipped game executable, with generated fake ROMs (no
 * game data).
 *
 *   install_smoke BIN WORK FIXTURES [installer]
 *
 * FIXTURES is the program built from tests/install/make_fixtures.c. With installer, BIN is
 * MonkeyWars Setup: Shimmy's installer, whose only headless route is --version. */
#include "host_checked.h"
#include "host_run.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { PATH_ROOM = 4096, OUTPUT_ROOM = 65536 };

#define NO_DATA "does not include any game data"
#define UNKNOWN_DUMP "does not match any known good dump"

/** What one run checks. */
typedef struct {
    const char *binary;
    char work[PATH_ROOM];
    char user[PATH_ROOM];
    char output[OUTPUT_ROOM];
    int fails;
} Smoke;

static void path_of(char out[PATH_ROOM], const char *folder, const char *name) {
    Host_Require(Com_Format(out, PATH_ROOM, "%s/%s", folder, name), "a path fits");
}

/** True when the folder is made now or stands already. */
static bool made_folder(const char *path) {
    struct stat found;
    if (mkdir(path, 0755) == 0)
        return true;
    return stat(path, &found) == 0 && S_ISDIR(found.st_mode);
}

static void folder(const char *path) {
    Host_Require(made_folder(path), path);
}

/** Runs a program with both its outputs in smoke->output, and returns its exit status. */
static int run(Smoke *smoke, char *const arguments[]) {
    char path[PATH_ROOM];
    path_of(path, smoke->work, "out");
    /* A fresh file, even while a logger of an earlier run still writes its own. */
    (void)unlink(path);
    FILE *file = fopen(path, "w+");
    Host_Require(file != nullptr, "the capture file opens");
    const long process = Host_Spawn(arguments, file, file);
    Host_Require(process >= 0, arguments[0]);
    int status = Host_Reap(process);
    while (status < 0)
        status = Host_Reap(process);
    Host_Require(fseek(file, 0, SEEK_SET) == 0, "the capture rewinds");
    const size_t length = fread(smoke->output, 1, sizeof smoke->output - 1, file);
    smoke->output[length] = '\0';
    Host_Require(!ferror(file) && fclose(file) == 0, "the capture reads");
    return status;
}

static void fail(Smoke *smoke, const char *message) {
    Host_Require(fprintf(stderr, "FAIL: %s\n", message) > 0, "a failure is reported");
    smoke->fails++;
}

/** Runs the game with arguments ended by NULL: it must exit with code and print text. */
static void expect(Smoke *smoke, int code, const char *text, const char *const *words) {
    char *arguments[8] = {(char *)smoke->binary};
    char line[PATH_ROOM * 2] = "";
    size_t used = 0;
    for (size_t i = 0; words[i] != nullptr; i++) {
        Host_Require(i + 2 < sizeof arguments / sizeof *arguments, "the arguments fit");
        arguments[i + 1] = (char *)words[i];
        Host_Require(Com_Format(line + used, sizeof line - used, " %s", words[i]), "a line fits");
        used += strlen(line + used);
    }
    const int got = run(smoke, arguments);
    if (got == code && strstr(smoke->output, text) != nullptr) {
        Host_Require(printf("ok:%s\n", line) > 0, "a pass is reported");
        return;
    }
    Host_Require(fprintf(stderr, "FAIL:%s -> exit %d (want %d), '%s' missing:\n%s\n", line, got,
                         code, text, smoke->output) > 0,
                 "a failure is reported");
    smoke->fails++;
}

#define EXPECT(smoke, code, text, ...)                                                             \
    expect(smoke, code, text, (const char *const[]){__VA_ARGS__, nullptr})

static void resolved_libraries(Smoke *smoke) {
    char *arguments[] = {(char *)"ldd", (char *)smoke->binary, nullptr};
    if (run(smoke, arguments) != 0 || strstr(smoke->output, "not found") != nullptr) {
        Host_Require(fputs(smoke->output, stderr) >= 0, "the library list is shown");
        fail(smoke, "unresolved libraries");
    }
}

static void no_base(Smoke *smoke, const char *message) {
    char path[PATH_ROOM];
    path_of(path, smoke->user, "base");
    struct stat found;
    if (stat(path, &found) == 0)
        fail(smoke, message);
}

/** Every cartridge is listed and no test fixture dump is. */
static void listed_dumps(Smoke *smoke) {
    EXPECT(smoke, 0, "supports us-rev1", "--version");
    static const char *const carts[] = {"us", "de", "eu", "eu-x"};
    for (size_t i = 0; i < sizeof carts / sizeof *carts; i++) {
        char row[64];
        Host_Require(Com_Format(row, sizeof row, "\nsupports %s ", carts[i]), "a row fits");
        if (strncmp(smoke->output, row + 1, strlen(row + 1)) != 0 &&
            strstr(smoke->output, row) == nullptr) {
            Host_Require(fprintf(stderr, "FAIL: --version does not list %s\n", carts[i]) > 0,
                         "a failure is reported");
            smoke->fails++;
        }
    }
    if (strstr(smoke->output, "fake-") != nullptr)
        fail(smoke, "--version lists a test fixture dump");
}

static void generate(Smoke *smoke, const char *fixtures) {
    static const char *const kinds[] = {"good",      "v64", "n64",    "pal",  "other-game",
                                        "truncated", "zip", "badzip", "noise"};
    for (size_t i = 0; i < sizeof kinds / sizeof *kinds; i++) {
        char rom[PATH_ROOM];
        Host_Require(Com_Format(rom, sizeof rom, "%s/fixtures/%s.z64", smoke->work, kinds[i]),
                     "a path fits");
        char *arguments[] = {(char *)fixtures,  (char *)"fake-rom", (char *)"--kind",
                             (char *)kinds[i], (char *)"--out",    rom,
                             nullptr};
        Host_Require(run(smoke, arguments) == 0, "the fixture is made");
    }
}

/** Refused dumps and a bare ROM path exit with their reason and create no base/. */
static void refused_dumps(Smoke *smoke) {
    static const struct {
        const char *kind, *text;
    } dumps[] = {{"pal", UNKNOWN_DUMP},       {"pal", "Europe"},
                 {"v64", UNKNOWN_DUMP},       {"n64", UNKNOWN_DUMP},
                 {"other-game", "it is not"}, {"truncated", UNKNOWN_DUMP},
                 {"badzip", "is a damaged zip archive"},
                 {"zip", UNKNOWN_DUMP},       {"noise", "not a Nintendo 64 ROM"}};
    char rom[PATH_ROOM];
    path_of(rom, smoke->work, "fixtures/good.z64");
    EXPECT(smoke, 3, NO_DATA, "--user-dir", smoke->user);
    EXPECT(smoke, 3, UNKNOWN_DUMP, "--user-dir", smoke->user, "--rom", rom);
    no_base(smoke, "a refused ROM created base/");
    for (size_t i = 0; i < sizeof dumps / sizeof *dumps; i++) {
        char refused[PATH_ROOM];
        Host_Require(Com_Format(refused, sizeof refused, "%s/fixtures/%s.z64", smoke->work,
                                dumps[i].kind),
                     "a path fits");
        EXPECT(smoke, 3, dumps[i].text, "--user-dir", smoke->user, "--rom", refused);
    }
    EXPECT(smoke, 2, "the ROM is passed with --rom PATH", rom);
    no_base(smoke, "refused ROMs created base/");
}

/** The game runs with no display and a home of its own. */
static void private_home(const Smoke *smoke) {
    char home[PATH_ROOM], path[PATH_ROOM];
    path_of(home, smoke->work, "home");
    folder(home);
    Host_Require(setenv("SDL_VIDEODRIVER", "offscreen", 1) == 0 && setenv("HOME", home, 1) == 0,
                 "the environment is set");
    path_of(path, home, ".local/share");
    Host_Require(setenv("XDG_DATA_HOME", path, 1) == 0, "the data home is set");
    path_of(path, home, ".config");
    Host_Require(setenv("XDG_CONFIG_HOME", path, 1) == 0, "the config home is set");
}

int main(int argc, char **argv) {
    if (argc != 4 && !(argc == 5 && strcmp(argv[4], "installer") == 0)) {
        (void)fputs("usage: install_smoke BIN WORK FIXTURES [installer]\n", stderr);
        return 2;
    }
    static Smoke smoke;
    smoke = (Smoke){.binary = argv[1]};
    folder(argv[2]);
    char resolved[PATH_MAX];
    Host_Require(realpath(argv[2], resolved) != nullptr, "the work folder resolves");
    Host_Require(Com_Format(smoke.work, sizeof smoke.work, "%s", resolved), "a path fits");
    path_of(smoke.user, smoke.work, "user");
    private_home(&smoke);
    generate(&smoke, argv[3]);
    char *remove_user[] = {(char *)"rm", (char *)"-rf", (char *)"--", smoke.user, nullptr};
    Host_Require(run(&smoke, remove_user) == 0, "the old user folder is removed");
    if (argc == 5) {
        EXPECT(&smoke, 0, "MonkeyWars installer", "--version");
    } else {
        listed_dumps(&smoke);
        refused_dumps(&smoke);
    }
    resolved_libraries(&smoke);
    Host_Require(printf("smoke: %d failures\n", smoke.fails) > 0 && fflush(stdout) == 0,
                 "the result is reported");
    return smoke.fails == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
