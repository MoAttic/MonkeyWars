/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Inspects a built deb without installing it or running its scripts: the screencast host's
 * declaration, the desktop launcher and cover, the dependency lists, the X11 backend of each
 * windowed program, and the dedicated server, which may need libc, libm and the loader alone.
 *
 * Usage: deb_record CHECKOUT DEB...
 * RAGE_SCREENCAST_APPS_DIR names the folder of the declaration under /usr/share. */
#include "host_checked.h"
#include "host_run.h"
#include "qcommon/com_json.h"

#include <regex.h>
#include <string.h>
#include <unistd.h>

#define LAUNCHER "/usr/lib/games/monkeywars/launch"
#define PROGRAM "/usr/lib/games/monkeywars/monkeywars"
#define INSTALLER "/usr/lib/monkeywars/MonkeyWarsInstaller"
#define SERVER "/usr/lib/games/monkeywars/monkeywars_server"
#define SERVER_LINK "/usr/games/monkeywars_server"
#define SERVER_LINK_TARGET "../lib/games/monkeywars/monkeywars_server"
#define SERVER_NEEDS "\\[(libc\\.so\\.6|libm\\.so\\.6|ld-linux[^]/]*\\.so\\.[0-9]+)\\]"
#define COVER "/usr/share/pixmaps/monkeywars-cover.png"
#define DESKTOP "/usr/share/applications/monkeywars.desktop"
#define X11_NEEDED "\\(NEEDED\\).*(lib(X11|X11-xcb|xcb|Xext|Xau|Xdmcp)[.-]|lib(GL|GLX)\\.so)"

enum { PATH_ROOM = 4096, LINE_ROOM = 4096, FIELD_ROOM = 8192 };

static const char *checkout;
static const char *deb;
static char work[PATH_ROOM];

static bool refuse(const char *what, const char *which) {
    (void)fprintf(stderr, "deb_record: %s: %s in %s\n", what, which, deb);
    return false;
}

static void in_work(char out[PATH_ROOM], const char *name) {
    Host_Require(Com_Format(out, PATH_ROOM, "%s/%s", work, name), "the text fits its buffer");
}

/** Runs a program with what it prints in the work file of that name, opened to be read. */
static FILE *output_of(char *const arguments[], const char *name) {
    char path[PATH_ROOM];
    in_work(path, name);
    FILE *out = fopen(path, "w+b");
    Host_Require(out != nullptr, "a work file opens");
    if (Host_Run(arguments, out, nullptr) && fseek(out, 0, SEEK_SET) == 0)
        return out;
    Host_Require(fclose(out) == 0, "the file closes");
    (void)refuse("a program failed", arguments[0]);
    return nullptr;
}

/** The whole of a file, ended by a NUL. */
static size_t read_all(FILE *file, char *text, size_t room) {
    const size_t length = fread(text, 1, room - 1, file);
    Host_Require(!ferror(file) && fclose(file) == 0, "the file reads");
    text[length] = '\0';
    return length;
}

static bool equal(Com_Json *value, const char *want) {
    size_t length = 0;
    const char *text = Com_JsonGetString(value, &length);
    return text != nullptr && length == strlen(want) && memcmp(text, want, length) == 0;
}

/** A summary of 1 to 400 characters. */
static bool valid_summary(Com_Json *value) {
    size_t length = 0;
    size_t characters = 0;
    const char *text = Com_JsonGetString(value, &length);
    if (text == nullptr)
        return false;
    for (size_t i = 0; i < length; ++i)
        if (((unsigned)(unsigned char)text[i] & 0xc0U) != 0x80U)
            ++characters;
    return characters > 0 && characters <= 400;
}

static bool valid_identity(Com_Json *app) {
    return equal(Com_JsonMember(app, "Name"), "MonkeyWars") &&
           equal(Com_JsonMember(app, "Kind"), "Program") &&
           equal(Com_JsonMember(app, "Instances"), "Shared");
}

static bool valid_command(Com_Json *command) {
    return Com_JsonType(command) == COM_JSON_ARRAY && Com_JsonSize(command) == 1 &&
           equal(Com_JsonAt(command, 0), LAUNCHER);
}

