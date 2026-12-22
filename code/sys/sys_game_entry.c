/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file
 * The MonkeyWars composition root. It reads the command line, finds the user folder and the game data, creates the one
 * MoTech engine, registers the five plugins (Pack, Renderer, Input, Audio, GameMod), boots, runs the frame loop and
 * shuts everything down in reverse order.
 */
#include <SDL3/SDL_filesystem.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_stdinc.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_plugin.h"
#include "assets/pack_texture.h"
#include "audio/s_events.h"
#include "audio/s_plugin.h"
#include "client/cl_runner.h"
#include "client/cl_runner_match.h"
#include "client/cl_runner_rig.h"
#include "client/cl_update_check.h"
#include "debug/dbg_public.h"
#include "game/g_public.h"
#include "game/include/PORT/AWARDS.H"
#include "game/include/ONSCRN/HUD_DRAW.H"
#include "game/include/PORT/CHEATS.H"
#include "game/include/RENDER/GEOMETRY_MODEL.H"
#include "game/include/SCENE/LEVEL_SECTIONS.H"
#include "input/in_keymap.h"
#include "input/in_plugin.h"
#include "input/in_script.h"
#include "motech/config.h"
#include "motech/engine.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_portable.h"
#include "packaging/native/inst_shimmy.h"
#include "qcommon/com_threads.h"
#include "renderer/r_model.h"
#include "renderer/r_plugin.h"
#include "sys_commands.h"
#include "sys_crash.h"
#include "sys_cvars.h"
#include "sys_engine.h"
#include "sys_frame.h"
#include "sys_options.h"
#include "sys_process.h"
#include "sys_public.h"
#include "ui/mwui_theme.h"
#include "ui/screens/options_rows.h"
#include "ui/ui_boot.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

#if !defined(__ANDROID__)
#include "shimmy/uninstall.h"
#endif

/* The process exit codes: 3 is game data missing or a ROM refused, 4 is a broken install. */
enum { EXIT_RUNTIME = 1, EXIT_USAGE = 2, EXIT_USER = 3, EXIT_PROGRAM_TREE = 4 };

static MoTechEngine *engine;
static MoTechVfs *vfs;
static char user_dir[INST_PATH];

/**
 * Registers every cvar the game names before config.cfg, default.cfg or a +set line is read: the options table and the
 * update check pair.
 *
 * @param registry Registry owned by the engine.
 * @return True when every cvar registered.
 */
static bool register_all_cvars(MoTechCvarRegistry *registry) {
    if (Sys_CvarsRegister(registry) != MOTECH_OK)
        return false;
    if (!Update_Register(registry)) {
        fprintf(stderr, "cvars: cannot register the update check cvars\n");
        return false;
    }
    return true;
}

/**
 * Prints a message on stderr and, when dialogs are allowed, in a message box.
 *
 * @param dialogs True to open a message box.
 * @param error True for an error box, false for an information box.
 * @param title Box title and first stderr line.
 * @param text Message text.
 */
static void message(bool dialogs, bool error, const char *title, const char *text) {
    fprintf(stderr, "%s\n%s\n", title, text);
    fflush(stderr);
    if (dialogs)
        (void)SDL_ShowSimpleMessageBox(error ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION, title, text, nullptr);
}

/**
 * Tells the player the game could not start.
 *
 * @param headless True when no dialog may open.
 * @param detail The cause.
 * @param user The user folder, or nullptr when it is not known yet.
 */
static void show_startup_error(bool headless, const char *detail, const char *user) {
    if (headless)
        return;
    char text[INST_PATH + 256];
    if (user && user[0])
        snprintf(text, sizeof text,
                 "MonkeyWars could not start (%s).\n\nUser folder: %s\n\nCheck your shortcut arguments or re-run MonkeyWars Setup.",
                 detail, user);
    else
        snprintf(text, sizeof text,
                 "MonkeyWars could not start (%s).\n\nCheck your shortcut arguments or re-run MonkeyWars Setup.", detail);
    (void)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MonkeyWars Startup Error", text, nullptr);
}

/**
 * Prints the version and every supported cartridge dump.
 */
static void print_version(void) {
    printf("%s\n", inst_game.version);
    for (size_t i = 0; i < inst_game.dump_count; ++i) {
        const InstDump *dump = &inst_game.dumps[i];
        if (dump->supported)
            printf("supports %s %s\n", dump->id, dump->label);
    }
}

/**
 * Names the cartridge dumps the game accepts, for the missing data message.
 *
 * @return The label of the one supported dump, or a general phrase when several are supported.
 */
static const char *supported_label(void) {
    const InstDump *first = nullptr;
    size_t count = 0;
    for (size_t i = 0; i < inst_game.dump_count; ++i) {
        if (!inst_game.dumps[i].supported)
            continue;
        if (!first)
            first = &inst_game.dumps[i];
        ++count;
    }
    if (count > 1)
        return "any supported release";
    return first ? first->label : inst_game.dumps[0].label;
}

