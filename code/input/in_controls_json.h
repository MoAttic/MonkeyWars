/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The settings.json side of the controls store. Used by com_config.c only. */
#ifndef RAGE_NATIVE_CONTROLS_JSON_H
#define RAGE_NATIVE_CONTROLS_JSON_H
#include "in_controls.h"
#include "../qcommon/com_json.h"

/* Reads the controls and bindings members of a settings document. Any bad value refuses it, with why naming it. */
bool IN_ControlsRead(const Com_Json *document, N64cControlSettings *out, char *why, size_t capacity);
/* Writes the store into the controls and bindings members and leaves members it does not know in place. False when
 * memory is gone. */
bool IN_ControlsWrite(Com_Json *document, const N64cControlSettings *settings);
/* The live store behind IN_ControlsGet and Set. */
void IN_ControlsReplace(const N64cControlSettings *settings);
void IN_ControlsReset(void);
#endif
