/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Paths and the command line: the user folders, whole file writes, config path rules, the mod list
 * with its version gate and every command line word. The folders sit below the test's own working
 * directory. */
#include "suite.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "motech/config.h"
#include "motech/engine.h"
#include "motech/fs.h"
#include "motech/status.h"
#include "qcommon/com_json.h"
#include "qcommon/pack_mods.h"
#include "sys/sys_cvars.h"
#include "sys/sys_local.h"
#include "sys/sys_options.h"

/* Each ctest entry runs in the same folder, maybe at once, so each process owns a folder below it.
 */
static char work[64];

static void remove_work(void) {
    const MoTechFs *fs = motech_fs_posix();
    Test_Check(fs->remove_all(fs->self, work) == MOTECH_OK, "the work folder is removed");
}

static void check_join(void) {
    static const char *const cases[][3] = {
        {"d", "a", "d/a"}, {"d/", "a", "d/a"},    {"", "a", "a"},      {"d", "", "d/"},
        {"/", "a", "/a"},  {"d\\", "a", "d\\/a"}, {"d", "/a", "d//a"}, {"d", "a\nb", "d/a\nb"}};
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        char *path = Com_JsonJoin(cases[i][0], cases[i][1]);
        Test_Check(path && !strcmp(path, cases[i][2]), "one separator between the parts");
        Suite_Note(path);
        free(path);
    }
    Test_Check(!Com_JsonJoin(nullptr, "a") && !Com_JsonJoin("a", nullptr), "a missing part");
}