static bool valid_host(Com_Json *app) {
    Com_Json *pads = Com_JsonMember(app, "HostGamepads");
    return Com_JsonIsBool(pads) && Com_JsonGetBool(pads) && Com_JsonMember(app, "Owner") == nullptr;
}

static bool valid_presentation(Com_Json *app) {
    Com_Json *art = Com_JsonMember(app, "Art");
    return valid_summary(Com_JsonMember(app, "Summary")) && Com_JsonSize(art) == 1 &&
           equal(Com_JsonMember(art, "Portrait"), COVER);
}

static bool valid_record(const char *text, size_t length) {
    Com_Json *app = Com_JsonParse(text, length);
    bool valid = valid_identity(app) && valid_command(Com_JsonMember(app, "Command"));
    valid = valid && valid_host(app) && valid_presentation(app);
    valid = valid && equal(Com_JsonMember(app, "Category"), "Games");
    Com_JsonFree(app);
    return valid;
}

/** The entries of the tar listing with this name. Their permissions say whether each may be what
 * the package needs: a plain file, and an executable one for the launcher. */
static int entries(const char *path, bool *fit) {
    char list[PATH_ROOM];
    in_work(list, "list");
    FILE *file = fopen(list, "r");
    Host_Require(file != nullptr, "the listing opens");
    char wanted[PATH_ROOM];
    Host_Require(Com_Format(wanted, sizeof wanted, ".%s", path), "the text fits its buffer");
    int found = 0;
    *fit = true;
    char line[LINE_ROOM];
    while (fgets(line, sizeof line, file) != nullptr) {
        char *rest = nullptr;
        const char *mode = strtok_r(line, " \t\n", &rest);
        const char *name = mode;
        for (int column = 1; name != nullptr && column < 6; column++)
            name = strtok_r(nullptr, " \t\n", &rest);
        if (name == nullptr || strcmp(name, wanted) != 0)
            continue;
        found++;
        const bool program = strcmp(path, LAUNCHER) == 0 || strcmp(path, SERVER) == 0;
        const bool unrunnable = program && strchr(mode, 'x') == nullptr;
        if (mode[0] != '-' || unrunnable)
            *fit = false;
    }
    Host_Require(!ferror(file) && fclose(file) == 0, "the listing reads");
    return found;
}

/** Extracts one file of the package into the work file of that name. */
static bool extract(const char *path, const char *name) {
    char archive[PATH_ROOM];
    char member[PATH_ROOM];
    in_work(archive, "data.tar");
    Host_Require(Com_Format(member, sizeof member, ".%s", path), "the text fits its buffer");
    char *const arguments[] = {(char *)"tar", (char *)"-xOf", archive, member, nullptr};
    FILE *out = output_of(arguments, name);
    if (out == nullptr)
        return false;
    Host_Require(fclose(out) == 0, "the file closes");
    return true;
}

static bool same_file(const char *one, const char *other) {
    FILE *first = fopen(one, "rb");
    FILE *second = fopen(other, "rb");
    bool same = first != nullptr && second != nullptr;
    while (same) {
        char a[4096];
        char b[4096];
        const size_t read = fread(a, 1, sizeof a, first);
        same = fread(b, 1, sizeof b, second) == read && memcmp(a, b, read) == 0;
        if (read == 0)
            break;
    }
    if (first != nullptr)
        Host_Require(fclose(first) == 0, "the file closes");
    if (second != nullptr)
        Host_Require(fclose(second) == 0, "the file closes");
    return same;
}

/** The package holds the file once, as the checkout has it. */
static bool check_file(const char *path, const char *name) {
    bool fit = false;
    if (entries(path, &fit) != 1 || !fit)
        return refuse("invalid package entry", path);
    if (!extract(path, name))
        return false;
    char packaged[PATH_ROOM];
    char tracked[PATH_ROOM];
    in_work(packaged, name);
    Host_Require(Com_Format(tracked, sizeof tracked, "%s/packaging/linux/%s", checkout, name),
                 "the text fits its buffer");
    return same_file(packaged, tracked) || refuse("differs from the checkout", path);
}

