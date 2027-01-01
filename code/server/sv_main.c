/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The dedicated server: the game on the MoTech engine with a renderer, an input and an
 * audio plugin that do nothing. It mounts the packs of a user folder, steps the simulation at its
 * fixed rate, takes console commands on the standard input and ends on the quit command, SIGTERM or
 * SIGINT.
 *
 * It installs no cartridge and writes no settings: config/server.cfg of the user folder is read,
 * never saved.
 */
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "assets/pack_plugin.h"
#include "assets/pack_shelf.h"
#include "audio/s_plugin.h"
#include "client/cl_runner_match.h"
#include "game/g_public.h"
#include "game/include/PORT/AWARDS.H"
#include "game/include/PORT/CHEATS.H"
#include "game/include/PORT/FIGHTER_BODY.H"
#include "game/include/PORT/NET_GAME.H"
#include "game/include/PORT/RUNNER_MATCH.H"
#include "game/include/RENDER/GEOMETRY_MODEL.H"
#include "game/include/SCENE/LEVEL_LIGHT.H"
#include "game/include/SCENE/LEVEL_SECTIONS.H"
#include "input/in_plugin.h"
#include "motech/config.h"
#include "motech/engine.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "motech_jolt.h"
#include "motech_ozz.h"
#include "packaging/native/inst.h"
#include "qcommon/com_format.h"
#include "qcommon/com_matchspec.h"
#include "qcommon/com_note.h"
#include "qcommon/com_threads.h"
#include "renderer/r_plugin.h"
#include "server/sv_botwatch.h"
#include "server/sv_console.h"
#include "server/sv_content.h"
#include "server/sv_loop.h"
#include "server/sv_navcheck.h"
#include "server/sv_quit.h"
#include "server/sv_results.h"
#include "sys/sys_commands.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_frame.h"
#include "sys/sys_options.h"
#include "sys/sys_public.h"
#include "ui/screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

/** The exit codes, the ones of the game: 3 is game data missing or refused. */
enum { EXIT_RUNTIME = 1, EXIT_USAGE = 2, EXIT_USER = 3 };

#define SERVER_CONFIG "server.cfg"
#define SERVER_STATUS "status"

static MoTechEngine *engine;
static MoTechVfs *vfs;
static MoTechOzz *ozz;
static MoTechJolt *jolt;
static char user_dir[INST_PATH];
static char config_dir[INST_PATH];
static Sv_Console operator_input;
static Sv_LoopReport progress;
static uint64_t skipped_ns; /* the waits that a check left out */

/**
 * Writes one line of news for the operator.
 *
 * @param format printf format.
 */
[[gnu::format(printf, 1, 2)]] static void say(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vprintf(format, args);
    va_end(args);
    (void)putchar('\n');
    if (fflush(stdout) != 0)
        (void)fputs("server: the standard output cannot be flushed\n", stderr);
}

/**
 * Prints a line of the console, which is where the answers of the commands go.
 *
 * @param user Unused.
 * @param text The line.
 */
static void console_line(void *user, const char *text) {
    (void)user;
    say("%s", text);
}

/**
 * Prints a note of the match as news for the operator. The server has no session log.
 *
 * @param line The note.
 */
static void note_line(const char *line) {
    say("%s", line);
}

/**
 * Prints the usage text.
 *
 * @param out Destination stream.
 */
static void print_usage(FILE *out) {
    (void)fprintf(out,
                  "usage: monkeywars_server --user-dir PATH [--version] [--help]\n"
                  "          [+set NAME VALUE] [+exec FILE] [+demo [PLAYERS [CAMERAS [ARENA "
                  "[MODE]]]]] [+quit]\n"
                  "  --user-dir PATH   user folder that holds the game packs. The game installs "
                  "them, the server never does\n"
                  "  +set NAME VALUE   set a variable for this run\n"
                  "  +exec FILE        run a script of console commands from the config folder\n"
                  "  +demo [...]       start a match of bots\n"
                  "  +quit             exit 0 once the server is up\n"
                  "config/server.cfg of the user folder runs first. Console commands are read from "
                  "the standard input:\n"
                  "status, demo, botwatch, navcheck, map, endmatch, quit and help list the most used "
                  "ones. SIGTERM and SIGINT end the server.\n"
                  "exit: 0 ok, 1 runtime failure, 2 usage, 3 game data missing or refused\n");
}

