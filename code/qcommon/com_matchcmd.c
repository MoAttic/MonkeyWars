/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "com_matchspec.h"

enum { LINE = COM_MATCH_TEXT_BYTES, ERR = 224 };

[[gnu::format(printf, 2, 3)]] static void say(const Com_MatchConsole *match, const char *format, ...);

/**
 * Prints one formatted line on the console.
 *
 * @param match The match console.
 * @param format printf format.
 */
static void say(const Com_MatchConsole *match, const char *format, ...) {
    char line[LINE];
    va_list args;
    va_start(args, format);
    if (vsnprintf(line, sizeof line, format, args) < 0)
        line[0] = '\0';
    va_end(args);
    motech_console_print(match->console, line);
}

/**
 * Checks the working spec and, when it holds, makes it the pending spec.
 *
 * @param match The match console.
 * @param command Command name for the refusal line.
 * @param work Spec to check.
 * @return True when the spec became the pending one.
 */
static bool commit(Com_MatchConsole *match, const char *command, const Com_MatchSpec *work) {
    char err[ERR];
    if (!Com_MatchSpecValidate(work, err, sizeof err)) {
        say(match, "%s: %s", command, err);
        return false;
    }
    match->spec = *work;
    return true;
}

/**
 * Hands a validated spec to the start callback and says why when it refuses.
 *
 * @param match The match console.
 * @param command Command name for the refusal line.
 * @param spec Spec to run.
 */
static void run(const Com_MatchConsole *match, const char *command, const Com_MatchSpec *spec) {
    char err[ERR] = "";
    if (!match->start) {
        say(match, "%s: no game is running", command);
        return;
    }
    if (!match->start(match->context, spec, err, sizeof err))
        say(match, "%s: %s", command, err[0] ? err : "couldn't start the match");
}

/**
 * Reads the one argument of a command.
 *
 * @param match The match console.
 * @param argc Argument count with the command name.
 * @param argv Arguments with the command name first.
 * @param usage Usage line printed when there are too many arguments.
 * @param query Set when there is no argument, which asks for the current value.
 * @return The argument, or nullptr for a query or after printing the usage.
 */
static const char *single(const Com_MatchConsole *match, int argc, const char *const *argv, const char *usage,
                          bool *query) {
    *query = argc == 1;
    if (argc > 2) {
        say(match, "usage: %s", usage);
        return nullptr;
    }
    return argc == 2 ? argv[1] : nullptr;
}

/**
 * Sets one field of the pending spec from the command argument and commits it.
 *
 * @param match The match console.
 * @param name Command name.
 * @param value Argument text.
 * @param field Field the command sets.
 * @param fill_seats True when the seat counts follow the field (players).
 */
static void set_field(Com_MatchConsole *match, const char *name, const char *value, Com_MatchField field,
                      bool fill_seats) {
    char err[ERR];
    Com_MatchSpec work = match->spec;
    if (!Com_MatchSpecSet(&work, field, value, err, sizeof err)) {
        say(match, "%s: %s", name, err);
        return;
    }
    /* Quickmatch fills the humans' match up to four; a demo keeps its bot count when it is a demo count. */
    if (fill_seats) {
        if (work.players)
            work.bots = work.players < COM_MATCH_FILL ? COM_MATCH_FILL - work.players : 0;
        else if (work.bots < COM_MATCH_BOTS_MIN)
            work.bots = COM_MATCH_FILL;
    }
    (void)commit(match, name, &work);
}

