/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Quake III variable commands that the base set leaves out: cvarlist, find, reset and vstr.
 *
 *   cvarlist [prefix]   every variable that starts with prefix, with A when archived and R when read only
 *   find <text>         every command and variable whose name holds the text, in any case
 *   reset <variable>    put a variable back to the value it registered with
 *   vstr <variable>     run the commands a variable holds, before the ones still waiting
 *
 * (set, seta, exec, writeconfig and quit are the base set in com_main.c, and cmdlist and help are the console's.) */
#ifndef COM_CVARCMD_H
#define COM_CVARCMD_H
#include "com_public.h"

/* Registers the four commands on common's buffer. False, with none registered, when a name is taken or memory runs out. */
bool Com_CvarCommandsInit(Com_Context *common);
void Com_CvarCommandsShutdown(Com_Context *common);
#endif
