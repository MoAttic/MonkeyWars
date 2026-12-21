/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_matchspec.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---- the console */

#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
static void say(Com_MatchConsole *console, const char *format, ...) {
    char line[COM_COMMAND_TEXT];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    Com_Print(console->common, line);
}
/* Checks work and, when it holds, makes it the pending spec. */
static bool commit(Com_MatchConsole *console, const char *command, const Com_MatchSpec *work) {
    char err[COM_COMMAND_TEXT - 32];
    if (!Com_MatchSpecValidate(work, err, sizeof err)) {
        say(console, "%s: %s", command, err);
        return false;
    }
    console->spec = *work;
    return true;
}
static void run(Com_MatchConsole *console, const char *command, const Com_MatchSpec *spec) {
    char err[COM_COMMAND_TEXT - 32];
    if (!console->start) {
        say(console, "%s: no game is running", command);
        return;
    }
    if (!console->start(console->context, spec, err, sizeof err))
        say(console, "%s: %s", command, err[0] ? err : "couldn't start the match");
}
/* The one argument of a command, or NULL after printing the usage (argc 1 returns NULL without usage: a query). */
static const char *single(Com_MatchConsole *console, const Com_Command *command, const char *usage, bool *query) {
    *query = command->argc == 1;
    if (command->argc > 2) {
        say(console, "usage: %s", usage);
        return NULL;
    }
    return command->argc == 2 ? command->argv[1] : NULL;
}
static void map_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    bool query;
    const char *value = single(console, command, "map <arena>", &query);
    if (query) {
        say(console, "\"map\" is \"%d %s\"", console->spec.map, Com_MatchLevelName(console->spec.map));
        return;
    }
    char err[COM_COMMAND_TEXT - 32];
    Com_MatchSpec work = console->spec;
    if (!value)
        return;
    if (!Com_MatchSpecSet(&work, COM_MATCH_FIELD_MAP, value, err, sizeof err)) {
        say(console, "map: %s", err);
        return;
    }
    if (commit(console, "map", &work))
        run(console, "map", &console->spec);
}
static void mode_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    bool query;
    const char *value = single(console, command, "mode <fragtag|bloodlust>", &query);
    if (query) {
        say(console, "\"mode\" is \"%d %s\"", console->spec.mode, Com_MatchModeName(console->spec.mode));
        return;
    }
    char err[COM_COMMAND_TEXT - 32];
    Com_MatchSpec work = console->spec;
    if (!value)
        return;
    if (!Com_MatchSpecSet(&work, COM_MATCH_FIELD_MODE, value, err, sizeof err))
        say(console, "mode: %s", err);
    else
        (void)commit(console, "mode", &work);
}
static void players_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    bool query;
    const char *value = single(console, command, "players <0-4>", &query);
    if (query) {
        say(console, "\"players\" is \"%d\" (bots \"%d\")", console->spec.players, console->spec.bots);
        return;
    }
    char err[COM_COMMAND_TEXT - 32];
    Com_MatchSpec work = console->spec;
    if (!value)
        return;
    if (!Com_MatchSpecSet(&work, COM_MATCH_FIELD_PLAYERS, value, err, sizeof err)) {
        say(console, "players: %s", err);
        return;
    }
    /* Quickmatch fills the seats the humans leave; a demo keeps its bot count when it is a demo count. */
    if (work.players)
        work.bots = COM_MATCH_SEATS - work.players;
    else if (work.bots < COM_MATCH_BOTS_MIN)
        work.bots = COM_MATCH_SEATS;
    (void)commit(console, "players", &work);
}
static void bots_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    bool query;
    const char *value = single(console, command, "bots <0-4>", &query);
    if (query) {
        say(console, "\"bots\" is \"%d\"", console->spec.bots);
        return;
    }
    char err[COM_COMMAND_TEXT - 32];
    Com_MatchSpec work = console->spec;
    if (!value)
        return;
    if (!Com_MatchSpecSet(&work, COM_MATCH_FIELD_BOTS, value, err, sizeof err))
        say(console, "bots: %s", err);
    else
        (void)commit(console, "bots", &work);
}
static void weapons_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    bool query;
    const char *value = single(console, command, "weapons <weapon,...>", &query);
    if (query) {
        char list[32];
        (void)Com_MatchSeatsFormat(console->spec.weapons, list, sizeof list);
        say(console, "\"weapons\" is \"%s\"", list);
        return;
    }
    char err[COM_COMMAND_TEXT - 32];
    Com_MatchSpec work = console->spec;
    if (!value)
        return;
    if (!Com_MatchSpecSet(&work, COM_MATCH_FIELD_WEAPONS, value, err, sizeof err))
        say(console, "weapons: %s", err);
    else
        (void)commit(console, "weapons", &work);
}
/* A pending spec number: views and skill, no cross field rule beyond Validate. */
static void number_command(Com_MatchConsole *console, const Com_Command *command, const char *name, const char *usage,
                           Com_MatchField field, int current) {
    bool query;
    const char *value = single(console, command, usage, &query);
    if (query) {
        say(console, "\"%s\" is \"%d\"", name, current);
        return;
    }
    char err[COM_COMMAND_TEXT - 32];
    Com_MatchSpec work = console->spec;
    if (!value)
        return;
    if (!Com_MatchSpecSet(&work, field, value, err, sizeof err))
        say(console, "%s: %s", name, err);
    else
        (void)commit(console, name, &work);
}
static void views_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    number_command(console, command, "views", "views <0-4>", COM_MATCH_FIELD_VIEWPORTS,
                   console->spec.viewports);
}
static void skill_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    number_command(console, command, "skill", "skill <0-4>", COM_MATCH_FIELD_DIFFICULTY,
                   console->spec.difficulty);
}
static void timelimit_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    number_command(console, command, "timelimit", "timelimit <0-120>", COM_MATCH_FIELD_MINUTES,
                   console->spec.minutes);
}
static void fraglimit_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    number_command(console, command, "fraglimit", "fraglimit <0-999>", COM_MATCH_FIELD_FRAGS,
                   console->spec.frag_limit);
}
static void taglimit_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    number_command(console, command, "taglimit", "taglimit <0-999>", COM_MATCH_FIELD_TAGS, console->spec.tag_limit);
}
static void characters_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    bool query;
    const char *value = single(console, command, "characters <id,...>", &query);
    if (query) {
        char list[32];
        (void)Com_MatchSeatsFormat(console->spec.characters, list, sizeof list);
        say(console, "\"characters\" is \"%s\"", list);
        return;
    }
    char err[COM_COMMAND_TEXT - 32];
    Com_MatchSpec work = console->spec;
    if (!value)
        return;
    if (!Com_MatchSpecSet(&work, COM_MATCH_FIELD_CHARACTERS, value, err, sizeof err))
        say(console, "characters: %s", err);
    else
        (void)commit(console, "characters", &work);
}
static void demo_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    bool query;
    const char *value = single(console, command, "demo [index]", &query);
    Com_MatchSpec work = console->spec;
    if (command->argc > 2)
        return;
    if (value) {
        int index;
        if (!Com_MatchParseInt(value, 0, COM_MATCH_DEMOS - 1, &index) || !Com_MatchSpecDemo((size_t)index, &work)) {
            say(console, "demo: no such demo \"%s\"", value);
            return;
        }
    } else {
        work.players = 0;
        if (work.bots < COM_MATCH_BOTS_MIN)
            work.bots = COM_MATCH_SEATS;
    }
    char err[COM_COMMAND_TEXT - 32];
    if (!Com_MatchSpecValidate(&work, err, sizeof err)) {
        say(console, "demo: %s", err);
        return;
    }
    run(console, "demo", &work);
}
static void matchspec_command(void *context, const Com_Command *command) {
    Com_MatchConsole *console = context;
    char line[COM_COMMAND_TEXT];
    (void)command;
    if (Com_MatchSpecFormat(&console->spec, line, sizeof line))
        Com_Print(console->common, line);
}

