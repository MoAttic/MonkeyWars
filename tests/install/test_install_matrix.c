/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The life of an install, for every way to get the game and both choices of the uninstaller: a first install, the same one
 * again, an upgrade, an uninstall and a new install. The ROMs of the player are never lost on the way, and the game makes its pack
 * again from them when the uninstall took it. usage: test_install_matrix WORK_DIR
 *
 * The setup, the uninstaller and the ROM inbox are the real ones. A short text stands for each ROM, and the import writes a made pack.
 */
#include <stdio.h>
#include <string.h>

#include "motech/fs.h"
#include "motech/status.h"
#include "packaging/native/inst_inbox.h"
#include "packaging/native/inst_portable.h"
#include "packaging/native/inst_shimmy.h"
#include "packaging/native/tests/pack_made.h"
#include "shimmy/desktop.h"
#include "shimmy/uninstall.h"
#include "shimmy/wizard.h"
#include "test_check.h"
#include "test_text.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

/** The ways a player gets the game. */
typedef enum { WAY_ARCHIVE, WAY_ARCHIVE_MARKED, WAY_SETUP_PORTABLE, WAY_SETUP, WAYS } Way;
static const char *const k_ways[WAYS] = {"archive", "archive-marked", "setup-portable", "setup"};
static const char *const k_choices[] = {[SHIMMY_UNINSTALL_KEEP_USER_DATA] = "keep", [SHIMMY_UNINSTALL_REMOVE_EVERYTHING] = "remove"};

/** What the player keeps in roms/: every ending that the inbox or ADD CONTENT lists, in any case. */
static const char *const k_roms[] = {
    "roms/rage.z64", "roms/swapped.v64", "roms/Little.N64", "roms/cart.rom",  "roms/track.bin", "roms/disc.chd",
    "roms/zipped.zip", "roms/Upper.ZIP", "roms/packed.7z",  "roms/packed.rar", "roms/old/a.z64", "roms/old/b.zip",
};
/** What a play leaves beside them. An uninstall that keeps the user data keeps these. */
static const char *const k_data[] = {"saves/slot1.mpk", "config/config.cfg", "packs/turok1/turok1.rompack", "mods/mine/mod.json"};

static char s_install[INST_PATH], s_home[INST_PATH], s_user[INST_PATH];
static int s_extractions;

/* ---- files ---- */

static const char *at(const char *dir, const char *rel) {
    enum { PATHS = 4 };
    static char path[PATHS][INST_PATH];
    static unsigned next;
    char *out = path[next++ % PATHS];
    Test_Text(out, INST_PATH, "%s/%s", dir, rel);
    return out;
}

/** Writes a file whose text is its own name. */
static void put(const char *dir, const char *rel) {
    Test_Check(motech_fs_write_file(motech_fs_host(), dir, rel, rel, strlen(rel)) == MOTECH_OK, rel);
}

static bool holds(const char *path, const char *text) {
    char got[128] = "";
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    got[fread(got, 1, sizeof got - 1u, file)] = '\0';
    Test_Close(file);
    return !strcmp(got, text);
}

static bool there(const char *path) {
    return motech_fs_host()->kind(motech_fs_host()->self, path) != MOTECH_FS_MISSING;
}

/* ---- the import ---- */

/** Knows the first ROM alone. */
static bool identify(const char *path, void **media, char *edition, size_t edition_cap, char *label, size_t label_cap, char *err,
                     size_t err_cap, void *ctx) {
    (void)media, (void)ctx;
    Test_Text(edition, edition_cap, "us-rev1");
    Test_Text(label, label_cap, "USA");
    Test_Text(err, err_cap, "no ROM of the game");
    return holds(path, k_roms[0]);
}

static int extract(const void *media, const char *user, InstImportProgressFn progress, void *progress_ctx, char *out, size_t out_cap,
                   char *err, size_t err_cap, void *ctx) {
    (void)media, (void)progress, (void)progress_ctx, (void)err, (void)err_cap, (void)ctx;
    char path[INST_PATH];
    pack_made(user, "us-rev1", PACK_US_REV1, nullptr, nullptr, 0);
    pack_made_path(path, user, "us-rev1");
    Test_Text(out, out_cap, "%s", path);
    ++s_extractions;
    return 0;
}

