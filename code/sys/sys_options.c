/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_options.h"

#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_seat.h"
#include "sys_commands.h"
#include "sys_cvars.h"
#include "qcommon/com_format.h"

/** One cvar a run line item changed: what to put back and what the item stored. */
typedef struct SysOverride {
    char name[64];
    char prior[128];
    char applied[128];
} SysOverride;

enum { SYS_OVERRIDE_MAX = SYS_RUN_ITEMS + 8 };
static SysOverride overrides[SYS_OVERRIDE_MAX];
static size_t override_count;

[[gnu::format(printf, 4, 5)]] static bool refuse(char *error, size_t capacity, const char *program, const char *format,
                                                 ...);

/**
 * Writes one refusal line.
 *
 * @param error Destination buffer.
 * @param capacity Buffer size.
 * @param program Program name.
 * @param format Message after the program name, printf style.
 * @return Always false, so a caller returns it directly.
 */
static bool refuse(char *error, size_t capacity, const char *program, const char *format, ...) {
    char line[256];
    va_list args;
    va_start(args, format);
    /* A cut refusal still says why, only a formatting error leaves none. */
    if (vsnprintf(line, sizeof line, format, args) < 0)
        line[0] = '\0';
    va_end(args);
    Com_Text(error, capacity, "%s: %s", program, line);
    return false;
}

/** The command line while it is read. */
typedef struct ArgReader {
    int argc;
    char **argv;
    int at; /* the argument being read */
    const char *program;
    char *error;
    size_t capacity;
} ArgReader;

/**
 * Reads +set NAME VALUE or +exec FILE.
 *
 * @param r The command line. It moves to the last word of the item.
 * @param options Receives the item.
 * @return False with the refusal line written.
 */
static bool take_run_item(ArgReader *r, SysOptions *options) {
    const char *arg = r->argv[r->at];
    const bool exec = arg[1] == 'e';
    const int needed = exec ? 1 : 2;
    if (r->at + needed >= r->argc)
        return refuse(r->error, r->capacity, r->program, "%s needs its arguments", arg);
    if (options->item_count == SYS_RUN_ITEMS)
        return refuse(r->error, r->capacity, r->program, "too many + items at %s", arg);
    options->items[options->item_count++] =
        (SysRunItem){.exec = exec, .name = r->argv[r->at + 1], .value = exec ? nullptr : r->argv[r->at + 2]};
    r->at += needed;
    return true;
}

/**
 * Reads +demo and the words after it.
 *
 * @param r The command line. It moves to the last word of the demo.
 * @param options Receives the words.
 * @return False with the refusal line written.
 */
static bool take_demo(ArgReader *r, SysOptions *options) {
    if (options->demo)
        return refuse(r->error, r->capacity, r->program, "+demo is given once");
    options->demo = true;
    while (r->at + 1 < r->argc && r->argv[r->at + 1][0] != '+' && r->argv[r->at + 1][0] != '-') {
        if (options->demo_count == SYS_DEMO_ARGS)
            return refuse(r->error, r->capacity, r->program, "+demo takes at most %d words", SYS_DEMO_ARGS);
        options->demo_args[options->demo_count++] = r->argv[++r->at];
    }
    return true;
}

/**
 * Reads an option that is one word.
 *
 * @param arg The word.
 * @param options Receives it.
 * @return False for any other word.
 */
static bool take_flag(const char *arg, SysOptions *options) {
    if (!strcmp(arg, "+quit"))
        options->quit = true;
    else if (!strcmp(arg, "--portable"))
        options->portable = true;
    else if (!strcmp(arg, "--version"))
        options->version = true;
    else if (!strcmp(arg, "--help") || !strcmp(arg, "-h"))
        options->help = true;
    else
        return false;
    return true;
}

/**
 * Reads an option with a path, as two words or as --name=path.
 *
 * @param r The command line. It moves to the path when that is a word of its own.
 * @param name Name of the option.
 * @param out Receives the path.
 * @return False for another option or one with no path.
 */
