/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_config_controls.h"
#include "native_controls.h"
#include <stdio.h>

/* One command: the live store is copied, the command applied to the copy, and the copy kept only when it checks. */
static void control_command(void *context, const Com_Command *command)
{
    Com_Context *common = context;
    N64cControlSettings work;
    char why[128], line[COM_COMMAND_TEXT];
    NativeControls_Get(&work);
    if (!NativeControls_ApplyCommand(&work, (int)command->argc, command->argv, why, sizeof why) ||
        !NativeControls_Set(&work, why, sizeof why)) {
        snprintf(line, sizeof line, "%s: %s", command->argv[0], why);
        Com_Print(common, line);
    }
}

static const struct {
    const char *name, *help;
} commands[] = {
    {"ctl", "ctl <group> <name> <value> : set one control setting or binding text"},
    {"padcfg", "padcfg <id> <player> <settings> : set one stored gamepad"},
    {"padbind", "padbind <id> <text> : set the binding text of a stored gamepad"},
};
#define COMMANDS (sizeof commands / sizeof commands[0])

bool Com_ConfigControlsInit(Com_Context *common)
{
    if (!common)
        return false;
    for (size_t i = 0; i < COMMANDS; ++i)
        if (Com_CommandFind(&common->commands, commands[i].name))
            return false;
    for (size_t i = 0; i < COMMANDS; ++i)
        if (!Com_CommandRegisterHelp(&common->commands, commands[i].name, commands[i].help, control_command, common)) {
            while (i--)
                (void)Com_CommandUnregister(&common->commands, commands[i].name);
            return false;
        }
    return true;
}

void Com_ConfigControlsShutdown(Com_Context *common)
{
    if (!common)
        return;
    for (size_t i = 0; i < COMMANDS; ++i) {
        const Com_CommandEntry *entry = Com_CommandFind(&common->commands, commands[i].name);
        if (entry && entry->function == control_command)
            (void)Com_CommandUnregister(&common->commands, commands[i].name);
    }
}
