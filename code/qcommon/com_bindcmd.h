/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The binding console: Quake III's bind, unbind, unbindall and bindlist over the per player controls. A binding is one
 * control of one device on one slot of an action. The commands know nothing of the input layer: the ops name the actions
 * and devices, read the control text, and read and write one slot, so a unit test fakes them (the host's are
 * code/client/in_bindcmd.c).
 *
 *   bind <player> <device> <action>                  show what the action holds
 *   bind <player> <device> <action> <control> [slot] set a control on slot 1 or 2 (slot 1 when left out)
 *   unbind <player> <device> <action> [slot]         clear one slot, or both when left out
 *   unbindall <player> [device]                      clear every action of the device, or of every device
 *   bindlist [player] [device]                       list what is bound
 *
 * player is 1 to 4. The device is named by the ops (keyboard, gamepad or mouse). The action is its name or its number. */
#ifndef COM_BINDCMD_H
#define COM_BINDCMD_H
#include "com_public.h"

typedef struct {
    int kind;       /* 0 for no control */
    int dir;
    int code;
} Com_BindControl;

typedef struct {
    int players, devices, slots, actions; /* slots per device and actions per player */
    const char *(*device_name)(int device);
    const char *(*action_name)(int action);
    /* Reads control text such as "w", "space", "mouse1" or "leftx+". False for text the device does not have. */
    bool (*parse)(int device, const char *text, Com_BindControl *out);
    void (*format)(int device, const Com_BindControl *control, char *out, size_t capacity);
    bool (*get)(void *context, int player, int device, int slot, int action, Com_BindControl *out);
    /* A refusal writes its reason to err and changes nothing. */
    bool (*set)(void *context, int player, int device, int slot, int action, const Com_BindControl *control, char *err,
                size_t err_size);
    bool (*clear_device)(void *context, int player, int device, char *err, size_t err_size);
} Com_BindOps;

typedef struct {
    Com_Context *common;
    Com_BindOps ops;
    void *context;
} Com_BindConsole;

/* Registers bind, unbind, unbindall and bindlist. False, with none registered, when a name is taken, an op is missing or
 * memory runs out. */
bool Com_BindConsoleInit(Com_BindConsole *console, Com_Context *common, const Com_BindOps *ops, void *context);
void Com_BindConsoleShutdown(Com_BindConsole *console);
#endif