static bool ends_with(const char *text, const char *tail) {
    const size_t length = strlen(text);
    const size_t size = strlen(tail);
    return length >= size && strcmp(text + length - size, tail) == 0;
}

/** No program links X11 or legacy GL, and each holds Shimmy's X11 backend. */
static bool check_program(const char *path, const char *name) {
    if (!extract(path, name))
        return false;
    char program[PATH_ROOM];
    in_work(program, name);
    char *const needed[] = {(char *)"readelf", (char *)"-d", program, nullptr};
    char *const symbols[] = {(char *)"readelf", (char *)"-Ws", program, nullptr};
    FILE *out = output_of(needed, "needed");
    if (out == nullptr)
        return false;
    regex_t linked;
    Host_Require(regcomp(&linked, X11_NEEDED, REG_EXTENDED | REG_NOSUB) == 0, "the pattern");
    char line[LINE_ROOM];
    bool direct = false;
    while (fgets(line, sizeof line, out) != nullptr)
        direct = regexec(&linked, line, 0, nullptr, 0) == 0 || direct;
    regfree(&linked);
    Host_Require(!ferror(out) && fclose(out) == 0, "the file reads");
    if (direct)
        return refuse("direct X11 or legacy GL link dependency", path);
    out = output_of(symbols, "symbols");
    if (out == nullptr)
        return false;
    static const char symbol[] = " shimmy_linux_x11_acquire";
    bool held = false;
    while (fgets(line, sizeof line, out) != nullptr) {
        line[strcspn(line, "\n")] = '\0';
        held = held || ends_with(line, symbol);
    }
    Host_Require(!ferror(out) && fclose(out) == 0, "the file reads");
    return held || refuse("missing Shimmy X11 backend symbol", path);
}

/** The listing holds the server's command once, as a link to the server. */
static bool check_server_link(void) {
    char list[PATH_ROOM];
    in_work(list, "list");
    FILE *file = fopen(list, "r");
    Host_Require(file != nullptr, "the listing opens");
    static const char wanted[] = " ." SERVER_LINK " -> " SERVER_LINK_TARGET;
    int found = 0;
    char line[LINE_ROOM];
    while (fgets(line, sizeof line, file) != nullptr) {
        line[strcspn(line, "\n")] = '\0';
        const size_t length = strlen(line);
        if (line[0] == 'l' && length >= sizeof wanted - 1 &&
            strcmp(line + length - (sizeof wanted - 1), wanted) == 0)
            found++;
    }
    Host_Require(!ferror(file) && fclose(file) == 0, "the listing reads");
    return found == 1 || refuse("invalid package entry", SERVER_LINK);
}

/** The server is in the package and needs the C library, its math library and the loader alone, so
 * no window, GPU or sound library comes with it. */
static bool check_server(void) {
    bool fit = false;
    if (entries(SERVER, &fit) != 1 || !fit)
        return refuse("invalid package entry", SERVER);
    if (!check_server_link() || !extract(SERVER, "monkeywars_server.bin"))
        return false;
    char program[PATH_ROOM];
    in_work(program, "monkeywars_server.bin");
    char *const needed[] = {(char *)"readelf", (char *)"-d", program, nullptr};
    FILE *out = output_of(needed, "needed");
    if (out == nullptr)
        return false;
    regex_t allowed;
    Host_Require(regcomp(&allowed, SERVER_NEEDS, REG_EXTENDED | REG_NOSUB) == 0, "the pattern");
    char line[LINE_ROOM];
    int libraries = 0;
    bool only = true;
    while (fgets(line, sizeof line, out) != nullptr) {
        if (strstr(line, "(NEEDED)") == nullptr)
            continue;
        libraries++;
        if (regexec(&allowed, line, 0, nullptr, 0) != 0) {
            line[strcspn(line, "\n")] = '\0';
            (void)fprintf(stderr, "deb_record: the server needs more: %s\n", line);
            only = false;
        }
    }
    regfree(&allowed);
    Host_Require(!ferror(out) && fclose(out) == 0, "the file reads");
    const bool limited = libraries > 0 && only;
    return limited || refuse("not limited to libc, libm and the loader", SERVER);
}

