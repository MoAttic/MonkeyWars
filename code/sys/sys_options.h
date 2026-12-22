/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The MonkeyWars command line: option flags and the Quake style +set and +exec run line.
 */
#ifndef SYS_OPTIONS_H
#define SYS_OPTIONS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "motech/engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/** How many +set and +exec items one command line may hold. */
#define SYS_RUN_ITEMS 32

/** The most words a +demo item takes: players, cameras, arena and mode. */
#define SYS_DEMO_ARGS 4

/** One +set or +exec item of the run line, kept in command line order. */
typedef struct SysRunItem {
    bool exec;
    const char *name;
    const char *value;
} SysRunItem;

/** Everything the command line asks for. Strings are borrowed from argv. */
typedef struct SysOptions {
    const char *rom;      /* --rom PATH: install this cartridge dump */
    const char *user_dir; /* --user-dir PATH: assets, saves, config and logs */
    const char *pak;      /* --pak on or off: the Expansion Pak game flag */
    const char *cpak;     /* --cpak off, default or a file: the Controller Pak card */
    bool portable;        /* --portable: keep everything beside the executable */
    bool no_dialog;       /* --no-dialog: explain on stderr and never open a message box */
    bool verify_assets;   /* --verify-assets: check the game data and exit */
    bool extract_only;    /* --extract-only: prepare the game data and exit */
    bool offscreen;       /* --offscreen: run without a visible window */
    bool fps_unlock;      /* --fps-unlock: draw interpolated pictures between ticks */
    bool version;         /* --version: print the version and exit */
    bool help;            /* --help: print the usage and exit */
    unsigned window_width;  /* --window WxH, 0 when not given */
    unsigned window_height;
    bool demo;            /* +demo [players [cameras [arena [mode]]]]: start an AI demo once the game is up */
    size_t demo_count;    /* words after +demo */
    const char *demo_args[SYS_DEMO_ARGS];
    SysRunItem items[SYS_RUN_ITEMS];
    size_t item_count;
} SysOptions;

/**
 * Parses the command line. An unknown or incomplete option is refused, never skipped.
 * @param argc Argument count.
 * @param argv Argument vector, argv[0] is the program name.
 * @param options Receives the options.
 * @param error Receives one line naming the refused word.
 * @param capacity Size of the error buffer.
 * @return True when every word was understood.
 */
[[nodiscard]] bool Sys_OptionsParse(int argc, char **argv, SysOptions *options, char *error, size_t capacity);

/**
 * Prints the usage text.
 * @param out Destination stream.
 * @param program Program name shown in the first line.
 */
void Sys_OptionsUsage(FILE *out, const char *program);

/**
 * Applies the options to a booted config: flag cvars first, then each +set and +exec in order. The values last for this
 * run only, because Sys_OptionsRelease puts the archived values back before the config is saved.
 * @param engine Engine whose cvars and console take the values.
 * @param options Parsed options.
 * @param error Receives one line naming the unknown cvar, the refused value or the failed script.
 * @param capacity Size of the error buffer.
 * @return True when every item applied.
 */
[[nodiscard]] bool Sys_OptionsApply(MoTechEngine *engine, const SysOptions *options, char *error, size_t capacity);

/**
 * Puts every cvar a run line item changed back to the value it had before, unless the player changed it since.
 * Call it before saving the config so the archive never keeps a run only value.
 * @param cvars Registry that took the values.
 */
void Sys_OptionsRelease(MoTechCvarRegistry *cvars);

#ifdef __cplusplus
}
#endif

#endif
