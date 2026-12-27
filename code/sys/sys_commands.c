/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_commands.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "assets/pack_manifest.h"
#include "qcommon/com_seat.h"
#include "sys_cvars.h"
#include "sys_frame.h"
#include "sys_options.h"

static_assert(SYS_DEMO_ARGS == COM_MATCH_DEMO_ARGS, "+demo takes the words the demo command takes");

enum { LINE = 256 };

static Com_MatchConsole match_console;
static Com_AwardConsole award_console;
static SysCheatOps cheat_ops;
static SysViewFn step_view, show_slot;
static void *view_context;
static bool commands_live;
static MoTechCvarRegistry *lighting_cvars; /* of the engine whose console holds the commands */

[[gnu::format(printf, 2, 3)]] static void say(MoTechConsole *console, const char *format, ...);

/**
 * Prints one formatted line on the console.
 *
 * @param console Console that ran the command.
 * @param format printf format.
 */
static void say(MoTechConsole *console, const char *format, ...) {
    char line[LINE];
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (length < 0)
        return;
    motech_console_print(console, line);
}

/**
 * The quit command: ends the frame loop after the current frame, so the run unwinds and saves the config.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void quit_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    (void)argv;
    if (argc != 1) {
        say(console, "usage: quit");
        return;
    }
    Sys_FrameRequestQuit();
}

/**
 * Hands a view command to the game and prints its refusal.
 *
 * @param console Console that ran the command.
 * @param name Name of the command.
 * @param pass The game's call, or nullptr with no game.
 * @param value What the call takes.
 */
static void pass_view(MoTechConsole *console, const char *name, SysViewFn pass, int value) {
    char error[LINE] = "";
    if (!pass)
        say(console, "%s: no game is running", name);
    else if (!pass(view_context, value, error, sizeof error))
        say(console, "%s: %s", name, error[0] ? error : "the game refused");
}

/**
 * The view_next and view_prev commands: the camera of a bot match goes to the next or the previous bot.
 *
 * @param console Console that ran it.
 * @param user The bots to go on, an int.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void view_step_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    const int *steps = user;
    if (argc != 1) {
        say(console, "usage: %s", argv[0]);
        return;
    }
    pass_view(console, argv[0], step_view, *steps);
}

/**
 * The view_slot command: the camera of a bot match goes to the bot of a player slot.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void view_slot_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    int slot = 0;
    if (argc != 2 || !Com_MatchParseInt(argv[1], 1, COM_SEAT_MAX, &slot)) {
        say(console, "usage: view_slot <1-%d>", COM_SEAT_MAX);
        return;
    }
    pass_view(console, argv[0], show_slot, slot - 1);
}

/**
 * The dynamic_light command: switches all dynamic light between the light of the original and ours.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Unused.
 */
static void dynamic_light_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    (void)argv;
    if (argc != 1) {
        say(console, "usage: dynamic_light");
        return;
    }
    const MoTechCvar *level = motech_cvar_find(lighting_cvars, SYS_LIGHTING_CVARS[0]);
    const bool dynamic = level && level->integer == 0;
    const int status = level ? Sys_LightingSet(lighting_cvars, dynamic) : MOTECH_ERR_NOT_FOUND;
    if (status != MOTECH_OK)
        say(console, "dynamic_light: the settings refused: %s", motech_status_name(status));
    else
        say(console, "dynamic light %s", dynamic ? "on" : "off");
}

/**
 * The content command: prints the versions of this build and the digests of every mounted pack, which are what a server
 * and a recorded match compare.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count.
 * @param argv Unused.
 */