/** The control field names every one of the packages. */
static bool check_field(const char *field, const char *const packages[]) {
    char *const arguments[] = {(char *)"dpkg-deb", (char *)"-f", (char *)deb, (char *)field,
                               nullptr};
    FILE *out = output_of(arguments, "field");
    if (out == nullptr)
        return false;
    static char value[FIELD_ROOM];
    (void)read_all(out, value, sizeof value);
    value[strcspn(value, "\n")] = '\0';
    static char listed[FIELD_ROOM + 4];
    Host_Require(Com_Format(listed, sizeof listed, ", %s,", value), "the text fits its buffer");
    bool all = true;
    for (int i = 0; packages[i] != nullptr; i++) {
        char alone[256];
        char first[256];
        Host_Require(Com_Format(alone, sizeof alone, ", %s,", packages[i]) &&
                         Com_Format(first, sizeof first, ", %s ", packages[i]),
                     "the text fits its buffer");
        if (strstr(listed, alone) == nullptr && strstr(listed, first) == nullptr) {
            (void)fprintf(stderr, "deb_record: missing %s entry %s in %s: %s\n", field,
                          packages[i], deb, value);
            all = false;
        }
    }
    return all;
}

/** The desktop file starts the launcher and nothing else. */
static bool check_exec(void) {
    char path[PATH_ROOM];
    in_work(path, "monkeywars.desktop");
    FILE *file = fopen(path, "r");
    Host_Require(file != nullptr, "the desktop file opens");
    char line[LINE_ROOM];
    int lines = 0;
    bool launcher = true;
    while (fgets(line, sizeof line, file) != nullptr) {
        line[strcspn(line, "\n")] = '\0';
        if (strncmp(line, "Exec=", 5) == 0) {
            lines++;
            launcher = launcher && strcmp(line + 5, LAUNCHER) == 0;
        }
    }
    Host_Require(!ferror(file) && fclose(file) == 0, "the desktop file reads");
    const bool starts = lines == 1 && launcher;
    return starts || refuse("the Exec line is not the launcher", DESKTOP);
}

/** The cover is a PNG of 600 by 900. */
static bool check_cover(void) {
    static const unsigned char header[24] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a,
                                             0,    0,   0,   13,  'I',  'H',  'D',  'R',
                                             0,    0,   2,   88,  0,    0,    3,    132};
    char path[PATH_ROOM];
    in_work(path, "monkeywars-cover.png");
    FILE *file = fopen(path, "rb");
    Host_Require(file != nullptr, "the cover opens");
    unsigned char start[sizeof header];
    const bool cover = fread(start, 1, sizeof start, file) == sizeof start &&
                       memcmp(start, header, sizeof header) == 0;
    Host_Require(fclose(file) == 0, "the file closes");
    return cover || refuse("not a 600x900 PNG", COVER);
}

/** The package data and its listing, both in the work folder. */
static bool unpack(void) {
    char archive[PATH_ROOM];
    in_work(archive, "data.tar");
    char *const data[] = {(char *)"dpkg-deb", (char *)"--fsys-tarfile", (char *)deb, nullptr};
    char *const list[] = {(char *)"tar", (char *)"--numeric-owner", (char *)"-tvf", archive,
                          nullptr};
    FILE *out = output_of(data, "data.tar");
    if (out == nullptr)
        return false;
    Host_Require(fclose(out) == 0, "the file closes");
    out = output_of(list, "list");
    if (out == nullptr)
        return false;
    Host_Require(fclose(out) == 0, "the file closes");
    return true;
}

