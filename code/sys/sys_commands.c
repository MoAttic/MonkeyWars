/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_commands.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "sys_frame.h"
#include "sys_options.h"

static_assert(SYS_DEMO_ARGS == COM_MATCH_DEMO_ARGS, "+demo takes the words the demo command takes");

enum { LINE = 256 };

static Com_MatchConsole match_console;
static Com_AwardConsole award_console;
static SysCheatOps cheat_ops;
static bool commands_live;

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
    (void)vsnprintf(line, sizeof line, format, args);
    va_end(args);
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
            fprintf(stderr, "cvars: cannot register %s\n", launch_cvars[i].name);
            return MOTECH_ERR_INVALID;
        }
    return MOTECH_OK;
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
    if (motech_console_register(console, "quit", quit_command, nullptr, "quit : leave the game and save the settings") !=
        MOTECH_OK)
        return MOTECH_ERR_EXISTS;
    cheat_ops = *cheats;
    if (motech_console_register(console, "cheat", cheat_command, nullptr,
                                "cheat <list|on|off|toggle|unlock> [n|all] : the cartridge cheats") != MOTECH_OK) {
        (void)motech_console_unregister(console, "quit");
        return MOTECH_ERR_EXISTS;
    }
    if (!Com_MatchConsoleInit(&match_console, console, hooks->start_match, hooks->end_match, hooks->start_trial,
                              hooks->match_context)) {
        (void)motech_console_unregister(console, "cheat");
        (void)motech_console_unregister(console, "quit");
        return MOTECH_ERR_EXISTS;
    }
    if (!Com_AwardConsoleInit(&award_console, console, hooks->awards, hooks->award_context)) {
        Com_MatchConsoleShutdown(&match_console);
        (void)motech_console_unregister(console, "cheat");
        (void)motech_console_unregister(console, "quit");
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
        (void)snprintf(error, capacity, "the console commands are not registered");
        return false;
    }
    if (argc < 0 || argc > SYS_DEMO_ARGS || (argc && !argv)) {
        (void)snprintf(error, capacity, "+demo takes 0 to %d words", SYS_DEMO_ARGS);
        return false;
    }
    error[0] = '\0';
    if (!Com_MatchConsoleDemo(&match_console, argc, argv, error, capacity)) {
        if (!error[0])
            (void)snprintf(error, capacity, "couldn't start the demo");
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
    (void)motech_console_unregister(console, "cheat");
    (void)motech_console_unregister(console, "quit");
    commands_live = false;
}
