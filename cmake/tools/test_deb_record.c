/* SPDX-License-Identifier: GPL-3.0-or-later */
/* deb_record over a written package listing and checkout. The Host_Run linked here answers for
 * dpkg-deb, tar and readelf, so no package is built and no program runs. Takes a work folder. */
#include "qcommon/com_format.h"
#include "tool_test.h"

#include <stdlib.h>

#define main deb_record_main
#include "deb_record.c"
#undef main

#define BARE_RECORD                                                                                \
    "{\"Name\":\"MonkeyWars\",\"Kind\":\"Program\",\"Command\":["                                  \
    "\"/usr/lib/games/monkeywars/launch\"],\"Instances\":\"Shared\",\"HostGamepads\":true,"        \
    "\"Summary\":\"A port.\",\"Art\":{\"Portrait\":\"/usr/share/pixmaps/monkeywars-cover.png\"}"
#define RECORD BARE_RECORD ",\"Category\":\"Games\"}"
#define EXEC "[Desktop Entry]\nExec=/usr/lib/games/monkeywars/launch\n"

static const unsigned char cover[] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a,
                                      0,    0,   0,   13,  'I',  'H',  'D',  'R',
                                      0,    0,   2,   88,  0,    0,    3,    132,
                                      8,    6};

/* What the faked package holds. */
static const char *launch_mode = "-rwxr-xr-x";
static const char *record = RECORD;
static const char *desktop = EXEC;
static const char *depends = "libc6, libopengl0, libegl1 (>= 1.0)";
static const char *recommends = "libx11-6, libwayland-client0, xdg-desktop-portal";
static const char *needed = " 0x1 (NEEDED) Shared library: [libc.so.6]\n";
static const char *symbols = " 1: 0 0 FUNC GLOBAL DEFAULT 1 shimmy_linux_x11_acquire\n";
static const char *extra_entry = "";
static const char *server_mode = "-rwxr-xr-x";
static const char *server_link_mode = "lrwxrwxrwx";
static const char *server_link = SERVER_LINK " -> " SERVER_LINK_TARGET;
static const char *server_needed = " 0x1 (NEEDED) Shared library: [libc.so.6]\n"
                                   " 0x1 (NEEDED) Shared library: [libm.so.6]\n"
                                   " 0x1 (NEEDED) Shared library: [ld-linux-x86-64.so.2]\n";
static const char *apps = "games/apps.d";
static bool cover_cut;
static bool tar_fails;
static int programs_read;

static void write_entry(FILE *out, const char *mode, const char *path) {
    (void)fprintf(out, "%s 0/0 10 2026-01-02 03:04 .%s\n", mode, path);
}

static void write_listing(FILE *out) {
    char path[PATH_ROOM];
    Test_Check(Com_Format(path, sizeof path, "/usr/share/%s/monkeywars.json", apps), "a path");
    write_entry(out, "-rw-r--r--", path);
    write_entry(out, "-rw-r--r--", DESKTOP);
    write_entry(out, launch_mode, LAUNCHER);
    write_entry(out, "-rw-r--r--", COVER);
    write_entry(out, "-rwxr-xr-x", PROGRAM);
    write_entry(out, server_mode, SERVER);
    write_entry(out, server_link_mode, server_link);
    (void)fputs(extra_entry, out);
}

static void write_member(FILE *out, const char *member) {
    if (strstr(member, "monkeywars.json") != nullptr)
        (void)fputs(record, out);
    else if (strstr(member, ".desktop") != nullptr)
        (void)fputs(desktop, out);
    else if (strstr(member, "/launch") != nullptr)
        (void)fputs("#!/bin/sh\n", out);
    else if (strstr(member, ".png") != nullptr) {
        const size_t length = cover_cut ? 12 : sizeof cover;
        Test_Check(fwrite(cover, 1, length, out) == length, "the cover is extracted");
    } else
        (void)fputs("ELF\n", out);
}