/**
 * Loads a console script from the config folder.
 *
 * @param user The config folder.
 * @param path Relative script path.
 * @param text Receives the heap text, which the console frees.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a path that leaves the folder, or the status of the
 * read.
 */
static int script_read(void *user, const char *path, char **text) {
    char full[INST_PATH + 256];
    if (!motech_config_path_valid(path) ||
        snprintf(full, sizeof full, "%s/%s", (const char *)user, path) >= (int)sizeof full)
        return MOTECH_ERR_INVALID;
    const MoTechFs *fs = motech_engine_fs(engine);
    void *data;
    size_t size;
    const int status = fs->read(fs->self, full, 1u << 20u, &data, &size);
    if (status == MOTECH_OK)
        *text = data;
    return status;
}

/**
 * Writes the file of a writeconfig command into the config folder.
 *
 * @param user The config folder.
 * @param path Relative file path.
 * @param text The text.
 * @param size Its bytes.
 * @return MOTECH_OK, or the status of the write.
 */
static int config_write(void *user, const char *path, const char *text, size_t size) {
    return motech_fs_write_file(motech_engine_fs(engine), user, path, text, size);
}

/**
 * Queues the match of a console command. The frontend takes it from the main menu.
 *
 * @param context Unused.
 * @param spec The checked match.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of error.
 * @return True when the match is queued.
 */
static bool start_match(void *context, const Com_MatchSpec *spec, char *error, size_t capacity) {
    (void)context;
    return Runner_RequestMatch(spec, error, capacity);
}

/**
 * Asks the match in play to end.
 *
 * @param context Unused.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of error.
 * @return True when a match is in play.
 */
static bool end_match(void *context, char *error, size_t capacity) {
    (void)context;
    return Runner_RequestRoundEnd(Runner_MatchInPlay() != 0, error, capacity);
}

/**
 * Refuses a trial, which one player plays at the machine that runs it.
 *
 * @param context Unused.
 * @param spec Not read.
 * @param error Receives the reason.
 * @param capacity Size of error.
 * @return False.
 */
static bool start_trial(void *context, const Com_TrialSpec *spec, char *error, size_t capacity) {
    (void)context;
    (void)spec;
    Com_Text(error, capacity, "a dedicated server has no player for a trial");
    return false;
}

/**
 * Refuses to move the view, which nobody sees.
 *
 * @param context Unused.
 * @param value Not read.
 * @param error Receives the reason.
 * @param capacity Size of error.
 * @return False.
 */
static bool no_view(void *context, int value, char *error, size_t capacity) {
    (void)context;
    (void)value;
    Com_Text(error, capacity, "a dedicated server has no view");
    return false;
}

/**
 * Reads whether a profile slot is in use.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @return True when it is.
 */
static bool award_present(void *context, int profile) {
    (void)context;
    return Award_Present(profile) != 0;
}

/**
 * Reads one award.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @param bank Award bank.
 * @param index Award number.
 * @return True when the profile holds it.
 */
static bool award_get(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    return Award_Get(profile, (int)bank, index) != 0;
}

/**
 * Writes one award.
 *
 * @param context Unused.
 * @param profile Profile number.
 * @param bank Award bank.
 * @param index Award number.
 * @param on True to grant it.
 */
static void award_set(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    Award_Set(profile, (int)bank, index, on);
}

/**
 * The status command: the ticks run, the rate they ran at, the ticks dropped, the open screen and
 * the match in play.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Unused.
 */
