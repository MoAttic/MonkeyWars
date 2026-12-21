/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_cvarcmd.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
static void say(Com_Context *common, const char *format, ...) {
    char line[COM_COMMAND_TEXT];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    Com_Print(common, line);
}

static bool has_prefix(const char *text, const char *prefix) {
    return !strncmp(text, prefix, strlen(prefix));
}
/* The text holds needle, in any case. */
static bool contains(const char *text, const char *needle) {
    const size_t length = strlen(needle);
    for (; *text; ++text) {
        size_t i = 0;
        while (i < length && text[i] && tolower((unsigned char)text[i]) == tolower((unsigned char)needle[i]))
            ++i;
        if (i == length)
            return true;
    }
    return !length;
}

static void cvarlist_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    const char *prefix = command->argc > 1 ? command->argv[1] : "";
    size_t shown = 0;
    if (command->argc > 2) {
        say(common, "usage: cvarlist [prefix]");
        return;
    }
    for (size_t i = 0; i < common->cvars.count; ++i) {
        const Com_Cvar *var = &common->cvars.entries[i];
        if (!has_prefix(var->name, prefix))
            continue;
        say(common, "%c%c %s \"%s\"", var->flags & COM_CVAR_ARCHIVE ? 'A' : ' ', var->flags & COM_CVAR_READONLY ? 'R' : ' ',
            var->name, var->value);
        ++shown;
    }
    say(common, "%zu variables", shown);
}

static void find_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    size_t found = 0;
    if (command->argc != 2) {
        say(common, "usage: find <text>");
        return;
    }
    for (size_t i = 0; i < common->commands.count; ++i) {
        const Com_CommandEntry *entry = &common->commands.entries[i];
        if (contains(entry->name, command->argv[1])) {
            say(common, "command %s", *entry->help ? entry->help : entry->name);
            ++found;
        }
    }
    for (size_t i = 0; i < common->cvars.count; ++i) {
        const Com_Cvar *var = &common->cvars.entries[i];
        if (contains(var->name, command->argv[1])) {
            say(common, "variable %s \"%s\"", var->name, var->value);
            ++found;
        }
    }
    say(common, "%zu matches", found);
}

static void reset_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    if (command->argc != 2) {
        say(common, "usage: reset <variable>");
        return;
    }
    const Com_Cvar *var = Com_CvarFind(&common->cvars, command->argv[1]);
    if (!var)
        say(common, "reset: no such variable \"%s\"", command->argv[1]);
    else if (!Com_CvarReset(&common->cvars, command->argv[1]))
        say(common, "reset: \"%s\" refuses \"%s\"", command->argv[1], var->initial);
    else
        say(common, "\"%s\" is \"%s\"", var->name, var->value);
}

static void vstr_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    if (command->argc != 2) {
        say(common, "usage: vstr <variable>");
        return;
    }
    const Com_Cvar *var = Com_CvarFind(&common->cvars, command->argv[1]);
    if (!var) {
        say(common, "vstr: no such variable \"%s\"", command->argv[1]);
        return;
    }
    char again[COM_NAME + 8];
    snprintf(again, sizeof again, "vstr %s", var->name);
    if (strstr(var->value, again)) {
        say(common, "vstr: \"%s\" runs itself", var->name);
        return;
    }
    char text[COM_VALUE + 2];
    snprintf(text, sizeof text, "%s\n", var->value);
    if (!Com_CommandPrepend(&common->commands, text))
        say(common, "vstr: out of memory");
}

static const struct {
    const char *name, *help;
    Com_CommandFn function;
} commands[] = {
    {"cvarlist", "cvarlist [prefix] : list variables, A archived and R read only", cvarlist_command},
    {"find", "find <text> : list the commands and variables whose name holds the text", find_command},
    {"reset", "reset <variable> : put a variable back to the value it registered with", reset_command},
    {"vstr", "vstr <variable> : run the commands a variable holds", vstr_command},
};
#define COMMANDS (sizeof commands / sizeof commands[0])

bool Com_CvarCommandsInit(Com_Context *common) {
    if (!common)
        return false;
    for (size_t i = 0; i < COMMANDS; ++i)
        if (Com_CommandFind(&common->commands, commands[i].name))
            return false;
    for (size_t i = 0; i < COMMANDS; ++i)
        if (!Com_CommandRegisterHelp(&common->commands, commands[i].name, commands[i].help, commands[i].function,
                                     common)) {
            while (i--)
                (void)Com_CommandUnregister(&common->commands, commands[i].name);
            return false;
        }
    return true;
}

void Com_CvarCommandsShutdown(Com_Context *common) {
    if (!common)
        return;
    for (size_t i = 0; i < COMMANDS; ++i) {
        const Com_CommandEntry *entry = Com_CommandFind(&common->commands, commands[i].name);
        if (entry && entry->function == commands[i].function)
            (void)Com_CommandUnregister(&common->commands, commands[i].name);
    }
}
