/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ctl, padcfg and padbind commands: the controls store as the console commands config.cfg keeps it in, so that
 * exec config.cfg restores the gamepad schemes and control settings the way it restores the variables
 * (native_controls.h has the forms). They edit the live store, one checked command at a time. */
#ifndef RW_COM_CONFIG_CONTROLS_H
#define RW_COM_CONFIG_CONTROLS_H
#include "qcommon/com_public.h"

/* Registers the three commands. False, with none registered, when a name is taken or memory runs out. */
bool Com_ConfigControlsInit(Com_Context *common);
void Com_ConfigControlsShutdown(Com_Context *common);
#endif