static void check_config_paths(void) {
    char longest[202];
    memset(longest, 'p', sizeof longest);
    longest[200] = '\0';
    Test_Check(motech_config_path_valid(longest), "200 bytes");
    longest[200] = 'p';
    longest[201] = '\0';
    Test_Check(!motech_config_path_valid(longest), "201 bytes");
    static const char *const refused[] = {"",         "/a.cfg",   "../a.cfg", "a/../b.cfg",
                                          "a\\b.cfg", "a\nb.cfg", "a\x1f.cfg"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        Test_Check(!motech_config_path_valid(refused[i]),
                   "a path that leaves the folder or hides bytes");
    Test_Check(motech_config_path_valid("sub/my caf\xc3\xa9 \"1\".cfg"),
               "spaces, quotes and non-ASCII");

    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    MoTechConfig *config = motech_config_create(console, cvars, work);
    Test_Check(config != nullptr, "config");
    static const char *const extensions[] = {".cfg", "a.CFG", "a.cfg.bak", "acfg", "a.cfg/"};
    for (size_t i = 0; i < sizeof extensions / sizeof *extensions; ++i)
        Test_Check(motech_config_save(config, extensions[i]) == MOTECH_ERR_INVALID,
                   "only a named .cfg is saved");
    motech_config_destroy(config);
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
}

static void set_env(const char *name, const char *value) {
    SDL_Environment *environment = SDL_GetEnvironment();
    Test_Check(value ? SDL_SetEnvironmentVariable(environment, name, value, true)
                     : SDL_UnsetEnvironmentVariable(environment, name),
               "environment");
}

/* Both folders, checked against root and recorded below the work folder so the absolute prefix
 * stays out. */
static void expect_folders(const char *root) {
    char config[SYS_PATH_SIZE];
    (void)snprintf(config, sizeof config, "%s/config", root);
    const char *data = Sys_UserPath(SYS_PATH_DATA);
    const char *settings = Sys_UserPath(SYS_PATH_CONFIG);
    Test_Check(data && settings && !strcmp(data, root) && !strcmp(settings, config),
               "the user folders");
}

static void check_user_folders(void) {
    char cwd[1024];
    Test_Check(getcwd(cwd, sizeof cwd) != nullptr, "working directory");
    char root[SYS_PATH_SIZE], expected[SYS_PATH_SIZE];
    (void)snprintf(root, sizeof root, "%s/launcher\\/\\", work);
    (void)snprintf(expected, sizeof expected, "%s/launcher", work);
    set_env("RECOMPLAUNCHER_DATA", root);
    Test_Check(Sys_PathsInit("text-suite"), "a launcher folder");
    expect_folders(expected);
    Suite_Note(Sys_UserPath(SYS_PATH_CONFIG));

    set_env("RECOMPLAUNCHER_DATA", "");
    (void)snprintf(root, sizeof root, "%s/%s/xdg", cwd, work);
    set_env("XDG_DATA_HOME", root);
    Test_Check(Sys_PathsInit("text-suite"), "an empty launcher folder is no folder");
    (void)snprintf(expected, sizeof expected, "%s/text-suite", root);
    expect_folders(expected);

    set_env("RECOMPLAUNCHER_DATA", nullptr);
    set_env("XDG_DATA_HOME", "relative");
    (void)snprintf(root, sizeof root, "%s/%s/home", cwd, work);
    set_env("HOME", root);
    Test_Check(Sys_PathsInit("text-suite"), "a relative XDG folder is passed over");
    (void)snprintf(expected, sizeof expected, "%s/.local/share/text-suite", root);
    expect_folders(expected);

    set_env("HOME", "relative");
    Test_Check(!Sys_PathsInit("text-suite") && !Sys_UserPath(SYS_PATH_DATA),
               "a relative home is refused");
    set_env("HOME", nullptr);
    Test_Check(!Sys_PathsInit("text-suite") && !Sys_UserPath(SYS_PATH_CONFIG), "no home");

    static char long_id[SYS_PATH_SIZE + 1];
    memset(long_id, 'i', sizeof long_id - 1);
    set_env("HOME", "/tmp");
    Test_Check(!Sys_PathsInit(long_id) && !Sys_UserPath(SYS_PATH_DATA),
               "a path past the limit is not cut");
    Sys_PathsShutdown();
}

static void write_text(const char *folder, const char *name, const char *text) {
    char path[512];
    const int length = snprintf(path, sizeof path, "%s/%s", folder, name);
    Test_Check(length > 0 && (size_t)length < sizeof path &&
                   Sys_WriteFile(path, text, strlen(text)),
               name);
}

static void check_file_names(void) {
    static const char name[] = "sp ace \"q\" back\\slash caf\xc3\xa9\n.cfg";
    static const char text[] = "seta a \"1\"\r\n\x01\xff";
    write_text(work, name, text);
    char path[512];
    (void)snprintf(path, sizeof path, "%s/%s", work, name);
    size_t size = 0;
    void *back = Sys_LoadFile(path, sizeof text, &size);
    Test_Check(back && size == sizeof text - 1 && !memcmp(back, text, size),
               "the odd name holds the bytes");
    Suite_Record(back, size);
    Sys_Free(back);
    static char too_long[SYS_PATH_SIZE + 8];
    memset(too_long, 'n', sizeof too_long - 1);
    Test_Check(!Sys_WriteFile(too_long, text, sizeof text), "a name past the limit is not cut");
}

static void add_mod(const char *mods, const char *id, const char *json) {
    char folder[256];
    (void)snprintf(folder, sizeof folder, "%s/%s", mods, id);
    Test_Check(Sys_CreateDirectory(folder), id);
    if (json)
        write_text(folder, "mod.json", json);
}

static void check_mods(void) {
    char mods[128];
    (void)snprintf(mods, sizeof mods, "%s/mods", work);
    Test_Check(Sys_CreateDirectory(mods), "mods");
    add_mod(mods, "plain", nullptr);
    add_mod(mods, "named", "{\"version\":\"1.1\",\"name\":\"A \\\"quoted\\\" \\\\ name\"}");
    add_mod(mods, "unnamed", "\xef\xbb\xbf{\"version\":\"1.1\"}");
    static const struct {
        const char *id, *json;
    } refused[] = {
        {"v-old", "{\"version\":\"1.0\"}"},
        {"v-longer", "{\"version\":\"1.10\"}"},
        {"v-blank", "{\"version\":\"1.1 \"}"},
        {"v-nul", "{\"version\":\"1.1\\u0000\"}"},
        {"v-number", "{\"version\":1.1}"},
        {"v-missing", "{\"name\":\"x\"}"},
        {"v-array", "[\"1.1\"]"},
        {"v-empty", ""},
        {"n-empty", "{\"version\":\"1.1\",\"name\":\"\"}"},
        {"n-line", "{\"version\":\"1.1\",\"name\":\"a\\nb\"}"},
        {"n-wide", "{\"version\":\"1.1\",\"name\":\"caf\\u00e9\"}"},
        {"n-number", "{\"version\":\"1.1\",\"name\":7}"},
        {"Upper", nullptr},
        {"dot.ted", nullptr},
    };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        add_mod(mods, refused[i].id, refused[i].json);
    write_text(mods, "file", "not a folder");

    Test_Check(Mods_Open(work, "named", nullptr) == MOTECH_OK, "the list opens");
    static const char *const ids[] = {"", "named", "plain", "unnamed"};
    static const char *const names[] = {"Vanilla", "A \"quoted\" \\ name", "plain", "unnamed"};
    Test_Check(Mods_Count() == 4 && Mods_Current() == 1, "only good folders are listed");
    for (int i = 0; i < Mods_Count(); ++i) {
        Test_Check(!strcmp(Mods_Id(i), ids[i]) && !strcmp(Mods_Name(i), names[i]), "sorted by id");
        Suite_Note(Mods_Id(i));
        Suite_Note(Mods_Name(i));
    }
    Test_Check(!Mods_Id(-1) && !Mods_Name(Mods_Count()), "outside the list");
    Test_Check(Mods_Follow("Upper") == MOTECH_ERR_NOT_FOUND && Mods_Current() == 1,
               "a left out mod");
    Test_Check(Mods_Follow(nullptr) == MOTECH_OK && Mods_Current() == 0, "back to vanilla");
    Mods_Close();
    Test_Check(Mods_Open(work, "../plain", nullptr) == MOTECH_ERR_NOT_FOUND && !Mods_Count(),
               "no such mod");
    Test_Check(Mods_Open("", nullptr, nullptr) == MOTECH_ERR_INVALID &&
                   Mods_Open(nullptr, nullptr, nullptr) == MOTECH_ERR_INVALID,
               "no user folder");
    static char long_user[5000];
    memset(long_user, 'u', sizeof long_user - 1);
    Test_Check(Mods_Open(long_user, nullptr, nullptr) == MOTECH_ERR_INVALID && !Mods_Count(),
               "a folder past the limit is not cut");
}

static int word_count(char *const *words) {
    int count = 0;
    while (words[count])
        ++count;
    return count;
}

static void record_options(const SysOptions *options) {
    Suite_Note(options->rom);
    Suite_Note(options->user_dir);
    const bool flags[] = {options->portable, options->quit, options->version, options->help,
                          options->demo};
    Suite_Record(flags, sizeof flags);
    for (size_t i = 0; i < options->demo_count; ++i)
        Suite_Note(options->demo_args[i]);
    for (size_t i = 0; i < options->item_count; ++i) {
        Suite_Number(options->items[i].exec);
        Suite_Note(options->items[i].name);
        Suite_Note(options->items[i].value);
    }
}

static bool parse(char **words, SysOptions *options) {
    char error[256];
    Suite_Poison(options, sizeof *options);
    Suite_Poison(error, sizeof error);
    const bool ok = Sys_OptionsParse(word_count(words), words, options, error, sizeof error);
    if (ok)
        record_options(options);
    else
        Suite_Note(error);
    return ok;
}

static void check_words(void) {
    SysOptions options;
    char *all[] = {
        "mw",   "--rom=a=b c.z64", "--user-dir", "-odd \"dir\"", "--portable", "--version", "-h",
        "+set", "net_name",        "",           "+exec",        "--help",     "+demo",     "2",
        "1",    "the pit",         "bloodlust",  "+quit",        nullptr};
    Test_Check(parse(all, &options), "every word");
    Test_Check(!strcmp(options.rom, "a=b c.z64") && !strcmp(options.user_dir, "-odd \"dir\"") &&
                   options.portable && options.version && options.help && options.quit &&
                   options.demo,
               "flags and paths");
    Test_Check(options.item_count == 2 && !options.items[0].value[0] &&
                   !strcmp(options.items[1].name, "--help") &&
                   options.demo_count == SYS_DEMO_ARGS && !strcmp(options.demo_args[2], "the pit"),
               "items take their words whatever they look like");

    char *twice[] = {"mw", "--rom", "a", "--rom=b", "--user-dir=c", "--user-dir", "d", nullptr};
    Test_Check(parse(twice, &options) && !strcmp(options.rom, "b") &&
                   !strcmp(options.user_dir, "d"),
               "the last path wins");

    static char *refused[][9] = {
        {"mw", "--rom"},
        {"mw", "--rom="},
        {"mw", "--user-dir"},
        {"mw", "--user-dir="},
        {"mw", "--romx=a"},
        {"mw", "+set"},
        {"mw", "+set", "name"},
        {"mw", "+exec"},
        {"mw", "+SET", "a", "b"},
        {"mw", "file.z64"},
        {"mw", ""},
        {"mw", "-"},
        {"mw", "--"},
        {"mw", "+demo", "+demo"},
        {"mw", "+demo", "1", "2", "3", "4", "5"},
    };
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        Test_Check(!parse(refused[i], &options), "a refused command line");

    static char program[600];
    memset(program, 'P', sizeof program - 1);
    char *words[] = {program, "--\x01\n\"", nullptr};
    for (size_t capacity = 0; capacity <= 8; ++capacity) {
        char error[32];
        Suite_Poison(error, sizeof error);
        Test_Check(!Sys_OptionsParse(2, words, &options, error, capacity), "unknown option");
        Test_Check(!capacity || strlen(error) == capacity - 1, "the refusal is cut and ends");
        Suite_Untouched(error, capacity, sizeof error, "nothing past the refusal");
    }

    FILE *usage = tmpfile();
    Test_Check(usage != nullptr, "temporary file");
    Sys_OptionsUsage(usage, "mw");
    Test_Check(fseek(usage, 0, SEEK_SET) == 0, "the usage reads from the start");
    static char text[4096];
    const size_t size = fread(text, 1, sizeof text, usage);
    Test_Check(fclose(usage) == 0 && size > 0 && size < sizeof text &&
                   !memcmp(text, "usage: mw ", 10),
               "usage");
    Suite_Record(text, size);
}

/* A run line value lasts for the run: release puts back what was there before the first item. */
static void check_run_values(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "cvars register");
    static char longest[128], too_long[129];
    memset(longest, 'v', sizeof longest - 1);
    memset(too_long, 'v', sizeof too_long - 1);

    SysOptions options;
    char error[256];
    char *good[] = {"mw", "+set", "in_pak1", "first \"q\"", "+set", "IN_PAK1", longest, nullptr};
    Test_Check(parse(good, &options) && Sys_OptionsApply(engine, &options, error, sizeof error),
               "127 bytes are kept for the run");
    Test_Check(!strcmp(Sys_CvarText(cvars, "in_pak1"), longest), "the last item wins");
    Sys_OptionsRelease(cvars);
    Test_Check(!strcmp(Sys_CvarText(cvars, "in_pak1"), ""), "release puts the first value back");

    static char *refused[][5] = {{"mw", "+set", "in_pak1", too_long},
                                 {"mw", "+set", "no_such", "1"},
                                 {"mw", "+set", "", "1"}};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        Suite_Poison(error, sizeof error);
        Test_Check(parse(refused[i], &options) &&
                       !Sys_OptionsApply(engine, &options, error, sizeof error),
                   "a refused item");
        Suite_Note(error);
    }
    Sys_OptionsRelease(cvars);
    motech_engine_destroy(engine);
}

void Suite_Paths(void) {
    (void)snprintf(work, sizeof work, "qcommon_text_work_%ld", (long)getpid());
    remove_work();
    Test_Check(Sys_CreateDirectory(work), "work folder");
    check_join();
    check_config_paths();
    check_user_folders();
    check_file_names();
    check_mods();
    check_words();
    check_run_values();
    remove_work();
}