/**
 * Says the game data is missing, damaged or newer, and how to cure it.
 *
 * @param dialogs True when a message box may open.
 * @param user The user folder.
 * @param assets The failed check.
 * @return EXIT_USER.
 */
static int missing_data(bool dialogs, const char *user, const InstAssets *assets) {
    char title[256], text[2048];
    if (assets->status == INST_ASSETS_NEWER) {
        snprintf(title, sizeof title, "These game files were made by a newer %s", inst_game.product);
        snprintf(text, sizeof text,
                 "The game data in %s/base was made by a newer version of %s. Update %s, or start it with --user-dir to use another folder.",
                 user, inst_game.product, inst_game.product);
    } else if (assets->status == INST_ASSETS_OLDER) {
        snprintf(title, sizeof title, "%s needs your ROM again", inst_game.product);
        snprintf(text, sizeof text,
                 "The game data in %s/base was extracted by an older version of %s. Run %s Setup and choose your ROM file again to extract it fresh, or start %s with: %s --rom /path/to/rom.z64. Your saves and settings are kept.",
                 user, inst_game.product, inst_game.product, inst_game.product, inst_game.game);
    } else if (assets->status == INST_ASSETS_DAMAGED) {
        snprintf(title, sizeof title, "Your extracted game data is damaged");
        snprintf(text, sizeof text,
                 "The game data in %s/base is damaged (%s). Run %s Setup again and choose your ROM files, or start %s with: %s --rom /path/to/rom.z64",
                 user, assets->message, inst_game.product, inst_game.product, inst_game.game);
    } else {
        snprintf(title, sizeof title, "%s needs your game cartridge data", inst_game.product);
        snprintf(text, sizeof text,
                 "%s does not include any game data. Run %s Setup and choose your own dump of %s (%s), or start %s with: %s --rom /path/to/rom.z64",
                 inst_game.product, inst_game.product, inst_game.title, supported_label(), inst_game.product,
                 inst_game.game);
    }
    message(dialogs, true, title, text);
    return EXIT_USER;
}

/**
 * Installs the cartridge dump named by --rom into the user folder, unless the same dump is already extracted.
 *
 * @param options Parsed options.
 * @param user User folder.
 * @param base Program folder.
 * @param assets Receives the check after the extraction.
 * @return 0 on success, EXIT_USER or EXIT_RUNTIME on failure.
 */
static int install_rom(const SysOptions *options, const char *user, const char *base, InstAssets *assets) {
    InstRom rom;
    if (inst_rom_load(&rom, &inst_game, options->rom) != INST_ROM_SUPPORTED) {
        message(!options->no_dialog, true, "Can't use this ROM", rom.message);
        inst_rom_free(&rom);
        return EXIT_USER;
    }
    if (assets->status == INST_ASSETS_OK && !assets->predistributed && !strcmp(assets->dump->sha256, rom.sha256)) {
        inst_rom_free(&rom);
        return 0;
    }
    char err[512] = "";
    const int extracted = inst_assets_extract(&inst_game, user, &rom, nullptr, err, sizeof err);
    inst_rom_free(&rom);
    if (extracted) {
        fprintf(stderr, "%s: %s\n", inst_game.game, extracted > 0 ? "extraction cancelled" : err);
        return extracted > 0 ? EXIT_USER : EXIT_RUNTIME;
    }
    if (inst_assets_check(assets, &inst_game, user, base) != INST_ASSETS_OK) {
        fprintf(stderr, "%s: the extracted game data does not verify: %s\n", inst_game.game, assets->message);
        return EXIT_RUNTIME;
    }
    return 0;
}

#if !defined(__ANDROID__)

/** The crash reporter's folders for this run and the configuration built from them. */
typedef struct EntryCrash {
    ShimmyPaths paths;
    char log_path[INST_PATH];
    Sys_CrashConfig config;
} EntryCrash;

/**
 * Builds the crash reporter configuration: the install mode's crash folder and the session log in the user folder.
 *
 * @param user_option The --user-dir value, or nullptr.
 * @param headless True when no dialog may open.
 * @param crash Receives the configuration.
 * @param err Receives the refusal text.
 * @param err_size Size of the error buffer.
 * @return True when the folders resolved.
 */
static bool crash_config(const char *user_option, bool headless, EntryCrash *crash, char *err, size_t err_size) {
    if (!inst_shimmy_paths(user_option, &crash->paths, err, err_size))
        return false;
    if (snprintf(crash->log_path, sizeof crash->log_path, "%s/logs/%s.log", crash->paths.user_dir, inst_game.game) >=
        (int)sizeof crash->log_path) {
        snprintf(err, err_size, "crash: session log path too long: %.400s", crash->paths.user_dir);
        return false;
    }
    crash->config = (Sys_CrashConfig){
        .game = inst_shimmy_game(),
        .build_commit = inst_game.version,
        .crash_dir = crash->paths.crash_dir,
        .log_path = crash->log_path,
        .headless = headless,
        .show_pending = true,
        .helper = !(user_option && user_option[0]),
    };
    return true;
}