static bool take_path(ArgReader *r, const char *name, const char **out) {
    const char *arg = r->argv[r->at];
    const size_t length = strlen(name);
    if (strncmp(arg, name, length) != 0)
        return false;
    if (arg[length] == '=' && arg[length + 1]) {
        *out = arg + length + 1;
        return true;
    }
    const char *value = r->at + 1 < r->argc ? r->argv[r->at + 1] : nullptr;
    if (arg[length] || !value || !value[0])
        return false;
    *out = value;
    ++r->at;
    return true;
}

/**
 * Parses the command line into options.
 *
 * @param argc Argument count.
 * @param argv Argument vector.
 * @param options Receives the options.
 * @param error Receives the refusal line.
 * @param capacity Size of the error buffer.
 * @return True when every word was understood.
 */
bool Sys_OptionsParse(int argc, char **argv, SysOptions *options, char *error, size_t capacity) {
    *options = (SysOptions){0};
    const char *program = argc > 0 ? argv[0] : "monkeywars";
    ArgReader r = {.argc = argc, .argv = argv, .program = program, .error = error, .capacity = capacity};
    for (r.at = 1; r.at < argc; ++r.at) {
        const char *arg = argv[r.at];
        if (!arg)
            return refuse(error, capacity, program, "argument %d is missing", r.at);
        if (!strcmp(arg, "+set") || !strcmp(arg, "+exec")) {
            if (!take_run_item(&r, options))
                return false;
        } else if (!strcmp(arg, "+demo")) {
            if (!take_demo(&r, options))
                return false;
        } else if (!take_flag(arg, options) && !take_path(&r, "--rom", &options->rom) &&
                   !take_path(&r, "--user-dir", &options->user_dir)) {
            if (arg[0] != '-')
                return refuse(error, capacity, program, "the ROM is passed with --rom PATH, got %s", arg);
            return refuse(error, capacity, program, "unknown or incomplete option %s (see --help)", arg);
        }
    }
    return true;
}

/**
 * Prints the usage text.
 *
 * @param out Destination stream.
 * @param program Program name.
 */
void Sys_OptionsUsage(FILE *out, const char *program) {
    (void)fprintf(out,
            "usage: %s [--rom PATH] [--user-dir PATH] [--portable] [--version] [--help]\n"
            "          [+set NAME VALUE] [+exec FILE] [+demo [PLAYERS [CAMERAS [ARENA [MODE]]]]] [+quit]\n"
            "  --portable        keep settings, saves and extracted packs in the user folder beside the executable\n"
            "  --rom PATH        install this cartridge dump into the user folder\n"
            "  --user-dir PATH   user folder (assets, saves, config, logs) instead of the default one\n"
            "  --version         print the version and exit\n"
            "  --help, -h        print this text and exit\n"
            "  +set NAME VALUE   set a variable for this run only, never archived (r_windowWidth, r_fpsUnlock, ...)\n"
            "  +exec FILE        run a script of console commands after config.cfg\n"
            "  +demo [PLAYERS [CAMERAS [ARENA [MODE]]]]   start an AI attract demo: 2-" COM_SEAT_MAX_TEXT
            " bots, up to one camera each\n"
            "  +quit             start up, install any ROM in the roms inbox, then exit 0 without playing\n"
            "exit: 0 ok, 1 runtime failure, 2 usage, 3 game data or mod missing, or ROM or mod refused,\n"
            "      4 broken install\n",
            program);
}

/**
 * Sets one cvar for this run and remembers the value to put back.
 *
 * @param cvars Registry that takes the value.
 * @param name Cvar name.
 * @param value New text.
 * @param error Receives the refusal line.
 * @param capacity Size of the error buffer.
 * @return True when the cvar took the value.
 */