static void status_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    (void)argv;
    if (argc != 1) {
        motech_console_print(console, "usage: status");
        return;
    }
    /* The first tick starts at time 0, so a rate needs a second one. */
    const double seconds = (double)progress.elapsed_ns / (double)MOTECH_NS_PER_SECOND;
    const int level = Runner_MatchInPlay() ? Runner_LevelInPlay() : -1;
    const char *name = level >= 0 ? Com_MatchLevelName(level) : nullptr;
    const int owner = UI_ScreenTop(UI_LAYER_MENU);
    const MwuiScreen *screen = owner >= 0 ? screen_find(owner) : nullptr;
    const double rate = progress.ticks > 1 ? (double)(progress.ticks - 1) / seconds : 0.0;
    const char *screen_name = screen ? screen->name : "none";
    const char *match_name = name ? name : "none";
    char line[MOTECH_CONSOLE_LINE_MAX];
    Com_Text(line, sizeof line,
             "status: tick %llu, %.2f ticks a second, %llu dropped, screen %s, match %s",
             (unsigned long long)motech_engine_tick_count(engine),
             rate, (unsigned long long)progress.dropped, screen_name, match_name);
    motech_console_print(console, line);
}

/**
 * Runs one command line of the operator. A line that fails is named on stderr.
 *
 * @param user Unused.
 * @param line The line.
 */
static void run_command(void *user, const char *line) {
    (void)user;
    const int status = motech_console_exec(motech_engine_console(engine), line);
    if (status != MOTECH_OK)
        (void)fprintf(stderr, "console: \"%s\" failed: %s\n", line, motech_status_name(status));
}

/**
 * Reads the clock of the loop.
 *
 * @param user Unused.
 * @return Monotonic nanoseconds, the waits that were left out included.
 */
static uint64_t loop_now(void *user) {
    (void)user;
    return Sys_Nanoseconds() + skipped_ns;
}

/**
 * Sleeps until the next tick. A command or a quit ends the sleep early. A check of the bots
 * does not sleep.
 *
 * @param user Unused.
 * @param deadline_ns When the next tick starts.
 */
static void loop_wait(void *user, uint64_t deadline_ns) {
    (void)user;
    const uint64_t now = loop_now(user);
    if (now >= deadline_ns)
        return;
    const uint64_t left = deadline_ns - now;
    if (Sv_BotWatchRuns() || Sv_NavCheckRuns()) {
        skipped_ns += left;
        return;
    }
    const struct timespec limit = {.tv_sec = (time_t)(left / MOTECH_NS_PER_SECOND),
                                   .tv_nsec = (long)(left % MOTECH_NS_PER_SECOND)};
    /* The poll skips a descriptor of -1, which is an input that ended. The loop reads the clock
     * again after any wake. */
    struct pollfd wake[] = {{.fd = operator_input.fd, .events = POLLIN},
                            {.fd = Sv_QuitFd(), .events = POLLIN}};
    (void)ppoll(wake, sizeof wake / sizeof wake[0], &limit, nullptr);
}

/**
 * Tests whether the server must end.
 *
 * @param user Unused.
 * @return True after the quit command or a quit signal.
 */
static bool loop_quit(void *user) {
    (void)user;
    return Sys_FrameQuitRequested();
}

/**
 * Runs the commands that wait on the standard input.
 *
 * @param user Unused.
 */
static void loop_commands(void *user) {
    (void)user;
    Sv_ConsolePump(&operator_input, run_command, nullptr);
}

/**
 * Runs one fixed step of the simulation.
 *
 * @param user Unused.
 * @return MOTECH_OK, or the status of the failed step.
 */
static int loop_tick(void *user) {
    (void)user;
    const int drained = motech_engine_pump_input(engine);
    const int ran =
        drained < 0 ? drained : motech_engine_advance(engine, motech_engine_fixed_dt(engine));
    if (ran >= 0 && Sv_ResultsLeave())
        say("server: the match is over, the next one may start");
    Sv_BotWatchTick();
    Sv_NavCheckTick();
    return ran < 0 ? ran : MOTECH_OK;
}