bool Host_Run(char *const arguments[], FILE *out, FILE *errors) {
    (void)errors;
    if (strcmp(arguments[0], "dpkg-deb") == 0) {
        if (strcmp(arguments[1], "--fsys-tarfile") == 0)
            (void)fputs("tar\n", out);
        else
            (void)fprintf(out, "%s\n",
                          strcmp(arguments[3], "Depends") == 0 ? depends : recommends);
    } else if (strcmp(arguments[0], "tar") == 0) {
        if (tar_fails)
            return false;
        if (strcmp(arguments[1], "--numeric-owner") == 0)
            write_listing(out);
        else
            write_member(out, arguments[3]);
    } else {
        Test_Check(strcmp(arguments[0], "readelf") == 0, "only the package tools run");
        if (strcmp(arguments[1], "-d") == 0) {
            programs_read++;
            (void)fputs(strstr(arguments[2], "monkeywars_server.bin") != nullptr ? server_needed
                                                                               : needed,
                        out);
        } else {
            (void)fputs(symbols, out);
        }
    }
    return fflush(out) == 0;
}

static int status_of;

static const char *run(void) {
    char *argv[] = {(char *)"deb_record", (char *)"checkout", (char *)"game.deb", nullptr};
    static char printed[4096];
    static char errors[4096];
    const int kept = dup(STDOUT_FILENO);
    FILE *out = fopen("out", "w");
    Test_Check(kept >= 0 && out != nullptr && fflush(stdout) == 0 &&
                   dup2(fileno(out), STDOUT_FILENO) >= 0,
               "the output is kept");
    tool_test_capture(deb_record_main, 3, argv, "errors", stderr, errors, sizeof errors,
                      &status_of);
    Test_Check(fflush(stdout) == 0 && dup2(kept, STDOUT_FILENO) >= 0 && close(kept) == 0 &&
                   fclose(out) == 0,
               "the output returns");
    FILE *read = fopen("out", "r");
    Test_Check(read != nullptr, "the output opens");
    printed[fread(printed, 1, sizeof printed - 1, read)] = '\0';
    Test_Check(fclose(read) == 0, "the output closes");
    Test_Check(status_of != EXIT_SUCCESS || strstr(printed, "Verified game.deb") != nullptr,
               "a pass names the package");
    return errors;
}

static void passes(const char *what) {
    Test_Check(*run() == '\0' && status_of == EXIT_SUCCESS, what);
}

static void refused(const char *says) {
    const char *errors = run();
    Test_Check(status_of == EXIT_FAILURE && strstr(errors, says) != nullptr, says);
}

/** A checkout that holds the files the package must hold. */
static void write_checkout(void) {
    tool_test_folder("checkout");
    tool_test_folder("checkout/packaging");
    tool_test_folder("checkout/packaging/linux");
    tool_test_text("checkout/packaging/linux/monkeywars.json", RECORD);
    tool_test_text("checkout/packaging/linux/monkeywars.desktop", EXEC);
    tool_test_text("checkout/packaging/linux/launch", "#!/bin/sh\n");
    tool_test_write("checkout/packaging/linux/monkeywars-cover.png", cover, sizeof cover);
}

/** The package and the checkout hold the same text, which is wrong in itself. */
static void refused_in_both(const char **held, const char *path, const char *text,
                            const char *says) {
    const char *kept = *held;
    *held = text;
    tool_test_text(path, text);
    refused(says);
    *held = kept;
    tool_test_text(path, kept);
}

static void check_files(void) {
    passes("a whole package");
    Test_Check(programs_read == 2, "the game and the server, no installer");
    extra_entry = "-rwxr-xr-x 0/0 10 2026-01-02 03:04 ./usr/lib/monkeywars/MonkeyWarsInstaller\n";
    programs_read = 0;
    passes("a package with the installer");
    Test_Check(programs_read == 3, "the installer is read too");
    extra_entry = "-rw-r--r-- 0/0 10 2026-01-02 03:04 ./etc/games/apps.d/monkey-wars.json\n";
    refused("obsolete package entry");
    extra_entry = "-rwxr-xr-x 0/0 10 2026-01-02 03:04 ./usr/lib/games/monkeywars/launch\n";
    refused("invalid package entry");
    extra_entry = "";
    launch_mode = "-rw-r--r--";
    refused("invalid package entry");
    launch_mode = "lrwxrwxrwx";
    refused("invalid package entry");
    launch_mode = "-rwxr-xr-x";
    record = "{}";
    refused("differs from the checkout");
    record = RECORD;
    refused_in_both(&record, "checkout/packaging/linux/monkeywars.json", "{\"Name\":\"Other\"}",
                    "screencast declaration");
    refused_in_both(&record, "checkout/packaging/linux/monkeywars.json", BARE_RECORD "}",
                    "screencast declaration");
    refused_in_both(&desktop, "checkout/packaging/linux/monkeywars.desktop",
                    "Exec=/usr/bin/other\n", "the Exec line");
    refused_in_both(&desktop, "checkout/packaging/linux/monkeywars.desktop", "[Desktop Entry]\n",
                    "the Exec line");
    cover_cut = true;
    tool_test_write("checkout/packaging/linux/monkeywars-cover.png", cover, 12);
    refused("not a 600x900 PNG");
    cover_cut = false;
    tool_test_write("checkout/packaging/linux/monkeywars-cover.png", cover, sizeof cover);
}