static void content_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    (void)argv;
    if (argc != 1) {
        say(console, "usage: content");
        return;
    }
    Com_ContentManifest content;
    char why[LINE] = "";
    if (Pack_ContentManifest(&content, why, sizeof why) != MOTECH_OK) {
        say(console, "content: %s", why);
        return;
    }
    say(console, "engine_version %s, net_protocol %u, sim_abi %.16s", content.engine_version,
        (unsigned)content.net_protocol, content.sim_abi);
    for (size_t i = 0; i < content.pack_count; ++i) {
        const Com_ContentPack *pack = &content.packs[i];
        say(console, "%s %s: gameplay %.16s, cosmetic %.16s", Com_ContentKindName(pack->kind), pack->id, pack->gameplay,
            pack->cosmetic);
    }
    Com_ContentFree(&content);
}

/**
 * Prints the state of one cheat.
 *
 * @param console Console that ran the command.
 * @param index Cheat number.
 */
static void describe(MoTechConsole *console, int index) {
    if (cheat_ops.locked(index))
        say(console, "cheat %d: %s, locked until %d unlocks (have %d)", index, cheat_ops.is_on(index) ? "on" : "off",
            cheat_ops.need(index), cheat_ops.total());
    else
        say(console, "cheat %d: %s", index, cheat_ops.is_on(index) ? "on" : "off");
}

/**
 * Sets a cheat to want (1 on, 0 off, -1 flip) and reports. A locked cheat is left alone and said so.
 *
 * @param console Console that ran the command.
 * @param index Cheat number.
 * @param want 1 on, 0 off, -1 flip.
 */
static void apply(MoTechConsole *console, int index, int want) {
    if (cheat_ops.locked(index)) {
        say(console, "cheat %d: locked until %d unlocks (have %d)", index, cheat_ops.need(index), cheat_ops.total());
        return;
    }
    cheat_ops.set(index, want < 0 ? !cheat_ops.is_on(index) : want);
    describe(console, index);
}

/**
 * The cheat command: list, on, off, toggle and unlock over the cartridge cheats.
 *
 * @param console Console that ran it.
 * @param user Unused.
 * @param argc Argument count with the command name.
 * @param argv Arguments with the command name first.
 */
static void cheat_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)user;
    const char *verb = argc > 1 ? argv[1] : "list";
    int which = -1;
    if (argc > 2 && (!strcmp(verb, "list") || !strcmp(verb, "unlock"))) {
        say(console, "usage: cheat %s", verb);
        return;
    }
    if (!strcmp(verb, "list")) {
        for (int i = 0; i < cheat_ops.count; ++i)
            describe(console, i);
        say(console, "%d cheats, %d unlocks earned", cheat_ops.count, cheat_ops.total());
        return;
    }
    if (!strcmp(verb, "unlock")) {
        cheat_ops.unlock_all();
        say(console, "all cheats unlocked");
        return;
    }
    if (!strcmp(verb, "on") || !strcmp(verb, "off") || !strcmp(verb, "toggle")) {
        const int want = verb[0] == 'o' ? verb[1] == 'n' : -1;
        if (argc != 3 || (strcmp(argv[2], "all") != 0 &&!Com_MatchParseInt(argv[2], 0, cheat_ops.count - 1, &which))) {
            say(console, "usage: cheat %s <0-%d|all>", verb, cheat_ops.count - 1);
            return;
        }
        if (which >= 0) {
            apply(console, which, want);
            return;
        }
        for (int i = 0; i < cheat_ops.count; ++i)
            if (!cheat_ops.locked(i))
                apply(console, i, want);
            else if (want == 0 && cheat_ops.is_on(i))
                apply(console, i, 0); /* reports the lock: the game keeps a locked cheat as it is */
        return;
    }
    say(console, "usage: cheat <list|on|off|toggle|unlock> [n|all]");
}

static const struct {
    const char *name;
    bool boss;
} launch_cvars[] = {{SYS_CVAR_TRIAL, false}, {SYS_CVAR_BOSS, true}};
#define LAUNCH_CVARS (sizeof launch_cvars / sizeof launch_cvars[0])

/**
 * The check of a launch cvar: empty, or a target the command of the same name takes.
 *
 * @param user The launch_cvars row.
 * @param value Offered text.
 * @return True when the cvar may take the value.
 */