static const struct {
    const char *name, *help;
    Com_CommandFn function;
} match_commands[] = {
    {"map", "map <arena> : set the match arena by id or name", map_command},
    {"mode", "mode <fragtag|bloodlust> : set the match mode", mode_command},
    {"players", "players <0-4> : set human players, bots fill the rest", players_command},
    {"bots", "bots <0-4> : set bot count, a demo needs 2-4", bots_command},
    {"weapons", "weapons <weapon,...> : set one weapon per seat, - for default", weapons_command},
    {"views", "views <0-4> : set demo split screen views, 0 for default", views_command},
    {"skill", "skill <0-4> : set bot skill, 0 easiest, 4 hardest", skill_command},
    {"timelimit", "timelimit <0-120> : set the match time limit in minutes, 0 for none", timelimit_command},
    {"fraglimit", "fraglimit <0-999> : set the frags that win a Blood Lust match, 0 for none", fraglimit_command},
    {"taglimit", "taglimit <0-999> : set the tags that win a Frag Tag match, 0 for none", taglimit_command},
    {"characters", "characters <id,...> : set one character 0-18 per seat, - for random", characters_command},
    {"demo", "demo [index] : start a bots only demo, index 0-11", demo_command},
    {"matchspec", "matchspec : print the pending match spec", matchspec_command},
};
#define MATCH_COMMANDS (sizeof match_commands / sizeof match_commands[0])

bool Com_MatchConsoleInit(Com_MatchConsole *console, Com_Context *common, Com_MatchStartFn start, void *context) {
    if (!console || !common)
        return false;
    *console = (Com_MatchConsole){.common = common, .start = start, .context = context};
    Com_MatchSpecDefault(&console->spec);
    for (size_t i = 0; i < MATCH_COMMANDS; ++i)
        if (Com_CommandFind(&common->commands, match_commands[i].name))
            return false;
    for (size_t i = 0; i < MATCH_COMMANDS; ++i)
        if (!Com_CommandRegisterHelp(&common->commands, match_commands[i].name, match_commands[i].help,
                                     match_commands[i].function, console)) {
            while (i--)
                (void)Com_CommandUnregister(&common->commands, match_commands[i].name);
            return false;
        }
    return true;
}
void Com_MatchConsoleShutdown(Com_MatchConsole *console) {
    if (!console || !console->common)
        return;
    for (size_t i = 0; i < MATCH_COMMANDS; ++i) {
        const Com_CommandEntry *entry = Com_CommandFind(&console->common->commands, match_commands[i].name);
        if (entry && entry->context == console)
            (void)Com_CommandUnregister(&console->common->commands, match_commands[i].name);
    }
}
