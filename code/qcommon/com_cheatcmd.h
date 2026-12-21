/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cheat console: the cartridge's cheats from the console, over the same calls the Cheats screen makes
 * (code/game/include/PORT/CHEATS.H). Plain data and no game: the ops are the game's calls, so a unit test fakes them.
 *
 *   cheat list                  every cheat: on or off, and locked with the total that opens it
 *   cheat on <n|all>            turn one cheat, or every open one, on
 *   cheat off <n|all>           turn one cheat, or every one, off
 *   cheat toggle <n|all>        flip one cheat, or every open one
 *   cheat unlock                open every cheat, as the unlock code does
 *
 * A locked cheat stays as it is and the command says so. */
#ifndef COM_CHEATCMD_H
#define COM_CHEATCMD_H
#include "com_public.h"

typedef struct {
    int count;                          /* CHEAT_COUNT */
    int (*is_on)(int i);                /* Cheat_IsOn */
    void (*set)(int i, int on);         /* Cheat_Set */
    int (*need)(int i);                 /* Cheat_Need */
    int (*total)(void);                 /* Cheat_Total */
    int (*locked)(int i);               /* Cheat_Locked */
    void (*unlock_all)(void);           /* Cheat_UnlockAll */
} Com_CheatOps;

typedef struct {
    Com_Context *common;
    Com_CheatOps ops;
} Com_CheatConsole;

/* Registers cheat on common's buffer. False, with none registered, when the name is taken, an op is missing or
 * memory runs out. */
bool Com_CheatConsoleInit(Com_CheatConsole *console, Com_Context *common, const Com_CheatOps *ops);
void Com_CheatConsoleShutdown(Com_CheatConsole *console);
#endif
