/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile input to the mod list (pack_mods.h) over real folders, the MoTech POSIX file system and
 * its mod name rule. The test runs on the main thread, so SDL stores a choice at once. */
#include "motech/fs.h"
#include "motech/status.h"
#include "qcommon/pack_mods.h"
#include "test_check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { PATH_SIZE = 1024, LIMIT = 65536 };

static char root[64] = "pack_mods_edges.XXXXXX";
static char saved[128];
static int saves;
static int trees;

static bool save(const char *game) {
    ++saves;
    (void)snprintf(saved, sizeof saved, "%s", game);
    return true;
}

static void make_dir(const char *path) {
    Test_Check(mkdir(path, 0700) == 0, path);
}

static void write_file(const char *path, const void *bytes, size_t size) {
    FILE *file = fopen(path, "wb");
    Test_Check(file != nullptr, path);
    Test_Check(fwrite(bytes, 1, size, file) == size && fclose(file) == 0, path);
}

/* A fresh user directory with an empty mods folder. */
static void new_user(char user[PATH_SIZE]) {
    char path[PATH_SIZE + 16];
    (void)snprintf(user, PATH_SIZE, "%s/%d", root, trees++);
    make_dir(user);
    (void)snprintf(path, sizeof path, "%s/mods", user);
    make_dir(path);
}

static void add_mod(const char *user, const char *id) {
    char path[PATH_SIZE + 160];
    (void)snprintf(path, sizeof path, "%s/mods/%s", user, id);
    make_dir(path);
}

static void add_json_bytes(const char *user, const char *id, const void *bytes, size_t size) {
    char path[PATH_SIZE + 160];
    add_mod(user, id);
    (void)snprintf(path, sizeof path, "%s/mods/%s/mod.json", user, id);
    write_file(path, bytes, size);
}

static void add_json(const char *user, const char *id, const char *json) {
    add_json_bytes(user, id, json, strlen(json));
}

/* The index of a listed mod, 0 when it is left out. */
static int find(const char *id) {
    for (int i = 1; i < Mods_Count(); ++i)
        if (strcmp(Mods_Id(i), id) == 0)
            return i;
    return 0;
}

static void corrupt_files(void) {
    static const char *const bad[] = {
        "",
        " \n\t",
        "{",
        "{\"version\":\"1.1\"",
        "{\"version\":\"1.1\",}",
        "{\"version\":\"1.1\"}x",
        "{\"version\":\"1.1\"}{}",
        "{version:\"1.1\"}",
        "{'version':'1.1'}",
        "null",
        "\"1.1\"",
        "[{\"version\":\"1.1\"}]",
        "{}",
        "{\"name\":\"No version\"}",
        "{\"version\":1.1}",
        "{\"version\":\"1.10\"}",
        "{\"version\":\" 1.1\"}",
        "{\"Version\":\"1.1\"}",
        "{\"version\":\"1.1\",\"name\":null}",
        "{\"version\":\"1.1\",\"name\":[\"a\"]}",
        "{\"version\":\"1.1\",\"name\":{}}",
        /* control bytes and other text outside printable ASCII, raw and escaped */
        "{\"version\":\"1.1\",\"name\":\"a\tb\"}",
        "{\"version\":\"1.1\",\"name\":\"a\x01\"}",
        "{\"version\":\"1.1\",\"name\":\"a\\u0000b\"}",
        "{\"version\":\"1.1\",\"name\":\"a\\u001b[2J\"}",
        "{\"version\":\"1.1\",\"name\":\"a\\u007f\"}",
        "{\"version\":\"1.1\",\"name\":\"a\\r\"}",
        "{\"version\":\"1.1\",\"name\":\"caf\xc3\xa9\"}",
        "{\"version\":\"1.1\",\"name\":\"\xff\"}",
        "{\"version\":\"1.1\",\"name\":\"\\ud800\"}",
        /* duplicate keys: the last one counts */
        "{\"version\":\"1.1\",\"version\":\"1.0\"}",
        "{\"version\":\"1.1\",\"name\":\"Good\",\"name\":7}",
    };
    enum { BAD = sizeof bad / sizeof *bad };
    char user[PATH_SIZE];
    new_user(user);
    char id[16];
    for (int i = 0; i < BAD; ++i) {
        (void)snprintf(id, sizeof id, "bad%02d", i);
        add_json(user, id, bad[i]);
    }
    static const char nul_tail[] = "{\"version\":\"1.1\"}";
    add_json_bytes(user, "nultail", nul_tail, sizeof nul_tail);
    add_json(user, "good", "{\"version\":\"1.1\",\"name\":\"Good\"}");
    Test_Check(Mods_Open(user, nullptr, save) == MOTECH_OK, "bad mods do not fail the list");
    for (int i = 0; i < BAD; ++i) {
        (void)snprintf(id, sizeof id, "bad%02d", i);
        Test_Check(find(id) == 0, bad[i]);
    }
    Test_Check(Mods_Count() == 2 && find("good") == 1, "only the good mod is listed");
    Test_Check(Mods_Open(user, "bad00", save) == MOTECH_ERR_NOT_FOUND && Mods_Count() == 0,
               "a left out mod cannot be selected");
}

