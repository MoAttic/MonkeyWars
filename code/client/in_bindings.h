/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_BINDINGS_H
#define IN_BINDINGS_H
#include "qcommon/com_public.h"
#include "input/native_binds.h"

/* Window-thread owner only. After Com_Init, register before draining its queued
 * default.cfg/monkeywars.cfg/autoexec.cfg commands; apply after the drain.
 * Init installs both commands and all guarded archived cvars atomically.
 * The caller owns both objects for the entire command-buffer lifetime. */
typedef struct {
    Com_Context *common;
    NativeBinds *live;
    NativeBinds accepted; /* Last complete map accepted by this host. */
    /* While a settings menu is open the host stages: a request publishes its map and archive fields in memory and
     * marks them unsaved, and In_BindingsFlush writes COM_CONFIG once as the menu is left. */
    bool staging, unsaved;
} In_Bindings;
bool In_BindingsInit(In_Bindings *bindings, Com_Context *common, NativeBinds *live);
/* Validate every archived field before changing any live slot. */
bool In_BindingsApply(In_Bindings *bindings);
/* native_input_host_bind callbacks; registration/unbind belongs to the entry owner.
 * Load reads the guarded archive. Request persists the complete supported edit
 * to COM_CONFIG before publishing it; refusal leaves host state unchanged.
 */
bool In_BindingsLoad(void *context, NativeBinds *binds);
bool In_BindingsRequest(void *context, const NativeBinds *requested, char *error, size_t capacity);
/* Stage requests in memory (on) or write each one (off). Turning staging off flushes. */
void In_BindingsStage(In_Bindings *bindings, bool on);
/* Writes COM_CONFIG when a staged request left it unsaved. True when nothing is left unsaved. */
bool In_BindingsFlush(In_Bindings *bindings, char *error, size_t capacity);
/* The archive text of one gamepad scheme (control settings store, bindings.pads). Text is a v and two base-64 digits per
 * slot, so its alphabet is the store's binding alphabet. Parse leaves the map unchanged on a refusal. The size counts
 * the NUL. */
bool In_BindingsPadText(const NativePadMap *map, char *out, size_t capacity);
bool In_BindingsPadParse(NativePadMap *map, const char *text);
size_t In_BindingsPadTextSize(void);
/* Reads the gamepad field of the per player archive into the first player of work. False and unchanged when it is not one. */
bool In_BindingsLegacyPadParse(NativeBinds *work, const char *text);
/* The text of one device field of one player, as the archived cvar holds it. */
void In_BindingsFieldText(const NativeBinds *binds, int player, int device, char out[COM_VALUE]);
/* Feature-owned validator, also suitable for the common layer's per-cvar guard.
 * device is NATIVE_DEV_KEYBOARD, NATIVE_DEV_GAMEPAD or NATIVE_DEV_MOUSE. */
bool In_BindingsValidate(int device, const char *value);
#endif