/** The desktop file, launcher, cover, dependency lists and programs of the package. */
static bool check_contents(void) {
    static const char *const depends[] = {"libopengl0", "libegl1", nullptr};
    static const char *const recommends[] = {"libx11-6", "libwayland-client0",
                                             "xdg-desktop-portal", nullptr};
    if (!check_file(DESKTOP, "monkeywars.desktop") || !check_exec())
        return false;
    if (!check_file(LAUNCHER, "launch") || !check_file(COVER, "monkeywars-cover.png"))
        return false;
    if (!check_cover() || !check_field("Depends", depends))
        return false;
    return check_field("Recommends", recommends) && check_program(PROGRAM, "monkeywars.bin") &&
           check_server();
}

static bool verify(const char *apps) {
    if (!unpack())
        return false;
    char record[PATH_ROOM];
    char obsolete[PATH_ROOM];
    Host_Require(Com_Format(record, sizeof record, "/usr/share/%s/monkeywars.json", apps) &&
                     Com_Format(obsolete, sizeof obsolete, "/etc/%s/monkey-wars.json", apps),
                 "the text fits its buffer");
    bool fit = false;
    if (entries(obsolete, &fit) != 0)
        return refuse("obsolete package entry", obsolete);
    if (!check_file(record, "monkeywars.json"))
        return false;
    char path[PATH_ROOM];
    in_work(path, "monkeywars.json");
    FILE *file = fopen(path, "rb");
    Host_Require(file != nullptr, "the declaration opens");
    static char text[COM_JSON_MAX_DOCUMENT_BYTES + 1];
    const size_t length = read_all(file, text, sizeof text);
    if (!valid_record(text, length))
        return refuse("invalid MonkeyWars screencast declaration", record);
    if (!check_contents())
        return false;
    return entries(INSTALLER, &fit) == 0 || check_program(INSTALLER, "MonkeyWarsInstaller.bin");
}

static void clear_work(void) {
    static const char *const names[] = {"data.tar",
                                        "list",
                                        "monkeywars.json",
                                        "monkeywars.desktop",
                                        "launch",
                                        "monkeywars-cover.png",
                                        "monkeywars.bin",
                                        "MonkeyWarsInstaller.bin",
                                        "monkeywars_server.bin",
                                        "needed",
                                        "symbols",
                                        "field"};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++) {
        char path[PATH_ROOM];
        in_work(path, names[i]);
        Host_Require(remove(path) == 0 || errno == ENOENT, path);
    }
}

/** The folder of the declaration, without the space and slashes around it. */
static bool apps_folder(char apps[PATH_ROOM]) {
    static const char around[] = " \t\n\r\f\v/";
    const char *named = getenv("RAGE_SCREENCAST_APPS_DIR");
    if (named == nullptr || *named == '\0')
        named = "games/apps.d";
    named += strspn(named, around);
    size_t length = strlen(named);
    while (length > 0 && strchr(around, named[length - 1]) != nullptr)
        length--;
    Host_Require(length < PATH_ROOM, "the text fits its buffer");
    memcpy(apps, named, length);
    apps[length] = '\0';
    return length > 0;
}

int main(int argc, char **argv) {
    static char apps[PATH_ROOM];
    if (argc < 3 || !apps_folder(apps)) {
        (void)fputs("usage: deb_record CHECKOUT DEB...\n", stderr);
        return 2;
    }
    checkout = argv[1];
    Host_Require(setenv("LC_ALL", "C", 1) == 0, "the C locale");
    const char *base = getenv("TMPDIR");
    Host_Require(Com_Format(work, sizeof work, "%s/deb-record-XXXXXX",
                            base != nullptr && *base != '\0' ? base : "/tmp"),
                 "the text fits its buffer");
    Host_Require(mkdtemp(work) != nullptr, "a work folder");
    bool verified = true;
    for (int i = 2; verified && i < argc; i++) {
        deb = argv[i];
        verified = verify(apps);
        clear_work();
        if (verified)
            (void)printf("Verified %s screencast declaration, desktop launcher, 600x900 cover, "
                         "X11 dialog support and dedicated server\n",
                         deb);
    }
    Host_Require(rmdir(work) == 0, "the work folder is removed");
    return verified ? EXIT_SUCCESS : EXIT_FAILURE;
}