/**
 * Says which step of the start was refused.
 *
 * @param what The step.
 * @param status Its status.
 * @return False.
 */
static bool refused(const char *what, int status) {
    (void)fprintf(stderr, "server: %s refused: %s\n", what, motech_status_name(status));
    return false;
}

/**
 * Registers the variables, then sets those of the server, of config/server.cfg and of the run line,
 * each over the last.
 *
 * @param options Parsed options.
 * @return True when every one was taken.
 */
static bool settings_start(const SysOptions *options) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    int status = Sys_CvarsRegister(cvars);
    if (status == MOTECH_OK)
        status = Sys_CommandCvarsRegister(cvars);
    /* Nobody watches the intro, and a match starts from the main menu behind it. */
    if (status == MOTECH_OK)
        status = motech_cvar_set(cvars, "g_skipIntro", "1");
    if (status != MOTECH_OK)
        return refused("the variables were", status);
    const MoTechFs *fs = motech_engine_fs(engine);
    char path[INST_PATH + 32], error[512];
    Com_Text(path, sizeof path, "%s/" SERVER_CONFIG, config_dir);
    if (fs->kind(fs->self, path) != MOTECH_FS_MISSING) {
        status = motech_console_exec(motech_engine_console(engine), "exec \"" SERVER_CONFIG "\"");
        if (status != MOTECH_OK)
            return refused(path, status);
    }
    if (Sys_OptionsSet(engine, options, error, sizeof error))
        return true;
    (void)fprintf(stderr, "%s\n", error);
    return false;
}

/**
 * Mounts the packs and creates the plugins the simulation of pack fighters takes.
 *
 * @return True when everything is in place.
 */
static bool content_start(void) {
    const char *mod = Sys_CvarText(motech_engine_cvars(engine), SYS_CVAR_FS_GAME);
    vfs = motech_vfs_create();
    Pack_ShelfBind(motech_engine_cvars(engine), nullptr, nullptr); /* a pack the player turned off stays off */
    int status =
        vfs && mod ? Sv_ContentMount(vfs, user_dir, inst_game.game_id, mod) : MOTECH_ERR_NOMEM;
    if (status != MOTECH_OK)
        return refused("the packs were", status);
    status = motech_ozz_create(&ozz);
    if (status == MOTECH_OK)
        status = motech_animation_api_check(motech_ozz_api(ozz));
    if (status != MOTECH_OK)
        return refused("the animation plugin was", status);
    status = motech_jolt_create(&jolt);
    if (status == MOTECH_OK)
        status = motech_physics_api_check(motech_jolt_api(jolt));
    if (status != MOTECH_OK)
        return refused("the physics plugin was", status);
    Fighter_Bind(motech_ozz_api(ozz), motech_jolt_api(jolt));
    Geometry_ModelsBind(vfs);
    status = Scene_LevelsBind(vfs);
    return status == MOTECH_OK || refused("the level sections were", status);
}

/**
 * Registers the pack, the three plugins that do nothing and the game.
 *
 * @return True when the engine took them all.
 */
static bool plugins_start(void) {
    const MoTechPluginInfo plugins[] = {Pack_Plugin(vfs), R_Plugin(), IN_Plugin(), S_Plugin(),
                                        G_Plugin()};
    for (size_t i = 0; i < sizeof plugins / sizeof plugins[0]; ++i) {
        const int status = motech_engine_register_plugin(engine, &plugins[i]);
        if (status != MOTECH_OK)
            return refused(plugins[i].name, status);
    }
    return true;
}

/**
 * Registers the console commands, then runs the scripts and the match of the run line.
 *
 * @param options Parsed options.
 * @return True when every command was taken.
 */