/**
 * The map command: prints or sets the arena and starts the match.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void map_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    bool query;
    const char *value = single(match, argc, argv, "map <arena>", &query);
    if (query) {
        if (match->spec.map < COM_MATCH_LEVELS)
            say(match, "\"map\" is \"%d %s\"", match->spec.map, Com_MatchLevelName(match->spec.map));
        else
            say(match, "\"map\" is \"%s\"", Com_MatchLevelName(match->spec.map));
        return;
    }
    if (!value)
        return;
    char err[ERR];
    Com_MatchSpec work = match->spec;
    if (!Com_MatchSpecSet(&work, COM_MATCH_FIELD_MAP, value, err, sizeof err)) {
        say(match, "map: %s", err);
        return;
    }
    if (commit(match, "map", &work))
        run(match, "map", &match->spec);
}

/**
 * The mode command: prints or sets the match mode.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void mode_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    bool query;
    const char *value = single(match, argc, argv, "mode <fragtag|bloodlust>", &query);
    if (query)
        say(match, "\"mode\" is \"%d %s\"", match->spec.mode, Com_MatchModeName(match->spec.mode));
    else if (value)
        set_field(match, "mode", value, COM_MATCH_FIELD_MODE, false);
}

/**
 * The players command: prints or sets the human seats, the bots fill the rest.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void players_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    bool query;
    const char *value = single(match, argc, argv, "players <0-" COM_SEAT_LOCAL_MAX_TEXT ">", &query);
    if (query)
        say(match, "\"players\" is \"%d\" (bots \"%d\")", match->spec.players, match->spec.bots);
    else if (value)
        set_field(match, "players", value, COM_MATCH_FIELD_PLAYERS, true);
}

/**
 * Prints or sets a number field of the pending spec: bots, views, skill and the three limits.
 *
 * @param match The match console.
 * @param argc Argument count.
 * @param argv Arguments.
 * @param name Command name.
 * @param usage Usage line.
 * @param field Field the command sets.
 * @param current Current value shown by a query.
 */
static void number_command(Com_MatchConsole *match, int argc, const char *const *argv, const char *name,
                           const char *usage, Com_MatchField field, int current) {
    bool query;
    const char *value = single(match, argc, argv, usage, &query);
    if (query)
        say(match, "\"%s\" is \"%d\"", name, current);
    else if (value)
        set_field(match, name, value, field, false);
}

/**
 * Prints or sets a seat list field: weapons and characters.
 *
 * @param match The match console.
 * @param argc Argument count.
 * @param argv Arguments.
 * @param name Command name.
 * @param usage Usage line.
 * @param field Field the command sets.
 * @param seats Seat values shown by a query.
 */
static void seats_command(Com_MatchConsole *match, int argc, const char *const *argv, const char *name,
                          const char *usage, Com_MatchField field, const int *seats) {
    bool query;
    const char *value = single(match, argc, argv, usage, &query);
    if (query) {
        char list[COM_MATCH_SEATS * COM_MATCH_NAME_BYTES];
        if (field == COM_MATCH_FIELD_CHARACTERS)
            (void)Com_MatchCharactersFormat(seats, list, sizeof list);
        else
            (void)Com_MatchWeaponsFormat(seats, list, sizeof list);
        say(match, "\"%s\" is \"%s\"", name, list);
    } else if (value) {
        set_field(match, name, value, field, false);
    }
}

/**
 * The bots command.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void bots_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    number_command(match, argc, argv, "bots", "bots <0-" COM_SEAT_MAX_TEXT ">", COM_MATCH_FIELD_BOTS, match->spec.bots);
}

/**
 * The weapons command.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void weapons_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    seats_command(match, argc, argv, "weapons", "weapons <weapon,...>", COM_MATCH_FIELD_WEAPONS, match->spec.weapons);
}

/**
 * The characters command.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void characters_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    seats_command(match, argc, argv, "characters", "characters <id|pack:character,...>", COM_MATCH_FIELD_CHARACTERS,
                  match->spec.characters);
}

/**
 * The views command.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void views_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    number_command(match, argc, argv, "views", "views <0-" COM_SEAT_MAX_TEXT ">", COM_MATCH_FIELD_VIEWPORTS,
                   match->spec.viewports);
}

/**
 * The skill command.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void skill_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    number_command(match, argc, argv, "skill", "skill <0-4>", COM_MATCH_FIELD_DIFFICULTY, match->spec.difficulty);
}

/**
 * The timelimit command.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void timelimit_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    number_command(match, argc, argv, "timelimit", "timelimit <0-120>", COM_MATCH_FIELD_MINUTES, match->spec.minutes);
}

/**
 * The fraglimit command.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void fraglimit_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    number_command(match, argc, argv, "fraglimit", "fraglimit <0-999>", COM_MATCH_FIELD_FRAGS, match->spec.frag_limit);
}

/**
 * The taglimit command.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void taglimit_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    number_command(match, argc, argv, "taglimit", "taglimit <0-999>", COM_MATCH_FIELD_TAGS, match->spec.tag_limit);
}

/**
 * The endmatch command: ends the match in play.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments, unused.
 */