static void check_control_and_programs(void) {
    const char *whole = depends;
    depends = "libc6, libopengl0";
    refused("missing Depends entry libegl1");
    depends = "libopengl0-dev, libegl1";
    refused("missing Depends entry libopengl0");
    depends = whole;
    whole = recommends;
    recommends = "libx11-6, libwayland-client0";
    refused("missing Recommends entry xdg-desktop-portal");
    recommends = whole;
    whole = needed;
    needed = " 0x1 (NEEDED) Shared library: [libX11.so.6]\n";
    refused("link dependency");
    needed = " 0x1 (NEEDED) Shared library: [libGL.so.1]\n";
    refused("link dependency");
    needed = whole;
    whole = symbols;
    symbols = " 1: 0 0 FUNC GLOBAL DEFAULT 1 shimmy_linux_x11_acquire_old\n";
    refused("missing Shimmy X11 backend symbol");
    symbols = whole;
    tar_fails = true;
    refused("a program failed: tar");
    tar_fails = false;
}

static void check_server_entries(void) {
    const char *link = server_link;
    server_mode = "-rw-r--r--";
    refused("invalid package entry: " SERVER " ");
    server_mode = "lrwxrwxrwx";
    refused("invalid package entry: " SERVER " ");
    server_mode = "-rwxr-xr-x";
    server_link = "/usr/games/other";
    refused("invalid package entry: " SERVER_LINK);
    server_link = SERVER_LINK " -> /usr/bin/other";
    refused("invalid package entry: " SERVER_LINK);
    server_link = link;
    server_link_mode = "-rwxr-xr-x";
    refused("invalid package entry: " SERVER_LINK);
    server_link_mode = "lrwxrwxrwx";
    const char *whole = server_needed;
    server_needed = " 0x1 (NEEDED) Shared library: [libc.so.6]\n"
                    " 0x1 (NEEDED) Shared library: [libSDL3.so.0]\n";
    refused("the server needs more");
    server_needed = " 0x1 (NEEDED) Shared library: [libpthread.so.0]\n";
    refused("not limited to libc, libm and the loader");
    server_needed = " 0x1 (NEEDED) Shared library: [ld-linux.so.2]\n";
    passes("the 32-bit loader");
    server_needed = "";
    refused("not limited to libc, libm and the loader");
    server_needed = whole;
}

static void check_arguments(void) {
    apps = "cast/apps";
    Test_Check(setenv("RAGE_SCREENCAST_APPS_DIR", " /cast/apps/ ", 1) == 0, "another folder");
    passes("the folder the environment names");
    apps = "games/apps.d";
    Test_Check(unsetenv("RAGE_SCREENCAST_APPS_DIR") == 0, "the usual folder");
    char *argv[] = {(char *)"deb_record", (char *)"checkout", nullptr};
    const char *errors = tool_test_errors(deb_record_main, 2, argv, "errors", &status_of);
    Test_Check(status_of == 2 && strstr(errors, "usage:") != nullptr, "no package is a usage");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "a work folder");
    tool_test_folder(argv[1]);
    Test_Check(chdir(argv[1]) == 0 && setenv("TMPDIR", ".", 1) == 0 &&
                   unsetenv("RAGE_SCREENCAST_APPS_DIR") == 0,
               "the work folder is entered");
    write_checkout();
    check_files();
    check_control_and_programs();
    check_server_entries();
    check_arguments();
    return EXIT_SUCCESS;
}