static bool launch_valid(void *user, const char *value) {
    const bool *boss = user;
    Com_TrialSpec spec;
    return !value[0] || Com_TrialSpecParse(&spec, *boss, value, nullptr, nullptr, 0);
}

/**
 * Launches the trial a launch cvar names, then empties it so the same value can launch again.
 *
 * @param user The cvar registry.
 * @param cvar The cvar that changed.
 * @param old_value Unused.
 */
static void launch_changed(void *user, const MoTechCvar *cvar, const char *old_value) {
    (void)old_value;
    if (!cvar || !cvar->string[0])
        return;
    MoTechCvarRegistry *cvars = user;
    for (size_t i = 0; i < LAUNCH_CVARS; ++i) {
        if (strcmp(cvar->name, launch_cvars[i].name) != 0)
            continue;
        char err[LINE] = "";
        const char *const argv[] = {cvar->string};
        if (!Com_MatchConsoleTrial(&match_console, launch_cvars[i].boss, 1, argv, err, sizeof err))
            say(match_console.console, "%s: %s", launch_cvars[i].name, err[0] ? err : "couldn't start the trial");
        (void)motech_cvar_set(cvars, launch_cvars[i].name, "");
        return;
    }
}

/**
 * Registers the launch cvars, which are never archived.
 *
 * @param registry Registry owned by the engine.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a cvar or its check is refused.
 */
int Sys_CommandCvarsRegister(MoTechCvarRegistry *registry) {
    if (!registry)
        return MOTECH_ERR_INVALID;
    for (size_t i = 0; i < LAUNCH_CVARS; ++i)
        if (!motech_cvar_register(registry, launch_cvars[i].name, "", 0) ||
            motech_cvar_set_validator(registry, launch_cvars[i].name, launch_valid,
                                      (void *)&launch_cvars[i].boss) != MOTECH_OK) {
            (void)fprintf(stderr, "cvars: cannot register %s\n", launch_cvars[i].name);
            return MOTECH_ERR_INVALID;
        }
    return MOTECH_OK;
}

static int view_ahead = 1, view_back = -1;

/** The commands of this file, in the order they register. */
static const struct {
    const char *name;
    MoTechCmdFn function;
    int *user; /* passed to the function */
    const char *help;
} own_commands[] = {
    {"quit", quit_command, nullptr, "quit : leave the game and save the settings"},
    {"view_next", view_step_command, &view_ahead, "view_next : follow the next bot of a bot match"},
    {"view_prev", view_step_command, &view_back, "view_prev : follow the previous bot of a bot match"},
    {"view_slot", view_slot_command, nullptr, "view_slot <1-" COM_SEAT_MAX_TEXT "> : follow the bot of a player slot"},
    {"dynamic_light", dynamic_light_command, nullptr, "dynamic_light : switch between the original light and all dynamic light"},
    {"content", content_command, nullptr, "content : the versions of this build and the digests of the mounted packs"},
    {"cheat", cheat_command, nullptr, "cheat <list|on|off|toggle|unlock> [n|all] : the cartridge cheats"},
};
#define OWN_COMMANDS (sizeof own_commands / sizeof own_commands[0])

/**
 * Removes the first commands of this file.
 *
 * @param console Console that took them.
 * @param count Commands to remove.
 */
static void remove_own(MoTechConsole *console, size_t count) {
    while (count--)
        (void)motech_console_unregister(console, own_commands[count].name);
}

/**
 * Registers the commands of this file.
 *
 * @param console Console that takes them.
 * @return True when every command registered, false with none left otherwise.
 */
static bool register_own(MoTechConsole *console) {
    for (size_t i = 0; i < OWN_COMMANDS; ++i)
        if (motech_console_register(console, own_commands[i].name, own_commands[i].function, own_commands[i].user,
                                    own_commands[i].help) != MOTECH_OK) {
            remove_own(console, i);
            return false;
        }
    return true;
}