/**
 * Shows the last run's report and captures this one. A second call while installed does nothing.
 *
 * @param user_option The --user-dir value, or nullptr.
 * @param headless True when no dialog may open.
 */
static void install_crash_reporter(const char *user_option, bool headless) {
    static EntryCrash crash;
    char err[512];
    if (Sys_CrashIsInstalled())
        return;
    if (!crash_config(user_option, headless, &crash, err, sizeof err)) {
        fprintf(stderr, "crash: the capture is off: %s\n", err);
        return;
    }
    (void)Sys_CrashInstall(&crash.config);
}

/**
 * Runs Shimmy's uninstaller, except for the deb's folder, which apt owns.
 *
 * @param argc Argument count.
 * @param argv Arguments.
 * @return The exit code when an uninstall ran, or a negative number when this is no uninstall.
 */
static int uninstall_main(int argc, char **argv) {
    ShimmyUninstallArgs args;
    char err[256];
    if (!shimmy_uninstall_parse_args(argc, argv, &args, err, sizeof err) || !args.uninstall)
        return shimmy_uninstall_main(inst_shimmy_game(), argc, argv);
#ifndef _WIN32
    const char *dir = args.install_dir[0] ? args.install_dir : SDL_GetBasePath();
    static const char *const roots[] = {"/usr/", "/bin/", "/sbin/", "/lib/"};
    for (size_t i = 0; dir && i < sizeof roots / sizeof roots[0]; ++i) {
        if (!strncmp(dir, roots[i], strlen(roots[i]))) {
            fprintf(stderr, "uninstall: %s belongs to the system package: run apt remove monkeywars\n", dir);
            return 1;
        }
    }
#endif
    return shimmy_uninstall_main(inst_shimmy_game(), argc, argv);
}

#endif

/**
 * Finds the user folder: --user-dir, the portable folder, RECOMPLAUNCHER_DATA, else the standard folder.
 *
 * @param options Parsed options, the portable folder may change user_dir.
 * @param base Program folder.
 * @param user Receives the user folder.
 * @param capacity Size of the user buffer.
 * @return 0 on success, an exit code otherwise after saying why.
 */
static int resolve_user(SysOptions *options, const char *base, char *user, size_t capacity) {
    static char portable[INST_PATH];
    char error[512];
    const char *launcher = getenv("RECOMPLAUNCHER_DATA");
    /* RECOMPLAUNCHER_DATA keeps priority over a portable.txt marker. Only --portable beats it. */
    const bool launcher_wins = !options->portable && launcher && launcher[0];
    if (!launcher_wins && inst_portable_requested(base, options->portable) &&
        (!options->user_dir || !options->user_dir[0])) {
        if (inst_portable_user_dir(base, portable, sizeof portable)) {
            fprintf(stderr, "%s: portable folder is too long: %s\n", inst_game.game, base);
            return EXIT_RUNTIME;
        }
        options->user_dir = portable;
    }
    if (inst_shimmy_user_dir(options->user_dir, user, capacity, error, sizeof error)) {
        show_startup_error(Sys_CrashDetectHeadless(options->no_dialog, options->offscreen, false), error,
                           options->user_dir);
        fprintf(stderr, "%s: no user folder: %s\n", inst_game.game, error);
        return EXIT_RUNTIME;
    }
    if (inst_user_prepare(user)) {
        char text[512];
        snprintf(text, sizeof text, "cannot create user folder: %s", strerror(errno));
        show_startup_error(Sys_CrashDetectHeadless(options->no_dialog, options->offscreen, false), text, user);
        fprintf(stderr, "%s: cannot create the user folder %s: %s\n", inst_game.game, user, strerror(errno));
        return EXIT_RUNTIME;
    }
    const bool managed = (!options->user_dir || !options->user_dir[0]) && launcher && launcher[0];
    if (managed) {
        char cache_dir[INST_PATH];
        if (snprintf(cache_dir, sizeof cache_dir, "%s/cache", user) < (int)sizeof cache_dir) {
            (void)SDL_setenv_unsafe("MESA_SHADER_CACHE_DIR", cache_dir, 0);
#if defined(__linux__)
            (void)SDL_setenv_unsafe("XDG_CACHE_HOME", cache_dir, 0);
#endif
        }
    }
    return 0;
}

/**
 * Checks the game data of the user folder, extracting a first launch ROM or the --rom dump when asked.
 *
 * @param options Parsed options.
 * @param user User folder.
 * @param base Program folder.
 * @param exit_code Receives the process exit code when the run must end here.
 * @return True when the game data is complete and the run goes on.
 */
