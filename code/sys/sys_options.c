/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_options.h"

#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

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

/**
 * Parses a positive whole number below INT32_MAX.
 *
 * @param text Digits.
 * @param value Receives the number.
 * @return True when the text is a positive number.
 */
static bool positive(const char *text, unsigned *value) {
    char *end;
    errno = 0;
    const unsigned long parsed = text ? strtoul(text, &end, 10) : 0;
    if (!text || errno || !*text || *end || *text == '-' || !parsed || parsed > (unsigned long)INT32_MAX)
        return false;
    *value = (unsigned)parsed;
    return true;
}

/**
 * Parses WIDTHxHEIGHT into two positive numbers.
 *
 * @param text Text such as 1280x720.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when both parts are positive numbers.
 */
static bool size_pair(const char *text, unsigned *width, unsigned *height) {
    char left[16];
    const char *x = text ? strchr(text, 'x') : nullptr;
    if (!x || (size_t)(x - text) >= sizeof left)
        return false;
    memcpy(left, text, (size_t)(x - text));
    left[x - text] = '\0';
    return positive(left, width) && positive(x + 1, height);
}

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
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    snprintf(error, capacity, "%s: %s", program, line);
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
        } else if (!strcmp(arg, "--no-dialog")) {
            options->no_dialog = true;
        } else if (!strcmp(arg, "--verify-assets")) {
            options->verify_assets = true;
        } else if (!strcmp(arg, "--extract-only")) {
            options->extract_only = true;
        } else if (!strcmp(arg, "--offscreen")) {
            options->offscreen = true;
        } else if (!strcmp(arg, "--fps-unlock")) {
            options->fps_unlock = true;
        } else if (!strcmp(arg, "--portable")) {
            options->portable = true;
        } else if (!strcmp(arg, "--version")) {
            options->version = true;
        } else if (!strcmp(arg, "--help") || !strcmp(arg, "-h")) {
            options->help = true;
        } else if (!strcmp(arg, "--rom") && value) {
            options->rom = value;
            ++i;
        } else if (!strncmp(arg, "--rom=", 6) && arg[6]) {
            options->rom = arg + 6;
        } else if (!strcmp(arg, "--user-dir") && value) {
            options->user_dir = value;
            ++i;
        } else if (!strncmp(arg, "--user-dir=", 11) && arg[11]) {
            options->user_dir = arg + 11;
        } else if (!strcmp(arg, "--pak") && value) {
            options->pak = value;
            ++i;
        } else if (!strncmp(arg, "--pak=", 6) && arg[6]) {
            options->pak = arg + 6;
        } else if (!strcmp(arg, "--cpak") && value) {
            options->cpak = value;
            ++i;
        } else if (!strncmp(arg, "--cpak=", 7) && arg[7]) {
            options->cpak = arg + 7;
        } else if (!strcmp(arg, "--window") && value) {
            if (!size_pair(value, &options->window_width, &options->window_height))
                return refuse(error, capacity, program, "--window takes WIDTHxHEIGHT, got %s", value);
            ++i;
        } else if (arg[0] != '-') {
            return refuse(error, capacity, program, "the ROM is passed with --rom PATH, got %s", arg);
        } else {
            return refuse(error, capacity, program, "unknown or incomplete option %s (see --help)", arg);
        }
    }
    if (options->pak && strcmp(options->pak, "on") && strcmp(options->pak, "off"))
        return refuse(error, capacity, program, "--pak takes on or off, got %s", options->pak);
    return true;
}

/**
 * Prints the usage text.
 *
 * @param out Destination stream.
 * @param program Program name.
 */
