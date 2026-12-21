/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The settings console: every option the menus offer for video, sound, player, game and match, named once with its
 * kind, range and default, and the commands that read, reset and flip them. The values themselves are the variables
 * (set <variable> <value> writes one, and each variable's own check refuses a value out of range), so any combination
 * of options is reached from the console and from a config file the same way. Plain data with no game and no disk.
 *
 *   settings                     the groups and how many settings each holds
 *   settings <group>             each setting of the group with its value, range and default
 *   settingreset <group|all|variable>   put the settings back to their defaults
 *   toggle <variable> [value ...]  flip a 0 or 1 variable, or step through the values given
 *
 * The groups are video, sound, player, game, match and system (the files and the console). A setting is in the
 * table only when something registers the variable: the registration test in code/common/tests/test_bindings.c checks it. */
#ifndef COM_SETTINGS_H
#define COM_SETTINGS_H
#include "com_public.h"

typedef enum {
    COM_SETTING_SWITCH, /* 0 or 1 */
    COM_SETTING_RANGE,  /* a whole number from min to max */
    COM_SETTING_TEXT,   /* a word or a name, kept as written */
    COM_SETTING_CHOSEN  /* a whole number from min to max, or empty while the player has not chosen one */
} Com_SettingKind;

typedef struct {
    const char *group;
    const char *name; /* the variable */
    Com_SettingKind kind;
    int min, max;
    const char *fallback; /* the default, NULL when the variable's own registration sets it */
} Com_Setting;

enum { COM_SETTING_GROUPS = 6 };
const char *Com_SettingGroupName(int group);
/* The table: every setting in group order. */
size_t Com_SettingCount(void);
const Com_Setting *Com_SettingAt(size_t index);
const Com_Setting *Com_SettingFind(const char *name);
/* How many settings a group holds, 0 for no such group. */
size_t Com_SettingGroupCount(const char *group);

/* Registers settings, settingreset and toggle on common's buffer. False, with none registered, when a name is taken
 * or memory runs out. */
bool Com_SettingsConsoleInit(Com_Context *common);
void Com_SettingsConsoleShutdown(Com_Context *common);
#endif