static bool prepare_assets(SysOptions *options, const char *user, const char *base, int *exit_code) {
    static InstAssets assets;
    static char auto_rom[INST_PATH];
    InstAssetsStatus status = inst_assets_check(&assets, &inst_game, user, base);
    if (assets.repaired)
        fprintf(stderr, "assets: %s\n", assets.message);
    if (status == INST_ASSETS_IO) {
        fprintf(stderr, "%s: %s/assets: %s\n", inst_game.game, user, assets.message);
        *exit_code = EXIT_RUNTIME;
        return false;
    }
    /* An archive install has no setup to run: a ROM in the program folder is extracted on the first launch. */
    if (!options->rom && status == INST_ASSETS_MISSING && inst_portable_auto_rom(base, false, auto_rom, sizeof auto_rom)) {
        fprintf(stderr, "%s: first launch, extracting %s\n", inst_game.game, auto_rom);
        options->rom = auto_rom;
    }
    if (options->verify_assets) {
        if (status == INST_ASSETS_OK) {
            fprintf(stderr, "assets: ok %s %s\n", assets.dump->id, assets.dir);
            *exit_code = 0;
        } else {
            fprintf(stderr, "assets: %s: %s\n",
                    status == INST_ASSETS_MISSING ? "missing"
                    : status == INST_ASSETS_NEWER ? "made by a newer version"
                    : status == INST_ASSETS_OLDER ? "made by an older version"
                                                  : "Your extracted game data is damaged",
                    assets.message);
            *exit_code = EXIT_USER;
        }
        return false;
    }
    if (options->rom && status != INST_ASSETS_NEWER) {
        const int rc = install_rom(options, user, base, &assets);
        if (rc) {
            *exit_code = rc;
            return false;
        }
        status = assets.status;
    }
    if (status != INST_ASSETS_OK) {
        *exit_code = missing_data(!options->no_dialog, user, &assets);
        return false;
    }
    if (options->extract_only) {
        fprintf(stderr, "assets: ok %s %s\n", assets.dump->id, assets.dir);
        *exit_code = 0;
        return false;
    }
    return true;
}

/**
 * Writes the config text under the user folder. It replaces the config's own writer, which resolves against the working
 * folder.
 *
 * @param user The user folder.
 * @param path Relative file path from writeconfig or a save call.
 * @param text Config text.
 * @param size Byte count of the text.
 * @return MOTECH_OK, or the status of the file write.
 */
static int config_write(void *user, const char *path, const char *text, size_t size) {
    return motech_fs_write_file(motech_engine_fs(engine), user, path, text, size);
}

/**
 * Loads a console script from the user folder for the exec command.
 *
 * @param user The user folder.
 * @param path Relative script path.
 * @param text Receives the heap text, released by the console with free.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a path that leaves the folder, or the status of the read.
 */
static int script_read(void *user, const char *path, char **text) {
    if (!motech_config_path_valid(path))
        return MOTECH_ERR_INVALID;
    char full[INST_PATH + 256];
    if (snprintf(full, sizeof full, "%s/%s", (const char *)user, path) >= (int)sizeof full)
        return MOTECH_ERR_INVALID;
    const MoTechFs *fs = motech_engine_fs(engine);
    void *data;
    size_t size;
    const int status = fs->read(fs->self, full, 1u << 20, &data, &size);
    if (status == MOTECH_OK)
        *text = data;
    return status;
}

/**
 * Runs config.cfg from the user folder once, before the plugins register, so fs_game and the other archived cvars are
 * known when the packs mount. A missing file is the first run and is no error.
 *
 * @return MOTECH_OK, or the status of the read or of the script.
 */
static int config_load(void) {
    const MoTechFs *fs = motech_engine_fs(engine);
    char path[INST_PATH + 32];
    snprintf(path, sizeof path, "%s/%s", user_dir, SYS_CONFIG_FILE);
    if (fs->kind(fs->self, path) == MOTECH_FS_MISSING)
        return MOTECH_OK;
    void *text;
    size_t size;
    int status = fs->read(fs->self, path, 1u << 20, &text, &size);
    if (status != MOTECH_OK) {
        fprintf(stderr, "config: cannot read %s: %s\n", path, motech_status_name(status));
        return status;
    }
    status = motech_config_load_text(motech_engine_config(engine), text);
    free(text);
    if (status != MOTECH_OK)
        fprintf(stderr, "config: %s did not run: %s\n", path, motech_status_name(status));
    return status;
}

/**
 * Starts a match the console asked for: the game's loader takes it from the main menu.
 *
 * @param context Unused.
 * @param spec The validated match.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the match was queued.
 */
static bool console_start_match(void *context, const Com_MatchSpec *spec, char *error, size_t capacity) {
    (void)context;
    if (!Runner_RequestMatch(spec, error, capacity))
        return false;
    char line[256], seed[256];
    if (!Com_MatchSpecFormat(spec, seed, sizeof seed))
        seed[0] = '\0';
    MoTechConsole *console = motech_engine_console(engine);
    snprintf(line, sizeof line, "%s queued: %.200s", spec->players ? "match" : "demo", seed);
    motech_console_print(console, line);
    motech_console_print(console, spec->players ? "It starts when the game is on the main menu."
                                               : "It starts when the game is on the main menu or Press Any Button.");
    return true;
}

/**
 * Reads whether a profile slot is in use.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @return True when the slot is in use.
 */
static bool award_present(void *context, int profile) {
    (void)context;
    return Award_Present(profile) != 0;
}