static bool commands_start(const SysOptions *options) {
    static const Com_AwardStore awards = {award_present, award_get, award_set};
    static const SysCheatOps cheats = {CHEAT_COUNT, Cheat_IsOn,   Cheat_Set,      Cheat_Need,
                                       Cheat_Total, Cheat_Locked, Cheat_UnlockAll};
    int step_hz = 0;
    int status = Sys_CvarInt(motech_engine_cvars(engine), SYS_CVAR_SIM_HZ, &step_hz);
    if (status != MOTECH_OK)
        return refused("the tick rate was", status);
    const SysCommandHooks hooks = {.start_match = start_match,
                                   .end_match = end_match,
                                   .start_trial = start_trial,
                                   .net = Net_GameOpen(motech_engine_console(engine), step_hz),
                                   .step_view = no_view,
                                   .show_slot = no_view,
                                   .awards = &awards,
                                   .cheats = &cheats};
    status = Sys_CommandsRegister(engine, &hooks);
    if (status == MOTECH_OK)
        status = motech_console_register(
            motech_engine_console(engine), SERVER_STATUS, status_command, nullptr,
            "status : the ticks run, their rate and the match in play");
    if (status == MOTECH_OK)
        status = Sv_BotWatchOpen(motech_engine_console(engine), vfs);
    if (status == MOTECH_OK)
        status = Sv_NavCheckOpen(motech_engine_console(engine), vfs);
    if (status != MOTECH_OK)
        return refused("the console commands were", status);
    char error[512];
    bool applied = Sys_OptionsApply(engine, options, error, sizeof error);
    if (applied && options->demo)
        applied = Sys_CommandsDemo((int)options->demo_count, options->demo_args, error, sizeof error);
    if (!applied) {
        (void)fprintf(stderr, "%s\n", error);
        return false;
    }
    return true;
}

/**
 * Boots the game and runs it until a quit.
 *
 * @param once True to end as soon as the server is up.
 * @return The exit code.
 */
static int serve(bool once) {
    Com_ThreadingSettings threading;
    if (!Com_ThreadingSettingsRead(motech_engine_cvars(engine), &threading))
        return EXIT_RUNTIME;
    threading.smp = false;
    if (!Com_ThreadsStart(&threading)) {
        (void)fprintf(stderr, "server: the worker pool did not start\n");
        return EXIT_RUNTIME;
    }
    const int booted = motech_engine_boot(engine);
    if (booted != MOTECH_OK) {
        (void)fprintf(stderr, "server: the boot was refused: %s: %s\n", motech_status_name(booted),
                      motech_engine_contract_error(engine));
        return EXIT_RUNTIME;
    }
    say("server: up, %.0f ticks a second", motech_tick_rate_hz(motech_engine_tick_rate(engine)));
    int status = MOTECH_OK;
    if (!once) {
        static const Sv_LoopSeams seams = {.now = loop_now,
                                           .wait = loop_wait,
                                           .quit = loop_quit,
                                           .commands = loop_commands,
                                           .tick = loop_tick};
        Sv_ConsoleOpen(&operator_input, STDIN_FILENO);
        status = Sv_LoopRun(&seams, motech_engine_tick_rate(engine), &progress);
    }
    const uint64_t ticks = motech_engine_tick_count(engine);
    Net_GameClose(); /* tells the other machines while the clock and the game still run */
    motech_engine_shutdown(engine);
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "server: tick %llu failed: %s\n", (unsigned long long)ticks,
                      motech_status_name(status));
        return EXIT_RUNTIME;
    }
    say("server: down after %llu ticks, %llu dropped", (unsigned long long)ticks,
        (unsigned long long)progress.dropped);
    return Sv_NavCheckFailed() || Sv_BotWatchFailed() ? EXIT_RUNTIME : EXIT_SUCCESS;
}

/**
 * Takes down what the start put up, in reverse order. What never started is skipped.
 */
