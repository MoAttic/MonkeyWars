/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Setup over an earlier release, its uninstaller entry and its command line. The entry store is a fake, and every folder
 * and OS location is under a fresh folder of the work folder. usage: test_setup_upgrade WORK_DIR */
#include "../test_check.h"
#include "packaging/native/inst_register.h"
#include "packaging/native/inst_setup_cli.h"
#include "packaging/native/inst_shimmy.h"
#include "packaging/native/inst_upgrade.h"
#include "qcommon/com_seat.h"
#include "shimmy/desktop.h"
#include "shimmy/paths.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char root[INST_PATH];

/* The folder <root>/<rel>, in one of a few buffers used in turn. */
static const char *at(const char *rel) {
    static char paths[8][INST_PATH];
    static int next;
    char *out = paths[next++ % 8];
    Test_Check(snprintf(out, INST_PATH, "%s/%s", root, rel) < INST_PATH, "the test path fits");
    return out;
}

static void put(const char *rel, const char *text) {
    char parent[INST_PATH];
    const char *path = at(rel);
    memcpy(parent, path, strlen(path) + 1);
    *strrchr(parent, '/') = '\0';
    Test_Check(shimmy_desktop_mkdir_p(parent, NULL, 0), "the parent folder is made");
    FILE *f = fopen(path, "wb");
    Test_Check(f && fputs(text, f) >= 0 && !fclose(f), "the file is written");
}

static bool has(const char *rel) {
    return !access(at(rel), F_OK);
}

static bool holds(const char *rel, const char *text) {
    char read[64] = {0};
    FILE *f = fopen(at(rel), "rb");
    if (!f)
        return false;
    const size_t got = fread(read, 1, sizeof read - 1, f);
    Test_Check(!fclose(f), "the file closes");
    return got == strlen(text) && !memcmp(read, text, got);
}

/* The fake entry store: one key, its values by name. */
enum { VALUES = 16 };
static struct {
    char key[256];
    char name[VALUES][32];
    char value[VALUES][INST_PATH * 2];
    size_t count;
} entry;

static bool fake_write_text(void *context, const char *key, const char *name, const char *value) {
    (void)context;
    size_t i = 0;
    while (i < entry.count && strcmp(entry.name[i], name) != 0)
        ++i;
    if (i == VALUES)
        return false;
    entry.count += i == entry.count;
    snprintf(entry.key, sizeof entry.key, "%s", key);
    snprintf(entry.name[i], sizeof entry.name[i], "%s", name);
    snprintf(entry.value[i], sizeof entry.value[i], "%s", value);
    return true;
}

static bool fake_write_number(void *context, const char *key, const char *name, uint32_t value) {
    char text[16];
    snprintf(text, sizeof text, "%u", (unsigned)value);
    return fake_write_text(context, key, name, text);
}

static const char *value_of(const char *name) {
    for (size_t i = 0; i < entry.count; ++i)
        if (!strcmp(entry.name[i], name))
            return entry.value[i];
    return "";
}

static bool fake_read_text(void *context, const char *key, const char *name, char *out, size_t capacity) {
    (void)context;
    if (strcmp(key, entry.key) != 0 || !value_of(name)[0])
        return false;
    return snprintf(out, capacity, "%s", value_of(name)) < (int)capacity;
}

static bool fake_remove_key(void *context, const char *key) {
    (void)context;
    if (!strcmp(key, entry.key))
        memset(&entry, 0, sizeof entry);
    return true;
}

static const InstRegistry fake = {.write_text = fake_write_text,
                                  .write_number = fake_write_number,
                                  .read_text = fake_read_text,
                                  .remove_key = fake_remove_key};

static ShimmyGameDescriptor desc;

static int setup(const char *a, const char *b, const char *c, const char *d) {
    const char *words[] = {"MonkeyWars-setup", a, b, c, d};
    static char text[5][INST_PATH];
    char *argv[6] = {0};
    int argc = 0;
    for (; argc < 5 && words[argc]; ++argc) {
        snprintf(text[argc], INST_PATH, "%s", words[argc]);
        argv[argc] = text[argc];
    }
    return inst_setup_main(&desc, argc, argv);
}