/**
 * Reads one award bit.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @param bank Award bank.
 * @param index Award number.
 * @return True when the award is held.
 */
static bool award_get(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    return Award_Get(profile, (int)bank, index) != 0;
}

/**
 * Writes one award bit.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @param bank Award bank.
 * @param index Award number.
 * @param on True to grant, false to revoke.
 */
static void award_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    Award_Set(profile, (int)bank, index, on);
}

/**
 * Loads one material image of the model renderer from the mounted pack. A missing or wrong image is named on stderr,
 * and the model that asked for it is refused.
 *
 * @param user The mounted virtual file system.
 * @param path Pack path of the image.
 * @param out Receives the decoded image.
 * @return MOTECH_OK, or the status of the refused load.
 */
static int model_image_load(void *user, const char *path, Pack_Image *out) {
    const int status = Pack_ImageLoad(user, path, out);
    if (status != MOTECH_OK)
        fprintf(stderr, "models: the image %s did not load: %s\n", path, motech_status_name(status));
    return status;
}

/**
 * Releases the pixels of an image model_image_load decoded.
 *
 * @param user Unused.
 * @param image The image to release, which must hold pixels.
 */
static void model_image_release(void *user, Pack_Image *image) {
    (void)user;
    if (!image->rgba) {
        fprintf(stderr, "models: an image with no pixels was released\n");
        return;
    }
    Pack_ImageFree(image);
}

static bool assets_bound;
static bool audio_open;
static MoTechGameModApi game_api;
static const MoTechGameModApi *game_inner;

/**
 * Gives the model renderer the interpolation alpha of the frame, then runs the game's render.
 *
 * @param self The game's own state.
 * @param alpha Fraction from 0 to 1 between the previous and the newest tick.
 */
static void game_render(void *self, double alpha) {
    int status = R_ModelAlphaSet((float)alpha);
    if (status != MOTECH_OK)
        fprintf(stderr, "render: the model alpha %.3f was refused: %s\n", alpha, motech_status_name(status));
    /* The game's render ends and publishes the open frame, so the menus and the console are drawn into it first. */
    uint32_t width, height;
    if (Hud_FrameIsOpen() && Sys_RenderTargetSize(&width, &height)) {
        status = UI_Draw(R_RendererApi(), motech_engine_console(engine), (float)width, (float)height,
                         mwui_theme_shared()->design_h);
        if (status != MOTECH_OK)
            fprintf(stderr, "render: the menus were refused: %s\n", motech_status_name(status));
    }
    game_inner->render(self, alpha);
}

/**
 * Plays one flat menu cue, the open and close sounds of a panel.
 *
 * @param cue Cue id from data/audio/cues.json.
 * @return MOTECH_OK or the status S_EventPlay refused with.
 */
static int menu_cue_play(uint32_t cue) {
    if (!audio_open)
        return MOTECH_OK;
    const S_EventSource flat = {.position = {0.0f, 0.0f, 0.0f}, .gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};
    return S_EventPlay(cue, &flat, nullptr);
}

/**
 * Runs the scenario script of the tick, which does nothing without a scenario, then steps the menus one tick and plays
 * their open and close sounds, then runs the game's tick.
 *
 * @param self The game's own state.
 * @param fixed_dt Length of the tick in seconds.
 */
static void game_tick(void *self, double fixed_dt) {
    RageRunner_Poll();
    const int status = UI_ScreenTick(menu_cue_play);
    if (status != MOTECH_OK)
        fprintf(stderr, "tick: the menus were refused: %s\n", motech_status_name(status));
    game_inner->tick(self, fixed_dt);
}

/** The menu actions of the Input plugin and the menu input each one sends. */
static const struct {
    const char *name;
    MwuiInput input;
} menu_pad[] = {
    {"menu_up", MWUI_IN_UP},       {"menu_down", MWUI_IN_DOWN},     {"menu_left", MWUI_IN_LEFT},
    {"menu_right", MWUI_IN_RIGHT}, {"menu_confirm", MWUI_IN_ACCEPT}, {"menu_back", MWUI_IN_BACK},
};
enum { MENU_PAD_COUNT = sizeof menu_pad / sizeof menu_pad[0] };
static bool menu_fired[MENU_PAD_COUNT];
/* The scenario runner's scripted pad presses the game actions of player one. Each stands in for the menu action of the
 * same row above while a scripted pad is present. */
static const char *const scripted_pad_actions[MENU_PAD_COUNT] = {"p1_dup", "p1_ddown", "p1_dleft", "p1_dright", "p1_a", "p1_b"};

/**
 * Sends one input to the open menu screen and names a refusal on stderr.
 *
 * @param input The menu input.
 * @param x Pointer x as a fraction of the window.
 * @param y Pointer y as a fraction of the window.
 */
static void menu_send(MwuiInput input, float x, float y) {
    const int status = UI_ScreenInput(input, x, y);
    if (status != MOTECH_OK)
        fprintf(stderr, "input: the menu refused input %d: %s\n", (int)input, motech_status_name(status));
}