static bool set_for_run(MoTechCvarRegistry *cvars, const char *name, const char *value, char *error, size_t capacity) {
    const MoTechCvar *cvar = motech_cvar_find(cvars, name);
    if (!cvar) {
        Com_Text(error, capacity, "runline: unknown cvar: %s", name);
        return false;
    }
    SysOverride *slot = nullptr;
    for (size_t i = 0; i < override_count; ++i)
        if (!strcmp(overrides[i].name, cvar->name))
            slot = &overrides[i];
    /* A new entry counts only once the cvar took the value, so a refused item leaves nothing to put back. */
    SysOverride fresh = {0};
    if (!slot) {
        if (override_count == SYS_OVERRIDE_MAX || strlen(cvar->name) >= sizeof fresh.name ||
            strlen(cvar->string) >= sizeof fresh.prior) {
            Com_Text(error, capacity, "cannot keep the archived value of %s", name);
            return false;
        }
        Com_Text(fresh.name, sizeof fresh.name, "%s", cvar->name);
        Com_Text(fresh.prior, sizeof fresh.prior, "%s", cvar->string);
    }
    /* Release compares the whole stored text, so a value too long to remember would be archived. */
    if (strlen(value) >= sizeof fresh.applied) {
        Com_Text(error, capacity, "%s refused the value \"%.64s\": too long", name, value);
        return false;
    }
    if (motech_cvar_set(cvars, name, value) != MOTECH_OK) {
        Com_Text(error, capacity, "%s refused the value \"%.64s\"", name, value);
        return false;
    }
    if (!slot) {
        slot = &overrides[override_count++];
        *slot = fresh;
    }
    /* The registry may store another text than the one asked, so release compares with what it holds. */
    const MoTechCvar *stored = motech_cvar_find(cvars, name);
    if (!stored) {
        Com_Text(error, capacity, "runline: unknown cvar: %s", name);
        return false;
    }
    Com_Text(slot->applied, sizeof slot->applied, "%s", stored->string);
    return true;
}

/**
 * Applies the options to a booted engine.
 *
 * @param engine Engine whose cvars and console take the values.
 * @param options Parsed options.
 * @param error Receives the refusal line.
 * @param capacity Size of the error buffer.
 * @return True when every item applied.
 */
bool Sys_OptionsApply(MoTechEngine *engine, const SysOptions *options, char *error, size_t capacity) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    for (size_t i = 0; i < options->item_count; ++i) {
        const SysRunItem *item = &options->items[i];
        if (item->exec) {
            char line[300];
            /* A cut line would run another file, and a quote or a line break would end the name early. */
            const int length = snprintf(line, sizeof line, "exec \"%s\"", item->name);
            if (length < 0 || (size_t)length >= sizeof line || strpbrk(item->name, "\"\r\n")) {
                Com_Text(error, capacity, "the script name is too long or holds a quote or line break");
                return false;
            }
            if (motech_console_exec(motech_engine_console(engine), line) != MOTECH_OK) {
                Com_Text(error, capacity, "cannot run the script %s", item->name);
                return false;
            }
        } else if (!set_for_run(cvars, item->name, item->value, error, capacity)) {
            return false;
        }
    }
    return true;
}

/**
 * Applies the +set items that the plugins may read while they register. A launch cvar waits for Sys_OptionsApply, which
 * runs once the commands watch it.
 *
 * @param engine Engine whose cvars take the values.
 * @param options Parsed options.
 * @param error Receives the refusal line.
 * @param capacity Size of the error buffer.
 * @return True when every item applied.
 */
bool Sys_OptionsSet(MoTechEngine *engine, const SysOptions *options, char *error, size_t capacity) {
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    for (size_t i = 0; i < options->item_count; ++i) {
        const SysRunItem *item = &options->items[i];
        const bool later = strcmp(item->name, SYS_CVAR_TRIAL) == 0 || strcmp(item->name, SYS_CVAR_BOSS) == 0;
        if (!item->exec && !later &&
            !set_for_run(cvars, item->name, item->value, error, capacity))
            return false;
    }
    return true;
}

/**
 * Restores the archived value of every cvar a run line item changed, unless it changed again since.
 *
 * @param cvars Registry that took the values.
 */
void Sys_OptionsRelease(MoTechCvarRegistry *cvars) {
    for (size_t i = 0; i < override_count; ++i) {
        const MoTechCvar *cvar = motech_cvar_find(cvars, overrides[i].name);
        if (cvar && !strcmp(cvar->string, overrides[i].applied))
            (void)motech_cvar_set_force(cvars, overrides[i].name, overrides[i].prior);
    }
    override_count = 0;
}
