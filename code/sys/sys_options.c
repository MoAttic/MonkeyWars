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
    (void)vsnprintf(line, sizeof line, format, args);
    va_end(args);
    (void)snprintf(error, capacity, "%s: %s", program, line);
    return false;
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
    for (int i = 1; i < argc; ++i) {
        const char *arg = argv[i];
        const char *value = i + 1 < argc ? argv[i + 1] : nullptr;
        if (!arg)
            return refuse(error, capacity, program, "argument %d is missing", i);
        if (!strcmp(arg, "+set") || !strcmp(arg, "+exec")) {
            const bool exec = arg[1] == 'e';
            const int needed = exec ? 1 : 2;
            if (i + needed >= argc)
                return refuse(error, capacity, program, "%s needs its arguments", arg);
            if (options->item_count == SYS_RUN_ITEMS)
                return refuse(error, capacity, program, "too many + items at %s", arg);
            options->items[options->item_count++] =
                (SysRunItem){.exec = exec, .name = argv[i + 1], .value = exec ? nullptr : argv[i + 2]};
            i += needed;
        } else if (!strcmp(arg, "+demo")) {
            if (options->demo)
                return refuse(error, capacity, program, "+demo is given once");
            options->demo = true;
            while (i + 1 < argc && argv[i + 1][0] != '+' && argv[i + 1][0] != '-') {
                if (options->demo_count == SYS_DEMO_ARGS)
                    return refuse(error, capacity, program, "+demo takes at most %d words", SYS_DEMO_ARGS);
                options->demo_args[options->demo_count++] = argv[++i];
            }
        } else if (!strcmp(arg, "+quit")) {
            options->quit = true;
        } else if (!strcmp(arg, "--portable")) {
            options->portable = true;
        } else if (!strcmp(arg, "--version")) {
            options->version = true;
        } else if (!strcmp(arg, "--help") || !strcmp(arg, "-h")) {
            options->help = true;
        } else if (!strcmp(arg, "--rom") && value && value[0]) {
            options->rom = value;
            ++i;
        } else if (!strncmp(arg, "--rom=", 6) && arg[6]) {
            options->rom = arg + 6;
        } else if (!strcmp(arg, "--user-dir") && value && value[0]) {
            options->user_dir = value;
            ++i;
        } else if (!strncmp(arg, "--user-dir=", 11) && arg[11]) {
            options->user_dir = arg + 11;
        } else if (arg[0] != '-') {
            return refuse(error, capacity, program, "the ROM is passed with --rom PATH, got %s", arg);
        } else {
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
            "exit: 0 ok, 1 runtime failure, 2 usage, 3 game data missing or ROM refused, 4 broken install\n",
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
        (void)snprintf(error, capacity, "runline: unknown cvar: %s", name);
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
            (void)snprintf(error, capacity, "cannot keep the archived value of %s", name);
            return false;
        }
        (void)snprintf(fresh.name, sizeof fresh.name, "%s", cvar->name);
        (void)snprintf(fresh.prior, sizeof fresh.prior, "%s", cvar->string);
    }
    /* Release compares the whole stored text, so a value too long to remember would be archived. */
    if (strlen(value) >= sizeof fresh.applied) {
        (void)snprintf(error, capacity, "%s refused the value \"%.64s\": too long", name, value);
        return false;
    }
    if (motech_cvar_set(cvars, name, value) != MOTECH_OK) {
        (void)snprintf(error, capacity, "%s refused the value \"%.64s\"", name, value);
        return false;
    }
    if (!slot) {
        slot = &overrides[override_count++];
        *slot = fresh;
    }
    (void)snprintf(slot->applied, sizeof slot->applied, "%s", motech_cvar_find(cvars, name)->string);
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
                (void)snprintf(error, capacity, "the script name is too long or holds a quote or line break");
                return false;
            }
            if (motech_console_exec(motech_engine_console(engine), line) != MOTECH_OK) {
                (void)snprintf(error, capacity, "cannot run the script %s", item->name);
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
        if (!item->exec && strcmp(item->name, SYS_CVAR_TRIAL) != 0 && strcmp(item->name, SYS_CVAR_BOSS) != 0 &&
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