/* One canonical pak after an upgrade, and no pak lost. */
static void root_paks(void) {
    char err[512];
    put("paks/program/" INST_UPGRADE_ROOT_PAK, "old card");
    Test_Check(inst_upgrade_carry(at("paks/program"), at("paks/user"), err, sizeof err), err);
    Test_Check(!has("paks/program/" INST_UPGRADE_ROOT_PAK), "the root pak is gone");
    Test_Check(holds("paks/user/saves/" COM_PAK_FIRST, "old card"), "the root pak is the canonical pak");

    put("paks/program/" INST_UPGRADE_ROOT_PAK, "old card");
    put("paks/user/" INST_UPGRADE_ROOT_PAK, "old card");
    Test_Check(inst_upgrade_carry(at("paks/program"), at("paks/user"), err, sizeof err), err);
    Test_Check(!has("paks/program/" INST_UPGRADE_ROOT_PAK) && !has("paks/user/" INST_UPGRADE_ROOT_PAK),
               "a root pak with the bytes of the canonical pak is deleted");
    Test_Check(!has("paks/user/saves/controller-pak.mpk"), "no duplicate is made");

    put("paks/program/" INST_UPGRADE_ROOT_PAK, "other card");
    Test_Check(inst_upgrade_carry(at("paks/program"), at("paks/user"), err, sizeof err), err);
    Test_Check(holds("paks/user/saves/" COM_PAK_FIRST, "old card"), "the canonical pak stays");
    Test_Check(holds("paks/user/saves/controller-pak.mpk", "other card"), "a different card is kept");
    Test_Check(!has("paks/program/" INST_UPGRADE_ROOT_PAK), "and no root pak is left beside it");
}

/* The shader archive an earlier release kept beside the game goes, and nothing else does. */
static void stale_shaders(void) {
    char err[512];
    put("shaders/program/" INST_UPGRADE_STALE_SHADERS, "old shaders");
    put("shaders/program/default.cfg", "keep");
    Test_Check(inst_upgrade_carry(at("shaders/program"), at("shaders/user"), err, sizeof err), err);
    Test_Check(!has("shaders/program/" INST_UPGRADE_STALE_SHADERS), "the stale shader archive is gone");
    Test_Check(holds("shaders/program/default.cfg", "keep"), "other files stay");
    Test_Check(inst_upgrade_carry(at("shaders/program"), at("shaders/user"), err, sizeof err), "a second run is clean");

    put("shaders/program/" INST_UPGRADE_STALE_SHADERS "/held", "x");
    Test_Check(!inst_upgrade_carry(at("shaders/program"), at("shaders/user"), err, sizeof err) &&
                   strstr(err, INST_UPGRADE_STALE_SHADERS),
               "an archive that cannot be deleted is refused by name");
}

static void legacy_base(void) {
    char err[512];
    put("base/program/base/pack.json", "{}");
    put("base/program/base/deep/er/table.bin", "x");
    put("base/program/base/rom.z64", "the cartridge");
    put("base/outside/keep.txt", "keep");
    Test_Check(!symlink(at("base/outside"), at("base/program/base/link")), "a link out of the tree");

    Test_Check(inst_upgrade_remove_base(at("base/program"), at("base/user"), err, sizeof err), err);
    Test_Check(has("base/program/base/pack.json"), "a folder that holds no install keeps its base folder");

    put("base/program/version.txt", "earlier\n");
    Test_Check(inst_upgrade_remove_base(at("base/program"), at("base/user"), err, sizeof err), err);
    Test_Check(!has("base/program/base"), "the old base folder is gone");
    Test_Check(holds("base/user/roms/rom.z64", "the cartridge"), "its cartridge dump moves to the roms folder");
    Test_Check(holds("base/outside/keep.txt", "keep"), "a link is not followed");
}

static void command_line(void) {
    Test_Check(setup("--silent", "--bogus", NULL, NULL) == 2, "an unknown argument is refused");
    Test_Check(setup("--install-dir", "/tmp/x", NULL, NULL) == 2, "a folder without a mode is refused");
    Test_Check(setup("--silent", "--install-dir", "relative", NULL) == 2, "a relative folder is refused");
    Test_Check(!entry.count, "a refused command installs nothing");
}