static void teardown(void) {
    MoTechConsole *console = motech_engine_console(engine);
    if (motech_console_has_command(console, SERVER_STATUS))
        (void)motech_console_unregister(console, SERVER_STATUS);
    Sv_BotWatchClose();
    Sv_NavCheckClose();
    Sys_CommandsUnregister(engine);
    Net_GameClose();
    Com_ThreadsShutdown();
    Fighter_Shutdown();
    Scene_DropLight();
    Scene_LevelsUnbind();
    Geometry_ModelsRelease();
    Pack_Unmount(vfs);
    motech_vfs_destroy(vfs);
    Sys_EngineBind(nullptr);
    motech_engine_destroy(engine);
    motech_jolt_destroy(jolt);
    motech_ozz_destroy(ozz);
}

/**
 * Creates the engine, starts every part and serves.
 *
 * @param options Parsed options.
 * @return The exit code.
 */
static int run(const SysOptions *options) {
    const MoTechEngineConfig config = {.table = MOTECH_TABLE_HEADER(MoTechEngineConfig),
                                       .tick_rate = SYS_ENGINE_TICK_RATE,
                                       .log = Sys_EngineLog,
                                       .fs = motech_fs_host()};
    Com_NoteTo(note_line);
    engine = motech_engine_create(&config);
    if (!engine) {
        (void)fprintf(stderr, "server: the engine could not be created\n");
        return EXIT_RUNTIME;
    }
    Sys_EngineBind(engine);
    motech_config_set_writer(motech_engine_config(engine), config_write, config_dir);
    motech_console_set_reader(motech_engine_console(engine), script_read, config_dir);
    motech_console_set_output(motech_engine_console(engine), console_line, nullptr);
    int code = EXIT_USAGE;
    if (settings_start(options)) {
        code = EXIT_RUNTIME;
        if (content_start() && plugins_start())
            code = commands_start(options) ? serve(options->quit) : EXIT_USAGE;
    }
    teardown();
    return code;
}

/**
 * Finds the user folder and checks the game pack in it.
 *
 * @param options Parsed options.
 * @return EXIT_SUCCESS, or the exit code after saying why.
 */
static int find_user(const SysOptions *options) {
    if (inst_user_dir(user_dir, sizeof user_dir, options->user_dir, nullptr) ||
        snprintf(config_dir, sizeof config_dir, "%s/config", user_dir) >= (int)sizeof config_dir) {
        (void)fprintf(stderr, "server: the user folder path is too long\n");
        return EXIT_USAGE;
    }
    static InstAssets assets;
    if (inst_assets_check(&assets, &inst_game, user_dir, nullptr) == INST_ASSETS_OK)
        return EXIT_SUCCESS;
    (void)fprintf(stderr,
                  "server: no game pack to run in %s: %s. Install it with the game: %s --user-dir "
                  "%s --rom PATH +quit\n",
                  user_dir, assets.message, inst_game.game, user_dir);
    return EXIT_USER;
}

/**
 * The program.
 *
 * @param argc Argument count.
 * @param argv Arguments.
 * @return The exit code.
 */
int main(int argc, char **argv) {
    static SysOptions options;
    char error[512];
    if (!Sys_OptionsParse(argc, argv, &options, error, sizeof error)) {
        (void)fprintf(stderr, "%s\n", error);
        return EXIT_USAGE;
    }
    if (options.help) {
        print_usage(stdout);
        return EXIT_SUCCESS;
    }
    if (options.version) {
        say("%s", inst_game.version);
        return EXIT_SUCCESS;
    }
    if (!options.user_dir || options.rom || options.portable) {
        print_usage(stderr);
        return EXIT_USAGE;
    }
    const int found = find_user(&options);
    if (found != EXIT_SUCCESS)
        return found;
    /* The end of a log reader must not end the server. */
    (void)signal(SIGPIPE, SIG_IGN);
    if (!Sv_QuitOpen()) {
        (void)fprintf(stderr, "server: the quit signals could not be taken\n");
        return EXIT_RUNTIME;
    }
    const int code = run(&options);
    Sv_QuitClose();
    return code;
}