static void accepted_files(void) {
    char user[PATH_SIZE];
    new_user(user);
    add_json(user, "bom", "\xef\xbb\xbf{\"version\":\"1.1\",\"name\":\"Bom\"}");
    add_json(user, "dupname", "{\"version\":\"1.1\",\"name\":\"First\",\"name\":\"Last\"}");
    add_json(user, "dupversion", "{\"version\":\"1.0\",\"version\":\"1.1\"}");
    add_json(user, "extra", "{\"version\":\"1.1\",\"author\":{\"name\":\"x\"},\"list\":[1,null]}");
    add_json(user, "path", "{\"version\":\"1.1\",\"name\":\"..\\\\..\\/etc\"}");
    add_mod(user, "plain");
    Test_Check(Mods_Open(user, "dupname", save) == MOTECH_OK && Mods_Count() == 7, "all listed");
    Test_Check(strcmp(Mods_Name(find("bom")), "Bom") == 0, "a byte order mark is skipped");
    Test_Check(strcmp(Mods_Name(Mods_Current()), "Last") == 0, "the last duplicate key counts");
    Test_Check(strcmp(Mods_Name(find("dupversion")), "dupversion") == 0 &&
                   strcmp(Mods_Name(find("extra")), "extra") == 0 &&
                   strcmp(Mods_Name(find("plain")), "plain") == 0,
               "a mod without a name goes by its id");
    const int path = find("path");
    Test_Check(strcmp(Mods_Name(path), "..\\../etc") == 0, "a display name is only text");
    Mods_Select(path);
    Test_Check(strcmp(saved, "path") == 0 && Mods_Current() == path,
               "the folder id is stored, never the display name");
}

static void size_and_depth(void) {
    static char json[LIMIT + 1];
    static const char head[] = "{\"version\":\"1.1\"}";
    char user[PATH_SIZE];
    new_user(user);
    memset(json, ' ', sizeof json);
    memcpy(json, head, sizeof head - 1);
    add_json_bytes(user, "atlimit", json, LIMIT);
    add_json_bytes(user, "pastlimit", json, LIMIT + 1);

    static const char open[] = "{\"version\":\"1.1\",\"deep\":";
    const size_t depth = 20000;
    memcpy(json, open, sizeof open - 1);
    memset(json + sizeof open - 1, '[', depth);
    memset(json + sizeof open - 1 + depth, ']', depth);
    json[sizeof open - 1 + 2 * depth] = '}';
    add_json_bytes(user, "deep", json, sizeof open + 2 * depth);

    Test_Check(Mods_Open(user, nullptr, save) == MOTECH_OK && Mods_Count() == 2 &&
                   find("atlimit") == 1,
               "a mod.json past the size or depth limit is left out");
}

