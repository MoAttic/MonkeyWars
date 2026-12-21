/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host side of the binding console (code/qcommon/com_bindcmd.h): the controls of the input layer named as SDL names
 * them, and the edits made through the controls host so the config is written as the menu writes it. Window thread only. */
#ifndef IN_BINDCMD_H
#define IN_BINDCMD_H
#include "in_bindings.h"
#include "qcommon/com_bindcmd.h"

typedef struct {
    Com_BindConsole console;
    In_Bindings *bindings;
} In_BindCommands;

/* Registers bind, unbind, unbindall and bindlist over the bindings host. */
bool In_BindCommandsInit(In_BindCommands *commands, Com_Context *common, In_Bindings *bindings);
void In_BindCommandsShutdown(In_BindCommands *commands);

/* Control text, exposed for tests: "w", "space", "south", "leftx+", "mouse1", "wheelup", "lookx-". */
bool In_BindParseControl(int device, const char *text, Com_BindControl *out);
void In_BindFormatControl(int device, const Com_BindControl *control, char *out, size_t capacity);
#endif