/**
 * Runs the game's input, then routes menu navigation and pointer events to the open screen. The pad and keyboard reach
 * it through the menu actions the Input plugin binds. The pointer is read from the window when the mouse moves or its
 * left button goes down.
 *
 * @param self The game's own state.
 * @param event The event the engine drained.
 */
static void game_input(void *self, const MoTechInputEvent *event) {
    game_inner->on_input(self, event);
    if (!UI_SceneActive())
        return;
    const MoTechInputMap *map = IN_Map();
    for (int i = 0; map && i < MENU_PAD_COUNT; ++i) {
        const int action = motech_input_find_action(map, menu_pad[i].name);
        if (action < 0)
            continue;
        const int scripted = IN_ScriptPresent(0) ? motech_input_find_action(map, scripted_pad_actions[i]) : -1;
        const bool down = motech_input_action_down(map, action) || (scripted >= 0 && motech_input_action_down(map, scripted));
        const bool pressed =
            motech_input_action_pressed(map, action) || (scripted >= 0 && motech_input_action_pressed(map, scripted));
        if (!down)
            menu_fired[i] = false;
        else if (pressed && !menu_fired[i]) {
            menu_fired[i] = true;
            menu_send(menu_pad[i].input, 0.0f, 0.0f);
        }
    }
    const bool press = event->type == MOTECH_INPUT_BUTTON && event->device == MOTECH_DEVICE_MOUSE &&
                       event->code == IN_KeymapMouseCode(SDL_BUTTON_LEFT) && event->value != 0.0f;
    const bool move = event->type == MOTECH_INPUT_MOTION && event->device == MOTECH_DEVICE_MOUSE;
    SDL_Window *window = Sys_Window();
    if ((!press && !move) || !window)
        return;
    float px, py;
    int ww, wh;
    SDL_GetMouseState(&px, &py);
    if (!SDL_GetWindowSize(window, &ww, &wh) || ww <= 0 || wh <= 0)
        return;
    menu_send(press ? MWUI_IN_POINTER_PRESS : MWUI_IN_POINTER_MOVE, px / (float)ww, py / (float)wh);
}

/**
 * Binds the mounted pack to every consumer that reads assets: the model renderer images, the model registry, the level
 * sections, the options rows and the menu pictures.
 *
 * @return MOTECH_OK, or the status of the first refused step with its name on stderr.
 */
static int bind_assets(void) {
    const R_ModelImageSource images = {.load = model_image_load, .release = model_image_release, .user = vfs};
    int status = R_ModelBindImages(&images);
    if (status != MOTECH_OK) {
        fprintf(stderr, "plugins: the model images were refused: %s\n", motech_status_name(status));
        return status;
    }
    assets_bound = true;
    Geometry_ModelsBind(vfs);
    status = Scene_LevelsBind(vfs);
    if (status != MOTECH_OK) {
        fprintf(stderr, "plugins: the level sections were refused: %s\n", motech_status_name(status));
        return status;
    }
    static OptBinding options;
    options = (OptBinding){.cvars = motech_engine_cvars(engine),
                           .config = motech_engine_config(engine),
                           .cheat_is_on = Cheat_IsOn,
                           .cheat_set = Cheat_Set};
    status = Options_Bind(&options);
    if (status != MOTECH_OK) {
        fprintf(stderr, "plugins: the options rows were refused: %s\n", motech_status_name(status));
        return status;
    }
    status = UI_Boot(vfs);
    if (status != MOTECH_OK) {
        fprintf(stderr, "plugins: the menu pictures did not load: %s\n", motech_status_name(status));
        return status;
    }
    UI_ScreensRegisterAll(); /* a screen that is refused stops the process, so there is no status to carry */
    return MOTECH_OK;
}

/**
 * Takes down what bind_assets bound, in reverse order.
 */
static void release_assets(void) {
    UI_Shutdown();
    Scene_LevelsUnbind();
    Geometry_ModelsRelease();
    (void)R_ModelBindImages(nullptr);
}

/**
 * Registers the five plugins on the engine.
 *
 * @param fs_game The active mod folder name, empty for the base game.
 * @return MOTECH_OK, or the status of the first refused step with its name on stderr.
 */