/**
 * Registers the engine commands.
 *
 * @param engine Engine whose console takes the commands.
 * @param hooks What the game lends them.
 * @return MOTECH_OK, or a negative MoTechStatus with no command left.
 */
int Sys_CommandsRegister(MoTechEngine *engine, const SysCommandHooks *hooks) {
    if (!engine)
        return MOTECH_ERR_CONTRACT;
    MoTechConsole *console = motech_engine_console(engine);
    const SysCheatOps *cheats = hooks ? hooks->cheats : nullptr;
    if (commands_live || !hooks || !hooks->awards || !cheats || cheats->count <= 0 || !cheats->is_on || !cheats->set ||
        !cheats->need || !cheats->total || !cheats->locked || !cheats->unlock_all)
        return MOTECH_ERR_CONTRACT;
    if (!register_own(console))
        return MOTECH_ERR_EXISTS;
    cheat_ops = *cheats;
    lighting_cvars = motech_engine_cvars(engine);
    step_view = hooks->step_view;
    show_slot = hooks->show_slot;
    view_context = hooks->match_context;
    if (!Com_MatchConsoleInit(&match_console, console, hooks->start_match, hooks->end_match, hooks->start_trial,
                              hooks->match_context)) {
        remove_own(console, OWN_COMMANDS);
        return MOTECH_ERR_EXISTS;
    }
    if (!Com_AwardConsoleInit(&award_console, console, hooks->awards, hooks->award_context)) {
        Com_MatchConsoleShutdown(&match_console);
        remove_own(console, OWN_COMMANDS);
        return MOTECH_ERR_EXISTS;
    }
    commands_live = true;
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    for (size_t i = 0; i < LAUNCH_CVARS; ++i) {
        const int status = motech_cvar_observe(cvars, launch_cvars[i].name, launch_changed, cvars);
        if (status != MOTECH_OK) {
            Sys_CommandsUnregister(engine);
            return status;
        }
    }
    /* A +set or a script gave a value before the commands were there to see it change. */
    for (size_t i = 0; i < LAUNCH_CVARS; ++i)
        launch_changed(cvars, motech_cvar_find(cvars, launch_cvars[i].name), "");
    return MOTECH_OK;
}

/**
 * Starts the AI demo the +demo command line option asked for.
 *
 * @param argc Words after +demo.
 * @param argv The words.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of the error buffer.
 * @return True when the demo is queued. False without a word when there is no room for the reason.
 */
bool Sys_CommandsDemo(int argc, const char *const *argv, char *error, size_t capacity) {
    if (!error || !capacity)
        return false;
    if (!commands_live) {
        if (snprintf(error, capacity, "the console commands are not registered") < 0)
            error[0] = '\0';
        return false;
    }
    const bool counted = argc >= 0 && argc <= SYS_DEMO_ARGS;
    const bool wordless = argc && !argv;
    if (!counted || wordless) {
        if (snprintf(error, capacity, "+demo takes 0 to %d words", SYS_DEMO_ARGS) < 0)
            error[0] = '\0';
        return false;
    }
    error[0] = '\0';
    if (!Com_MatchConsoleDemo(&match_console, argc, argv, error, capacity)) {
        if (!error[0])
            if (snprintf(error, capacity, "couldn't start the demo") < 0)
                error[0] = '\0';
        return false;
    }
    return true;
}

/**
 * Removes every command Sys_CommandsRegister added.
 *
 * @param engine Engine whose console took them.
 */
void Sys_CommandsUnregister(MoTechEngine *engine) {
    if (!commands_live || !engine)
        return;
    MoTechConsole *console = motech_engine_console(engine);
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    for (size_t i = 0; i < LAUNCH_CVARS; ++i)
        (void)motech_cvar_unobserve(cvars, launch_cvars[i].name, launch_changed, cvars);
    Com_AwardConsoleShutdown(&award_console);
    Com_MatchConsoleShutdown(&match_console);
    remove_own(console, OWN_COMMANDS);
    commands_live = false;
}