/** One start of the game: the ROM inbox runs, and then the pack is there. Returns how many packs the start made. */
static int start(const char *version) {
    static InstInboxResult result;
    InstPackImporter importer = inst_ragewars_importer(&inst_game);
    importer.identify = identify;
    importer.extract_pk3 = extract;
    importer.finish = nullptr;
    importer.version = version;
    const int before = s_extractions;
    Test_Check(inst_inbox_process(s_user, nullptr, &importer, 1, nullptr, nullptr, &result) == 0, result.error);
    char pack[INST_PATH];
    pack_made_path(pack, s_user, "us-rev1");
    Test_Check(there(pack), "the game has its pack after the start");
    Test_Check(!inst_inbox_has_pending(s_user, nullptr, &importer, 1), "the next start reads no ROM");
    return s_extractions - before;
}

/* ---- the installs ---- */

static ShimmyPathEnv path_env(void) {
    return (ShimmyPathEnv){.home = s_home, .local_app_data = s_home};
}

/** Unpacks the files of the portable archive. */
static void unpack(const char *version, bool marked) {
    static const char *const files[] = {"default.cfg", "VERSION", "recomplauncher.json"};
    Test_Check(motech_fs_write_file(motech_fs_host(), s_install, inst_game.game, version, strlen(version)) == MOTECH_OK, "the game");
    for (size_t i = 0; i < COUNT(files); ++i)
        put(s_install, files[i]);
    if (marked)
        put(s_install, INST_PORTABLE_MARKER);
}

/** Runs the setup to its end. */
static void set_up(ShimmyGameDescriptor *desc, bool portable, ShimmyVersionRelation relation) {
    const uint8_t *game = (const uint8_t *)desc->version;
    const size_t size = strlen(desc->version);
    const InstShimmyPayload payload = {.game = game, .game_size = size, .defaults = game, .defaults_size = size};
    ShimmyWizardState state;
    inst_shimmy_setup(desc, &payload);
    shimmy_wizard_init(&state, desc);
    shimmy_wizard_set_destination(&state, s_install);
    Test_Check(state.version_summary.relation == relation, "the setup says what the install does");
    state.portable_mode = portable;
    state.create_desktop_shortcut = state.create_menu_shortcut = false;
    Test_Check(shimmy_wizard_execute_install(&state, nullptr, nullptr), state.error_message);
    shimmy_wizard_destroy(&state);
}

/** Puts a version of the game into the install folder and finds the user folder that it plays from. */
static void lay(Way way, const char *version, ShimmyVersionRelation relation) {
    const bool portable = way == WAY_ARCHIVE_MARKED || way == WAY_SETUP_PORTABLE;
    ShimmyGameDescriptor desc;
    inst_shimmy_describe(&inst_game, version, &desc);
    if (way == WAY_ARCHIVE || way == WAY_ARCHIVE_MARKED)
        unpack(version, portable);
    else
        set_up(&desc, portable, relation);

    char err[512] = "", game[INST_PATH];
    Test_Check(shimmy_desktop_clean_binary_path(&desc, s_install, game, sizeof game) && holds(game, version), "this version is installed");
    const ShimmyPathEnv env = path_env();
    ShimmyPaths paths;
    Test_Check(shimmy_paths_resolve_with(&desc, s_install, &env, &paths, err, sizeof err), err);
    Test_Text(s_user, sizeof s_user, "%s", paths.user_dir);
    Test_Check((paths.mode == SHIMMY_INSTALL_PORTABLE) == portable, "the mode is the one that was asked for");
    Test_Check(inst_portable_requested(s_install, false) == portable, "and the game reads the same one");
    Test_Check(!strncmp(s_user, s_install, strlen(s_install)) == portable, "a portable game alone keeps its data beside it");
}

static void uninstall(ShimmyUninstallChoice choice) {
    ShimmyGameDescriptor desc;
    inst_shimmy_describe(&inst_game, "1.1.0", &desc);
    const ShimmyUninstallEnv env = {.path_env = path_env(), .windows_desktop_dir = s_home, .windows_programs_dir = s_home};
    char err[512] = "", game[INST_PATH];
    ShimmyPaths paths;
    static ShimmyUninstallPlan plan;
    ShimmyUninstallResult result;
    Test_Check(shimmy_paths_resolve_with(&desc, s_install, &env.path_env, &paths, err, sizeof err), err);
    Test_Check(shimmy_uninstall_plan(&desc, &paths, choice, &env, &plan, err, sizeof err), err);
    Test_Check(shimmy_uninstall_execute(&plan, &result) && result.failed == 0, result.first_error);
    Test_Check(shimmy_desktop_clean_binary_path(&desc, s_install, game, sizeof game) && !there(game), "the game is gone");
}