static int register_plugins(const char *fs_game) {
    int status;
    vfs = motech_vfs_create();
    if (!vfs)
        return MOTECH_ERR_NOMEM;
    motech_vfs_set_fs(vfs, motech_engine_fs(engine));
    status = Pack_Mount(vfs, user_dir, fs_game[0] ? fs_game : nullptr);
    if (status != MOTECH_OK) {
        fprintf(stderr, "plugins: cannot mount the packs under %s: %s\n", user_dir, motech_status_name(status));
        return status;
    }
    status = bind_assets();
    if (status != MOTECH_OK)
        return status;
    MoTechPluginInfo game = G_Plugin();
    game_inner = game.api;
    game_api = *game_inner;
    game_api.render = game_render;
    game_api.on_input = game_input;
    game_api.tick = game_tick;
    game.api = &game_api;
    const struct {
        const char *name;
        MoTechPluginInfo info;
    } plugins[] = {
        {"pack", Pack_Plugin(vfs)}, {"renderer", R_Plugin()}, {"input", IN_Plugin()},
        {"audio", S_Plugin()},      {"game", game},
    };
    for (size_t i = 0; i < sizeof plugins / sizeof *plugins; ++i) {
        status = motech_engine_register_plugin(engine, &plugins[i].info);
        if (status != MOTECH_OK) {
            fprintf(stderr, "plugins: the %s plugin was refused: %s\n", plugins[i].name, motech_status_name(status));
            return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Starts the hang watchdog and tells the crash reporter what the run is doing.
 */
static void crash_watch(void) {
    int seconds = 0;
    if (Sys_CvarInt(motech_engine_cvars(engine), SYS_CVAR_HANG_SECONDS, &seconds))
        seconds = 0;
    Sys_CrashWatchHangs((unsigned)seconds, Sys_Traced);
    Sys_CrashSetStage(Sys_VideoStage);
    Sys_CrashArmThread();
    Sys_CrashSetActivity("starting up");
    char step[128];
    snprintf(step, sizeof step, "Started %s", inst_game.product);
    Sys_CrashRecordStep(step);
}

/**
 * Creates the engine, boots it, runs the frame loop and tears everything down.
 *
 * @param options Parsed options.
 * @return The process exit code.
 */
static int run_engine(const SysOptions *options) {
    char error[512];
    int result = EXIT_RUNTIME;
    bool window = false, commands = false, booted = false;
    const MoTechEngineConfig config = {.fixed_hz = 60.0, .fs = motech_fs_posix()};
    engine = motech_engine_create(&config);
    if (!engine) {
        fprintf(stderr, "engine: cannot create the MoTech engine\n");
        return EXIT_RUNTIME;
    }
    Sys_EngineBind(engine);
    MoTechConfig *settings = motech_engine_config(engine);
    motech_config_set_writer(settings, config_write, user_dir);
    motech_console_set_reader(motech_engine_console(engine), script_read, user_dir);
    if (!register_all_cvars(motech_engine_cvars(engine)) || config_load() != MOTECH_OK)
        goto done;
    if (!Sys_OptionsApply(engine, options, error, sizeof error)) {
        fprintf(stderr, "%s\n", error);
        result = EXIT_USAGE;
        goto done;
    }
    Sys_CrashRecordCvars(motech_engine_cvars(engine));
    Com_ThreadingSettings threading;
    if (!Com_ThreadingSettingsRead(motech_engine_cvars(engine), &threading))
        goto done;
    if (Sys_FrameOpen(engine, options->offscreen) != MOTECH_OK)
        goto done;
    window = true;
    /* Start the worker pool after the platform window is open so a failed Sys_Init never calls SDL_Quit with live
     * worker threads still attached. */
    if (!Com_ThreadsStart(&threading))
        fprintf(stderr, "threads: the worker pool did not start, jobs run on the thread that asks\n");
    const char *fs_game = Sys_CvarText(motech_engine_cvars(engine), SYS_CVAR_FS_GAME);
    if (!fs_game || register_plugins(fs_game) != MOTECH_OK)
        goto done;
    const Com_AwardStore awards = {award_present, award_get, award_set};
    const SysCheatOps cheats = {CHEAT_COUNT, Cheat_IsOn, Cheat_Set, Cheat_Need, Cheat_Total, Cheat_Locked,
                                Cheat_UnlockAll};
    const SysCommandHooks hooks = {.start_match = console_start_match, .awards = &awards, .cheats = &cheats};
    if (Sys_CommandsRegister(engine, &hooks) != MOTECH_OK) {
        fprintf(stderr, "console: cannot register the engine commands\n");
        goto done;
    }
    commands = true;
    crash_watch();
    if (motech_engine_boot(engine) != MOTECH_OK) {
        fprintf(stderr, "engine: boot refused: %s\n", motech_engine_contract_error(engine));
        goto done;
    }
    booted = true;
    if (!options->offscreen) {
        const int audio_rc = S_Open(motech_engine_host(engine));
        if (audio_rc == MOTECH_OK)
            audio_open = true;
        else
            fprintf(stderr, "audio: open failed: %s\n", motech_status_name(audio_rc));
    }
    /* The scenario runner rig. Each call does nothing when no scenario runs. */
    static const SysFrameHooks frame_hooks = {.live_open = RageRunner_LiveOpen,
                                              .live_close = RageRunner_LiveClose,
                                              .interval = RageRunner_Interval,
                                              .picture = RageRunner_Picture,
                                              .simulated = RageRunner_UnlockCheck,
                                              .speed = RageRunner_Speed};
    Sys_FrameHooksSet(&frame_hooks);
    result = Sys_FrameRun(engine) == MOTECH_OK ? 0 : EXIT_RUNTIME;
    Sys_FrameHooksSet(nullptr);
done:
    if (audio_open) {
        S_Close();
        audio_open = false;
    }
    if (booted)
        motech_engine_shutdown(engine);
    if (commands)
        Sys_CommandsUnregister(engine);
    Com_ThreadsShutdown(); /* the game and its loaders ended: the queued jobs finish and the workers join */
    Sys_CrashWatchHangs(0, nullptr);
    /* Quit saves the archive once: run line values are put back first so the file keeps what the player chose. */
    Sys_OptionsRelease(motech_engine_cvars(engine));
    if (booted && motech_config_save(settings, SYS_CONFIG_FILE) != MOTECH_OK) {
        fprintf(stderr, "config: cannot save %s\n", SYS_CONFIG_FILE);
        result = EXIT_RUNTIME;
    }
    if (window)
        Sys_FrameClose();
    if (assets_bound)
        release_assets();
    assets_bound = false;
    motech_vfs_destroy(vfs);
    vfs = nullptr;
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    engine = nullptr;
    return result;
}

/**
 * Runs the whole program: command line, user folder, game data check, then the engine.
 *
 * @param argc Argument count.
 * @param argv Argument vector.
 * @return The process exit code, zero on a clean shutdown.
 */
int Sys_Main(int argc, char **argv) {
    static SysOptions options;
    char error[512];
    Dbg_Boot();
    /* The scenario runner variant reads its options here and adds its settings to the run line (client/cl_runner.h). */
    const int runner = RageRunner_Boot(&argc, &argv);
    if (runner >= 0)
        return runner;
    if (!Sys_OptionsParse(argc, argv, &options, error, sizeof error)) {
        fprintf(stderr, "%s\n", error);
        return EXIT_USAGE;
    }
    if (options.help) {
        Sys_OptionsUsage(stdout, argv[0]);
        return 0;
    }
    if (options.version) {
        print_version();
        return 0;
    }
    const char *base = SDL_GetBasePath();
    if (!base) {
        fprintf(stderr, "%s: cannot find the program folder\n", inst_game.game);
        return EXIT_PROGRAM_TREE;
    }
    int code = resolve_user(&options, base, user_dir, sizeof user_dir);
    if (code)
        return code;
    char logs[INST_PATH], log_path[INST_PATH];
    if (snprintf(logs, sizeof logs, "%s/logs", user_dir) < (int)sizeof logs &&
        snprintf(log_path, sizeof log_path, "%s/%s.log", logs, inst_game.game) < (int)sizeof log_path) {
        inst_log_rotate(logs, inst_game.game, 5);
        Sys_TeeStderr(log_path);
    }
#if !defined(__ANDROID__)
    install_crash_reporter(options.user_dir, Sys_CrashDetectHeadless(options.no_dialog, options.offscreen, false));
#endif
    if (options.item_count > 0 && !options.extract_only && !options.verify_assets) {
        const MoTechEngineConfig check_cfg = {.fixed_hz = 60.0, .fs = motech_fs_posix()};
        MoTechEngine *check_engine = motech_engine_create(&check_cfg);
        if (!check_engine) {
            Sys_CrashUninstall();
            return EXIT_RUNTIME;
        }
        engine = check_engine;
        motech_console_set_reader(motech_engine_console(check_engine), script_read, user_dir);
        const bool ok = register_all_cvars(motech_engine_cvars(check_engine)) &&
                        Sys_OptionsApply(check_engine, &options, error, sizeof error);
        Sys_OptionsRelease(motech_engine_cvars(check_engine));
        engine = nullptr;
        motech_engine_destroy(check_engine);
        if (!ok) {
            fprintf(stderr, "%s\n", error);
            Sys_CrashUninstall();
            return EXIT_USAGE;
        }
    }
    if (!prepare_assets(&options, user_dir, base, &code)) {
        Sys_CrashUninstall();
        return code;
    }
    /* SIGTERM and SIGINT end the run the way closing the window does. SDL's own handler would only queue a quit event. */
#ifndef _WIN32
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (Sys_WakeInstall())
        fprintf(stderr, "%s: no quit signal handler, SIGTERM ends the run without saving\n", inst_game.game);
#endif
    code = run_engine(&options);
    Sys_WakeReset();
    Sys_CrashUninstall();
    return RageRunner_Exit(code);
}

#if !defined(__ANDROID__)
/**
 * The desktop entry: Shimmy's uninstaller and crash helper copy first, then the program.
 *
 * @param argc Argument count.
 * @param argv Argument vector.
 * @return The process exit code.
 */
int main(int argc, char **argv) {
    const int uninstall = uninstall_main(argc, argv);
    if (uninstall >= 0)
        return uninstall;
    if (argc > 1 && !strcmp(argv[1], SHIMMY_CRASH_HELPER_FLAG)) {
        EntryCrash crash;
        char err[512];
        if (!crash_config(nullptr, false, &crash, err, sizeof err)) {
            fprintf(stderr, "crash: helper refused: %s\n", err);
            return 1;
        }
        return Sys_CrashHelperMain(argc, argv, &crash.config);
    }
    return Sys_Main(argc, argv);
}
#endif