void Sys_OptionsUsage(FILE *out, const char *program) {
    fprintf(out,
            "usage: %s [--rom PATH] [--user-dir PATH] [--portable] [--no-dialog] [--verify-assets] [--extract-only]\n"
            "          [--window WxH] [--offscreen] [--fps-unlock] [--pak on|off] [--cpak off|default|PATH]\n"
            "          [+set NAME VALUE] [+exec FILE] [+demo [PLAYERS [CAMERAS [ARENA [MODE]]]]] [--version]\n"
            "  --portable        keep settings, saves and extracted packs in the user folder beside the executable\n"
            "  --rom PATH        install this cartridge dump into the user folder\n"
            "  --user-dir PATH   user folder (assets, saves, config, logs) instead of the default one\n"
            "  --no-dialog       never open a message box, explain on stderr and exit 3\n"
            "  --verify-assets   check the game data and exit (0 ok, 3 missing or damaged)\n"
            "  --extract-only    prepare the game data and exit without starting the game\n"
            "  --window WxH      window size for this run (default 640x480)\n"
            "  --offscreen       run without a visible window\n"
            "  --fps-unlock      draw extra pictures between simulation ticks\n"
            "  --cpak off|default|PATH   Controller Pak card: a 32 KiB .mpk or a DexDrive .n64 file, or off\n"
            "  --pak on|off      Expansion Pak game flag: 8 MB (on) or 4 MB (off)\n"
            "  +set NAME VALUE   set a variable for this run only, never archived\n"
            "  +exec FILE        run a script of console commands after config.cfg\n"
            "  +demo [PLAYERS [CAMERAS [ARENA [MODE]]]]   start an AI attract demo: 2-4 bots, 1 to PLAYERS cameras\n"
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
        snprintf(error, capacity, "runline: unknown cvar: %s", name);
        return false;
    }
    SysOverride *slot = nullptr;
    for (size_t i = 0; i < override_count; ++i)
        if (!strcmp(overrides[i].name, cvar->name))
            slot = &overrides[i];
    if (!slot) {
        if (override_count == SYS_OVERRIDE_MAX || strlen(cvar->name) >= sizeof slot->name ||
            strlen(cvar->string) >= sizeof slot->prior) {
            snprintf(error, capacity, "cannot keep the archived value of %s", name);
            return false;
        }
        slot = &overrides[override_count++];
        snprintf(slot->name, sizeof slot->name, "%s", cvar->name);
        snprintf(slot->prior, sizeof slot->prior, "%s", cvar->string);
    }
    if (motech_cvar_set(cvars, name, value) != MOTECH_OK) {
        snprintf(error, capacity, "%s refused the value \"%.64s\"", name, value);
        return false;
    }
    snprintf(slot->applied, sizeof slot->applied, "%s", motech_cvar_find(cvars, name)->string);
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
    char text[16];
    if (options->pak && !set_for_run(cvars, SYS_CVAR_EXPANSION_PAK, strcmp(options->pak, "on") ? "0" : "1", error, capacity))
        return false;
    if (options->cpak && !set_for_run(cvars, SYS_CVAR_CONTROLLER_PAK, options->cpak, error, capacity))
        return false;
    if (options->window_width) {
        snprintf(text, sizeof text, "%u", options->window_width);
        if (!set_for_run(cvars, SYS_CVAR_WINDOW_WIDTH, text, error, capacity))
            return false;
        snprintf(text, sizeof text, "%u", options->window_height);
        if (!set_for_run(cvars, SYS_CVAR_WINDOW_HEIGHT, text, error, capacity))
            return false;
    }
    if (options->fps_unlock && !set_for_run(cvars, SYS_CVAR_FPS_UNLOCK, "1", error, capacity))
        return false;
    for (size_t i = 0; i < options->item_count; ++i) {
        const SysRunItem *item = &options->items[i];
        if (item->exec) {
            char line[300];
            snprintf(line, sizeof line, "exec \"%s\"", item->name);
            if (motech_console_exec(motech_engine_console(engine), line) != MOTECH_OK) {
                snprintf(error, capacity, "cannot run the script %s", item->name);
                return false;
            }
        } else if (!set_for_run(cvars, item->name, item->value, error, capacity)) {
            return false;
        }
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
