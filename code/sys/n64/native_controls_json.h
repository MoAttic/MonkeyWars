/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The settings.json side of the controls store. Used by native_settings.c only. */
#ifndef RAGE_NATIVE_CONTROLS_JSON_H
#define RAGE_NATIVE_CONTROLS_JSON_H
#include "native_controls.h"
#include "native_json.h"

/* Reads the controls and bindings members. A document with schema_version 2 or newer is parsed and refused on any bad
 * value, with why naming it. Any other document is a schema 1 file or a legacy import and is migrated, which never
 * refuses. */
bool NativeControls_Read(const NativeJson *document, N64cControlSettings *out, char *why, size_t capacity);
/* Writes the store into the controls and bindings members and leaves members it does not know in place. False when
 * memory is gone. */
bool NativeControls_Write(NativeJson *document, const N64cControlSettings *settings);
/* The live store behind NativeControls_Get and Set. */
void NativeControls_Replace(const N64cControlSettings *settings);
void NativeControls_Reset(void);
#endif
