/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef IN_BINDING_MENU_H
#define IN_BINDING_MENU_H
#include "client/in_bindings.h"

/* Window-thread adapter. Entry owns registration and must keep both objects alive
 * until native_input_host_unbind. No registration or input pumping happens here. */
typedef struct {
    In_Bindings *bindings;
    int player, action, slot;
    bool capturing, pending;
    NativeBind replacement;
    char error[COM_COMMAND_TEXT];
} In_BindingMenu;
bool In_BindingMenuInit(In_BindingMenu *menu, In_Bindings *bindings);
/* native_input_host_bind callbacks: all changes use the binding module's atomic
 * request, writing only monkeywars.cfg. False preserves live state and preferences;
 * the refusal is retained in menu->error and copied into the supplied error buffer. */
bool In_BindingMenuLoad(void *context, NativeBinds *binds);
bool In_BindingMenuRequest(void *context, const NativeBinds *requested, char *error, size_t capacity);
/* Indices are zero based; slot is an absolute NativeBinds slot (0..3 supported).
 * Begin refuses an existing capture/pending replacement. Poll is called only on
 * input events: 0 waiting, 1 replacement ready, -1 cancelled/refused. Apply keeps
 * a pending replacement on refusal so the user can retry or cancel explicitly. */
bool In_BindingMenuCapture(In_BindingMenu *menu, int player, int action, int slot);
int In_BindingMenuPoll(In_BindingMenu *menu);
void In_BindingMenuCancel(In_BindingMenu *menu);
bool In_BindingMenuApply(In_BindingMenu *menu);
bool In_BindingMenuUnbind(In_BindingMenu *menu, int player, int action, int slot);
typedef void (*In_BindingMenuNotifyFn)(void *context);
void In_BindingMenuSetChangeHook(In_BindingMenuNotifyFn fn, void *context);
#include "sys/n64/native_controls.h"
/* Sets every tuning of binds from the controls store, each checked. False names the first setting the archive refuses. */
bool In_BindingsTuningFromStore(NativeBinds *binds, const N64cControlSettings *store, char *error, size_t capacity);
#endif
