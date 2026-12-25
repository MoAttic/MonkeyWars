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
    if (!Com_MatchConsoleInit(&match_console, console, hooks->start_match, hooks->end_match, hooks->match_context)) {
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
    Com_AwardConsoleShutdown(&award_console);
    Com_MatchConsoleShutdown(&match_console);
    (void)motech_console_unregister(console, "cheat");
    (void)motech_console_unregister(console, "quit");
    commands_live = false;
}