/* Silent upgrade, then the silent uninstall that names no folder. */
static void install_and_uninstall(void) {
    char program[INST_PATH];
    snprintf(program, sizeof program, "%s", at("life/program"));
    put("life/program/version.txt", "earlier\n");
    put("life/program/" INST_UPGRADE_ROOT_PAK, "the player's card");
    put("life/program/base/pack.json", "{}");
    put("life/program/" INST_UPGRADE_STALE_SHADERS, "old shaders");

    Test_Check(setup("--silent", "--install-dir", program, NULL) == 0, "the silent install succeeds");
    Test_Check(has("life/program/monkeywars"), "the game is installed");
    Test_Check(!has("life/program/base") && !has("life/program/" INST_UPGRADE_ROOT_PAK), "the earlier files are gone");
    Test_Check(!has("life/program/" INST_UPGRADE_STALE_SHADERS), "with the stale shader archive");
    Test_Check(holds("home/share/monkeywars/saves/" COM_PAK_FIRST, "the player's card"), "one canonical pak");

    struct stat st;
    Test_Check(!stat(at("life/program/" INST_REGISTER_UNINSTALLER), &st) && st.st_size > 0, "the uninstaller is written");
    Test_Check(!strcmp(entry.key, INST_REGISTER_KEY_PREFIX "monkeywars"), "the entry is per user, under the game id");
    Test_Check(!strcmp(value_of("InstallLocation"), program), "the entry names the folder");
    Test_Check(strstr(value_of("UninstallString"), INST_REGISTER_UNINSTALLER "\" --uninstall") != NULL,
               "the entry runs the uninstaller");
    Test_Check(strstr(value_of("QuietUninstallString"), "--silent --keep-user-data") != NULL, "and quietly");
    Test_Check(!strcmp(value_of("DisplayVersion"), desc.version) && value_of("DisplayName")[0], "Settings can list it");

    Test_Check(setup("--uninstall", "--keep-user-data", "--silent", NULL) == 0, "uninstall finds the install");
    Test_Check(!has("life/program/monkeywars") && !has("life/program/" INST_REGISTER_UNINSTALLER), "the program goes");
    Test_Check(holds("home/share/monkeywars/saves/" COM_PAK_FIRST, "the player's card"), "user data stays");
    Test_Check(!entry.count, "the entry goes with the program");

    Test_Check(setup("--keep-user-data", "--silent", NULL, NULL) == 1, "with nothing installed it fails");
    Test_Check(setup("--keep-user-data", "--silent", "--install-dir", program) == 1, "so does a folder with no install");
}

/* A game file beside the running program, as in a build or download folder, is not an install to remove. */
static void game_file_beside_setup(const char *program) {
    char beside[INST_PATH];
    Test_Check(shimmy_paths_binary_dir(beside, sizeof beside), "the folder of the test program");
    const size_t length = strlen(beside);
    Test_Check(snprintf(beside + length, sizeof beside - length, "/%s", desc.executable_name) > 0, "its game path");
    Test_Check(access(beside, F_OK), "no game file stands there yet");
    FILE *f = fopen(beside, "wb");
    Test_Check(f && !fclose(f), "a game file beside the program");
    const int code = setup("--keep-user-data", "--silent", NULL, NULL);
    const bool stays = !access(beside, F_OK);
    Test_Check(!remove(beside) || !stays, "the test removes its file");
    Test_Check(code == 1 && stays, program);
}

static void portable_and_default(void) {
    char program[INST_PATH];
    snprintf(program, sizeof program, "%s", at("portable/program"));
    Test_Check(setup("--silent", "--portable", "--install-dir", program) == 0, "a Portable silent install succeeds");
    Test_Check(has("portable/program/portable.txt") && has("portable/program/" INST_REGISTER_UNINSTALLER),
               "it is Portable and holds its uninstaller");
    Test_Check(!entry.count, "a Portable install writes no entry");

    Test_Check(setup("--silent", NULL, NULL, NULL) == 0, "a silent install needs no folder");
    Test_Check(has("home/share/monkeywars/monkeywars") && entry.count, "it takes the default folder");
    Test_Check(setup("--remove-everything", "--silent", NULL, NULL) == 0, "the registered install is removed");
    Test_Check(!has("home/share/monkeywars/monkeywars") && !entry.count, "with its entry");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_setup_upgrade WORK_DIR");
    Test_Check(shimmy_desktop_mkdir_p(argv[1], NULL, 0), "the work folder");
    Test_Check(snprintf(root, sizeof root, "%s/run.XXXXXX", argv[1]) < (int)sizeof root && mkdtemp(root), "a fresh folder");
    Test_Check(!setenv("HOME", at("home"), 1) && !setenv("XDG_DATA_HOME", at("home/share"), 1) &&
                   !setenv("XDG_STATE_HOME", at("home/state"), 1) && !unsetenv("RECOMPLAUNCHER_DATA"),
               "profile folders in the work folder");
    Test_Check(shimmy_desktop_mkdir_p(at("home/share"), NULL, 0), "the data home");

    static const uint8_t game[] = "not a real program", defaults[] = "set x 1\n";
    static const InstShimmyPayload payload = {
        .game = game, .game_size = sizeof game - 1, .defaults = defaults, .defaults_size = sizeof defaults - 1};
    desc = *inst_shimmy_game();
    inst_shimmy_setup(&desc, &payload);
    inst_register_use(&fake);

    root_paks();
    stale_shaders();
    legacy_base();
    command_line();
    install_and_uninstall();
    game_file_beside_setup("a folder with only a game file is left alone");
    portable_and_default();
    return 0;
}