static void endmatch_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    (void)argv;
    const Com_MatchConsole *match = user;
    char err[ERR] = "";
    if (argc != 1)
        say(match, "usage: endmatch");
    else if (!match->end)
        say(match, "endmatch: no game is running");
    else if (!match->end(match->context, err, sizeof err))
        say(match, "endmatch: %s", err[0] ? err : "couldn't end the match");
}

/**
 * The demo command: starts a bots only demo, the next index or the pending spec with no human seat.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void demo_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    char err[ERR] = "";
    if (!Com_MatchConsoleDemo(match, argc - 1, argv + 1, err, sizeof err))
        say(match, "demo: %s", err[0] ? err : "couldn't start the demo");
}

/** Gives the caller the reason of a refusal. */
static void refuse_with(char *err, size_t err_size, const char *reason) {
    if (snprintf(err, err_size, "%s", reason) < 0 && err_size)
        err[0] = '\0';
}

/**
 * Runs the demo arguments on the pending spec and hands the result to the start callback.
 *
 * @param match The match console.
 * @param argc Argument count without the command name.
 * @param argv Arguments without the command name.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the demo was handed to start.
 */
bool Com_MatchConsoleDemo(Com_MatchConsole *match, int argc, const char *const *argv, char *err, size_t err_size) {
    Com_MatchSpec work = match->spec;
    if (!Com_MatchSpecDemoArgs(&work, argc, argv, err, err_size))
        return false;
    if (!match->start) {
        refuse_with(err, err_size, "no game is running");
        return false;
    }
    return match->start(match->context, &work, err, err_size);
}

/**
 * The trial command: launches a one player trial.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void trial_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    char err[ERR] = "";
    if (argc < 2 || argc > 3)
        say(match, "usage: trial <0-35> [character]");
    else if (!Com_MatchConsoleTrial(match, false, argc - 1, argv + 1, err, sizeof err))
        say(match, "trial: %s", err[0] ? err : "couldn't start the trial");
}

/**
 * The boss command: launches the trial of a boss.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count.
 * @param argv Arguments.
 */
static void boss_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Com_MatchConsole *match = user;
    char err[ERR] = "";
    if (argc < 2 || argc > 3)
        say(match, "usage: boss <bastille|mantid|symbiont|talset> [character]");
    else if (!Com_MatchConsoleTrial(match, true, argc - 1, argv + 1, err, sizeof err))
        say(match, "boss: %s", err[0] ? err : "couldn't start the boss fight");
}

/**
 * Parses a trial or boss launch and hands it to the start callback.
 *
 * @param match The match console.
 * @param boss True for a boss name, false for a trial number.
 * @param argc Argument count without the command name, 1 or 2.
 * @param argv The target and the optional character.
 * @param err Receives the reason of a refusal.
 * @param err_size Size of err.
 * @return True when the launch was handed to start_trial.
 */
bool Com_MatchConsoleTrial(Com_MatchConsole *match, bool boss, int argc, const char *const *argv, char *err,
                           size_t err_size) {
    Com_TrialSpec spec;
    if (argc < 1 || argc > 2) {
        refuse_with(err, err_size, "takes a target and an optional character");
        return false;
    }
    const char *character = argc > 1 ? argv[1] : nullptr;
    if (!Com_TrialSpecParse(&spec, boss, argv[0], character, err, err_size))
        return false;
    if (!match->start_trial) {
        refuse_with(err, err_size, "no game is running");
        return false;
    }
    return match->start_trial(match->context, &spec, err, err_size);
}

/**
 * The matchspec command: prints the pending spec on one line.
 *
 * @param console The console that ran it.
 * @param user The Com_MatchConsole.
 * @param argc Argument count, unused.
 * @param argv Arguments, unused.
 */
