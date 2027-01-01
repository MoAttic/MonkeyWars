/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The console commands the engine owns: quit, the view commands, the content command, the match
 * commands, the award commands, the cheat command, the pack command and the net commands.
 * Every command registers through motech_console_register on the console of the engine.
 */
#ifndef SYS_COMMANDS_H
#define SYS_COMMANDS_H

#include <stdbool.h>

#include "assets/pack_parts.h"
#include "motech/cvar.h"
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
 * Asks the game to change the views of the match in play.
 * @param context The match_context of the hooks.
 * @param value Bots to go on for step_view, back below 0, a player slot from 0 for show_slot, or the cameras for
 * set_viewports.
 * @param error Receives the reason of a refusal.
 * @param capacity Size of error.
 * @return True when the game takes the change.
 */
typedef bool (*SysViewFn)(void *context, int value, char *error, size_t capacity);

/**
 * The calls of the pack command. A unit test fakes them.
 */
typedef struct SysPackOps {
    size_t (*count)(void);                      /* the additive packs */
    const Pack_Additive *(*at)(size_t index);   /* one of them */
    bool (*match_in_play)(void);
    bool (*at_menu)(void); /* the main menu, Press Any Button or the page of a pack is on top */
    /* Opens the page of Rage Wars, a pack or a mod. MOTECH_ERR_NOT_FOUND for an id that names none. */
    int (*open)(const char *id);
} SysPackOps;

/**
 * What the game lends the commands. Every pointer must outlive the registration.
 */
typedef struct SysCommandHooks {
    Com_MatchStartFn start_match;       /* starts a validated match, nullptr says no game is running */
    Com_MatchEndFn end_match;           /* ends the match in play, nullptr says no game is running */
    Com_TrialStartFn start_trial;       /* launches a one player trial, nullptr says no game is running */
    SysViewFn step_view;                /* passes the view by some bots, nullptr says no game is running */
    SysViewFn show_slot;                /* passes the view to one player slot, nullptr says no game is running */
    SysViewFn set_viewports;            /* sets the cameras of the match in play, nullptr says no game is running */
    void *match_context;                /* passed to the match and view calls */
    const Com_AwardStore *awards;       /* the player profiles */
    void *award_context;
    const SysCheatOps *cheats;          /* the cartridge cheats */
    struct NetService *net;             /* the network play, nullptr says no game is running */
    const SysPackOps *packs;            /* the content packs and their page, nullptr says no game is running */
} SysCommandHooks;

/** Session cvar that launches the trial of an arena id when set, "" otherwise. */
#define SYS_CVAR_TRIAL "g_trial"
/** Session cvar that launches the fight of a boss name when set, "" otherwise. */
#define SYS_CVAR_BOSS "g_boss"

/**
 * Registers g_trial and g_boss with their checks. Call with the other cvars, before +set is applied.
 * @param registry Registry owned by the engine.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a cvar or its check is refused.
 */
[[nodiscard]] int Sys_CommandCvarsRegister(MoTechCvarRegistry *registry);

/**
 * Registers quit, view_next, view_prev, view_slot, viewports, dynamic_light, content, map, mode, players, bots, weapons, views, skill, timelimit, fraglimit,
 * taglimit, characters, demo,
 * trial, boss, matchspec, endmatch, badge, medal, icon, unlock, cheat, net_host, net_connect, net_disconnect, net_passphrase,
 * net_status, net_players, net_kick, say and pack on the console of the engine, and watches
 * g_trial and g_boss. A name already taken or a cvar not registered refuses the call.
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