/* ---- the player ---- */

static void roms_stay(const char *user) {
    for (size_t i = 0; i < COUNT(k_roms); ++i)
        Test_Check(holds(at(user, k_roms[i]), k_roms[i]), k_roms[i]);
}

static void data_stays(const char *user) {
    for (size_t i = 0; i < COUNT(k_data); ++i)
        Test_Check(holds(at(user, k_data[i]), k_data[i]), k_data[i]);
}

/** The player puts ROMs in and plays. */
static void play(void) {
    Test_Check(!inst_user_prepare(s_user), "the user folder is made");
    for (size_t i = 0; i < COUNT(k_roms); ++i)
        put(s_user, k_roms[i]);
    for (size_t i = 0; i < COUNT(k_data); ++i)
        put(s_user, k_data[i]);
}

static void new_player(const char *work, const char *name, const char *more) {
    char root[INST_PATH];
    (void)fprintf(stderr, "install matrix: %s, %s\n", name, more);
    Test_Text(root, sizeof root, "%s/%s-%s", work, name, more);
    Test_Check(motech_fs_host()->remove_all(motech_fs_host()->self, root) == MOTECH_OK, "the folder of the row is empty");
    Test_Text(s_install, sizeof s_install, "%s/game", root);
    Test_Text(s_home, sizeof s_home, "%s/home", root);
    Test_Check(motech_fs_mkdirs(motech_fs_host(), s_home) == MOTECH_OK, "the home folder");
}

/* ---- the matrix ---- */

/** One row: a way to get the game and a choice of the uninstaller. */
static void live(const char *work, Way way, ShimmyUninstallChoice choice) {
    const bool keep = choice == SHIMMY_UNINSTALL_KEEP_USER_DATA;
    char user[INST_PATH];
    new_player(work, k_ways[way], k_choices[choice]);

    lay(way, "1.0.0", SHIMMY_VER_FRESH);
    Test_Text(user, sizeof user, "%s", s_user);
    play();
    Test_Check(start("1.0.0") == 1, "the first start makes the pack");

    lay(way, "1.0.0", SHIMMY_VER_SAME);
    Test_Check(!strcmp(user, s_user) && start("1.0.0") == 0, "the same version again changes nothing");
    lay(way, "1.1.0", SHIMMY_VER_UPGRADE);
    Test_Check(!strcmp(user, s_user) && start("1.1.0") == 0, "an upgrade plays the pack that is there");
    roms_stay(user);
    data_stays(user);

    uninstall(choice);
    roms_stay(user);
    if (keep)
        data_stays(user);
    for (size_t i = 0; !keep && i < COUNT(k_data); ++i)
        Test_Check(!there(at(user, k_data[i])), "Remove Everything takes the rest");

    lay(way, "1.1.0", SHIMMY_VER_FRESH);
    Test_Check(!strcmp(user, s_user) && start("1.1.0") == (keep ? 0 : 1), "a new install finds the ROMs, and its pack when it was kept");
    roms_stay(user);
}

/** A portable game that the setup turns into a standard one leaves its data beside the game and says so. Keep User Data keeps it. */
static void leave_portable(const char *work, Way from) {
    char beside[INST_PATH];
    new_player(work, k_ways[from], "then-setup");
    lay(from, "1.0.0", SHIMMY_VER_FRESH);
    Test_Text(beside, sizeof beside, "%s", s_user);
    play();
    lay(WAY_SETUP, "1.1.0", from == WAY_SETUP_PORTABLE ? SHIMMY_VER_UPGRADE : SHIMMY_VER_FRESH);
    Test_Check(strcmp(beside, s_user) != 0, "the game plays from the user folder of the system now");
    play();
    uninstall(SHIMMY_UNINSTALL_KEEP_USER_DATA);
    roms_stay(s_user);
    data_stays(s_user);
    roms_stay(beside);
    data_stays(beside);
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "usage: test_install_matrix WORK_DIR");
    for (int way = 0; way < WAYS; ++way) {
        live(argv[1], (Way)way, SHIMMY_UNINSTALL_KEEP_USER_DATA);
        live(argv[1], (Way)way, SHIMMY_UNINSTALL_REMOVE_EVERYTHING);
    }
    leave_portable(argv[1], WAY_ARCHIVE_MARKED);
    leave_portable(argv[1], WAY_SETUP_PORTABLE);
    puts("install matrix: ok");
    return 0;
}