static void names_and_links(void) {
    char user[PATH_SIZE];
    new_user(user);
    char longest[65];
    char overlong[66];
    memset(longest, 'a', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    memset(overlong, 'b', sizeof overlong - 1);
    overlong[sizeof overlong - 1] = '\0';
    add_mod(user, longest);
    add_mod(user, overlong);
    static const char *const bad[] = {"Upper",     "sp ace", "back\\slash", "..\\up",     "ctl\x01",
                                      "new\nline", "...",    ".hidden",     "caf\xc3\xa9"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        add_mod(user, bad[i]);

    add_json(user, "real", "{\"version\":\"1.1\"}");
    char path[PATH_SIZE + 160];
    (void)snprintf(path, sizeof path, "%s/mods/linkdir", user);
    Test_Check(symlink("real", path) == 0, "a folder link");
    add_mod(user, "linkjson");
    (void)snprintf(path, sizeof path, "%s/mods/linkjson/mod.json", user);
    Test_Check(symlink("../real/mod.json", path) == 0, "a file link");
    add_mod(user, "dirjson");
    (void)snprintf(path, sizeof path, "%s/mods/dirjson/mod.json", user);
    make_dir(path);
    (void)snprintf(path, sizeof path, "%s/mods/file", user);
    write_file(path, "x", 1);

    Test_Check(Mods_Open(user, longest, save) == MOTECH_OK, "a name of 64 bytes");
    Test_Check(Mods_Count() == 3 && find(longest) == 1 && find("real") == 2 && Mods_Current() == 1,
               "bad names, links and odd files are left out");

    static const char *const hostile[] = {
        "..",           ".",     "../real", "..\\real", "real/",
        "real/../real", "/real", "REAL",    "real ",    "linkdir"};
    for (size_t i = 0; i < sizeof hostile / sizeof *hostile; ++i) {
        Test_Check(Mods_Follow(hostile[i]) == MOTECH_ERR_NOT_FOUND && Mods_Current() == 1,
                   "a setting that is no listed id keeps the choice");
        Test_Check(Mods_Open(user, hostile[i], save) == MOTECH_ERR_NOT_FOUND && Mods_Count() == 0,
                   "and opens nothing");
        Test_Check(Mods_Open(user, longest, save) == MOTECH_OK, "open again");
    }
    Test_Check(Mods_Follow(overlong) == MOTECH_ERR_NOT_FOUND, "a name of 65 bytes");
}

/* Several mods made in no order are listed by the byte order of their ids, the same on every open.
 */
static void order(void) {
    static const char *const made[] = {"b",  "a_b", "9", "a",  "_x",  "-x",
                                       "a0", "0",   "z", "aa", "a-b", "10"};
    static const char *const listed[] = {"",    "-x", "0",   "10", "9", "_x", "a",
                                         "a-b", "a0", "a_b", "aa", "b", "z"};
    enum { MADE = sizeof made / sizeof *made };
    char user[PATH_SIZE];
    new_user(user);
    for (int i = 0; i < MADE; ++i) {
        /* Display names run against the ids, so they cannot be what orders the list. */
        char json[64];
        (void)snprintf(json, sizeof json, "{\"version\":\"1.1\",\"name\":\"N%02d\"}", MADE - i);
        add_json(user, made[i], json);
    }
    for (int run = 0; run < 2; ++run) {
        Test_Check(Mods_Open(user, "a0", save) == MOTECH_OK && Mods_Count() == MADE + 1, "open");
        for (int i = 0; i <= MADE; ++i)
            Test_Check(strcmp(Mods_Id(i), listed[i]) == 0, "vanilla first, then by id");
        Test_Check(Mods_Current() == 8, "the selection follows its id");
    }
}

static void missing_folders(void) {
    char user[PATH_SIZE + 16];
    (void)snprintf(user, sizeof user, "%s/nowhere", root);
    Test_Check(Mods_Open(user, "", save) == MOTECH_OK && Mods_Count() == 1, "no user folder");
    make_dir(user);
    Test_Check(Mods_Open(user, "", save) == MOTECH_OK && Mods_Count() == 1, "no mods folder");
    char path[PATH_SIZE + 32];
    (void)snprintf(path, sizeof path, "%s/mods", user);
    write_file(path, "x", 1);
    Test_Check(Mods_Open(user, "", save) == MOTECH_OK && Mods_Count() == 1, "mods is a file");

    const int before = saves;
    Test_Check(Mods_Open(user, "", nullptr) == MOTECH_OK, "open without a save");
    Mods_Select(0);
    Mods_Close();
    Mods_Close();
    Mods_Select(0);
    Test_Check(Mods_Count() == 0 && !Mods_Name(0) && !Mods_Id(0) && !Mods_Saving() &&
                   saves == before,
               "a closed list holds nothing and saves nothing");
}

int main(void) {
    Test_Check(mkdtemp(root) != nullptr, "a work folder");
    corrupt_files();
    accepted_files();
    size_and_depth();
    names_and_links();
    order();
    missing_folders();
    Mods_Close();
    const MoTechFs *fs = motech_fs_posix();
    Test_Check(fs->remove_all(fs->self, root) == MOTECH_OK, "the work folder is removed");
    return 0;
}
