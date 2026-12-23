/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The console commands the engine owns: quit, the match commands, the award commands and the cheat command.
 * Every command registers through motech_console_register on the console of the engine.
 */
#ifndef SYS_COMMANDS_H
#define SYS_COMMANDS_H

#include <stdbool.h>

#include "motech/engine.h"
#include "qcommon/com_award.h"
#include "qcommon/com_matchspec.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * The game's cheat calls, the same ones the Cheats screen makes. A unit test fakes them.
 * cheat list, on, off, toggle and unlock run over these.
 */
typedef struct SysCheatOps {
    int count;                  /* number of cheats */
    int (*is_on)(int index);    /* the cheat is on */
    void (*set)(int index, int on);
    int (*need)(int index);     /* unlocks the cheat needs */
    int (*total)(void);         /* unlocks earned */
    int (*locked)(int index);   /* the cheat is still locked */
    void (*unlock_all)(void);   /* open every cheat */
} SysCheatOps;

/**
 * What the game lends the commands. Every pointer must outlive the registration.
 */
typedef struct SysCommandHooks {
    Com_MatchStartFn start_match;       /* starts a validated match, nullptr says no game is running */
    Com_MatchEndFn end_match;           /* ends the match in play, nullptr says no game is running */
    void *match_context;
    const Com_AwardStore *awards;       /* the four player profiles */
    void *award_context;
    const SysCheatOps *cheats;          /* the cartridge cheats */
} SysCommandHooks;

/**
 * Registers quit, map, mode, players, bots, weapons, views, skill, timelimit, fraglimit, taglimit, characters, demo,
 * matchspec, endmatch, badge, medal, icon, unlock and cheat on the console of the engine. A name already taken refuses
 * the call.
 * @param engine Engine whose console takes the commands.
 * @param hooks What the game lends them.
 * @return MOTECH_OK, or a negative MoTechStatus when a name is taken or a hook is missing, with no command left.
 */
[[nodiscard]] int Sys_CommandsRegister(MoTechEngine *engine, const SysCommandHooks *hooks);

/**
 * Starts the AI demo the +demo command line option asked for, through the same arguments as the demo console command.
 * @param argc Words after +demo, 0 to SYS_DEMO_ARGS.
 * @param argv The words.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of the error buffer.
 * @return True when the demo is queued. False when the words are refused or the commands are not registered.
 */
[[nodiscard]] bool Sys_CommandsDemo(int argc, const char *const *argv, char *error, size_t capacity);

/**
 * Removes every command Sys_CommandsRegister added.
 * @param engine Engine whose console took them.
 */
void Sys_CommandsUnregister(MoTechEngine *engine);

#ifdef __cplusplus
}
#endif

#endif