static void matchspec_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    (void)argc;
    (void)argv;
    const Com_MatchConsole *match = user;
    char line[LINE];
    if (Com_MatchSpecFormat(&match->spec, line, sizeof line))
        motech_console_print(match->console, line);
}

static const struct {
    const char *name, *help;
    MoTechCmdFn function;
} match_commands[] = {
    {"map", "map <arena> : set the match arena by id or name", map_command},
    {"mode", "mode <fragtag|bloodlust> : set the match mode", mode_command},
    {"players", "players <0-" COM_SEAT_LOCAL_MAX_TEXT "> : set human players, bots fill up to four fighters", players_command},
    {"bots",
     "bots <0-" COM_SEAT_MAX_TEXT "> : set bot count, at most " COM_SEAT_MAX_TEXT
     " fighters, a demo needs 2-" COM_SEAT_MAX_TEXT,
     bots_command},
    {"weapons", "weapons <weapon,...> : set one weapon per seat, - for default", weapons_command},
    {"views", "views <0-" COM_SEAT_MAX_TEXT "> : set the camera count, 0 for one per bot of a demo, up to 4", views_command},
    {"skill", "skill <0-4> : set bot skill, 0 easiest, 4 hardest", skill_command},
    {"timelimit", "timelimit <0-120> : set the match time limit in minutes, 0 for none", timelimit_command},
    {"fraglimit", "fraglimit <0-999> : set the frags that win a Blood Lust match, 0 for none", fraglimit_command},
    {"taglimit", "taglimit <0-999> : set the tags that win a Frag Tag match, 0 for none", taglimit_command},
    {"characters", "characters <id,...> : set one character per seat, 0-18 or pack:character, - for random", characters_command},
    {"demo",
     "demo [players [cameras [arena [mode]]]] : start a bots only demo, players 2-" COM_SEAT_MAX_TEXT
     " bots, cameras 1 to players",
     demo_command},
    {"trial", "trial <0-35> [character] : start a one player trial", trial_command},
    {"boss", "boss <bastille|mantid|symbiont|talset> [character] : start a boss fight", boss_command},
    {"matchspec", "matchspec : print the pending match spec", matchspec_command},
    {"endmatch", "endmatch : end the match in play as its time limit does", endmatch_command},
};
#define MATCH_COMMANDS (sizeof match_commands / sizeof match_commands[0])

/**
 * Registers the match commands through motech_console_register.
 *
 * @param match Match console state, kept alive by the caller.
 * @param console Console that takes the commands.
 * @param start Callback that starts a validated match.
 * @param end Callback that ends the match in play.
 * @param start_trial Callback that launches a trial.
 * @param context Passed to every callback.
 * @return True when every command registered, false with none registered otherwise.
 */
bool Com_MatchConsoleInit(Com_MatchConsole *match, MoTechConsole *console, Com_MatchStartFn start, Com_MatchEndFn end,
                          Com_TrialStartFn start_trial, void *context) {
    if (!match || !console)
        return false;
    *match = (Com_MatchConsole){
        .console = console, .start = start, .end = end, .start_trial = start_trial, .context = context};
    Com_MatchSpecDefault(&match->spec);
    for (size_t i = 0; i < MATCH_COMMANDS; ++i)
        if (motech_console_has_command(console, match_commands[i].name)) {
            match->console = nullptr; /* nothing is registered, so a later shutdown must remove nothing */
            return false;
        }
    for (size_t i = 0; i < MATCH_COMMANDS; ++i)
        if (motech_console_register(console, match_commands[i].name, match_commands[i].function, match,
                                    match_commands[i].help) != MOTECH_OK) {
            while (i--)
                (void)motech_console_unregister(console, match_commands[i].name);
            match->console = nullptr;
            return false;
        }
    return true;
}

/**
 * Removes the match commands from the console.
 *
 * @param match Match console state that registered them.
 */
void Com_MatchConsoleShutdown(Com_MatchConsole *match) {
    if (!match || !match->console)
        return;
    for (size_t i = 0; i < MATCH_COMMANDS; ++i)
        (void)motech_console_unregister(match->console, match_commands[i].name);
    match->console = nullptr;
}
