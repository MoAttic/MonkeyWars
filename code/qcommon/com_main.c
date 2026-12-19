/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_public.h"
#include "sys/sys_public.h"
#if defined(RAGE_NATIVE_CONFIG_IO)
#include "native_settings.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void echo_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    for (size_t i = 1; i < command->argc; ++i)
        Com_Print(common, command->argv[i]);
}
static void set_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    if (command->argc != 3 || !Com_CvarSet(&common->cvars, command->argv[1], command->argv[2]))
        Com_Print(common, "set: expected a writable variable and value");
}
/* seta: set and archive, registering the variable when the config names one the engine has not yet. */
static void seta_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    Com_Cvar *var = command->argc == 3 ? Com_CvarRegister(&common->cvars, command->argv[1], command->argv[2],
                                                          COM_CVAR_ARCHIVE)
                                       : NULL;
    if (!var || !Com_CvarSet(&common->cvars, var->name, command->argv[2])) {
        Com_Print(common, "seta: expected a writable variable and value");
        return;
    }
    var->flags |= COM_CVAR_ARCHIVE;
}
/* default.cfg comes from the executable's data directory. Other configs use the user search root. */
static void exec_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    size_t size = 0;
    char *text = NULL;
    /* Quirk, old N64 limit erased: a config over 8191 bytes used to be refused. Only memory bounds it now. */
    const size_t exec_limit = SIZE_MAX / 2;
    if (command->argc == 2) {
        const char *name = command->argv[1];
        if (!strcmp(name, "default.cfg")) {
            char path[sizeof common->files.root];
            const char *directory = common->defaults_directory;
            size_t length = strlen(directory);
            const char *separator = directory[length - 1] == '/' || directory[length - 1] == '\\' ? "" : "/";
            int written = snprintf(path, sizeof path, "%s%s%s", directory, separator, name);
            if (written > 0 && (size_t)written < sizeof path)
                text = Sys_LoadFile(path, exec_limit, &size);
        } else {
            text = Com_FSLoad(&common->files, name, exec_limit, &size);
        }
    }
    char line[COM_COMMAND_TEXT];
    snprintf(line, sizeof(line), "exec: %.200s %s", command->argc == 2 ? command->argv[1] : "(no file)",
             text ? "queued" : "not found");
    Com_Print(common, line);
    if (!text)
        return;
    char *body = malloc(size + 1);
    if (!body) {
        Sys_Free(text);
        Com_Print(common, "exec: out of memory");
        return;
    }
    memcpy(body, text, size);
    body[size] = '\0';
    Sys_Free(text);
    if (!Com_CommandPrepend(&common->commands, body))
        Com_Print(common, "exec: out of memory");
    free(body);
}
static void writeconfig_command(void *context, const Com_Command *command) {
    Com_Context *common = context;
    if (command->argc != 2 || !Com_WriteConfig(common, command->argv[1]))
        Com_Print(common, "writeconfig: expected a writable config name");
}
static void quit_command(void *context, const Com_Command *command) {
    (void)command;
    (void)Com_Quit(context);
}
void Com_Print(Com_Context *common, const char *message) {
    snprintf(common->console[common->console_line % COM_CONSOLE_LINES], COM_COMMAND_TEXT, "%s",
             message);
    ++common->console_line;
    if (common->print_sink)
        common->print_sink(common->print_context, message);
    if (!common->defer_console_log)
        Sys_Log(message);
}
void Com_FlushConsole(Com_Context *common) {
    if (!common->defer_console_log)
        return;
    common->defer_console_log = false;
    size_t count = common->console_line;
    size_t first = count > COM_CONSOLE_LINES ? count - COM_CONSOLE_LINES : 0;
    for (size_t i = first; i < count; ++i)
        Sys_Log(common->console[i % COM_CONSOLE_LINES]);
}
bool Com_Init(Com_Context *common, const char *data_directory, const char *defaults_directory) {
    return Com_InitWithDefaults(common, data_directory, defaults_directory, NULL, false);
}
bool Com_InitWithDefaults(Com_Context *common, const char *data_directory,
                          const char *defaults_directory, const char *embedded_defaults, bool defer_console_log) {
    *common = (Com_Context){.running = true, .defaults_directory = defaults_directory,
                            .defer_console_log = defer_console_log};
    if (!defaults_directory || !*defaults_directory || strlen(defaults_directory) >= sizeof common->files.root)
        return false;
    Com_Print(common, "Com_FSInit: configuring resource search root");
    if (!Com_FSInit(&common->files, data_directory)) {
        Com_Print(common, "Com_FSInit: failed (invalid resource directory)");
        return false;
    }
    Com_Print(common, common->files.root);
    Com_Print(common, "Com_FSInit: root configured; no files read or validated yet");
    if (!Com_CvarRegister(&common->cvars, "volume", "0.15", COM_CVAR_ARCHIVE)) {
        Com_Print(common, "Com_CvarRegister: failed (volume)");
        return false;
    }
    Com_Print(common, "Com_CvarRegister: volume=0.15 (archived default)");
    if (!Com_CvarRegister(&common->cvars, "fs_game", "", COM_CVAR_ARCHIVE)) {
        Com_Print(common, "Com_CvarRegister: failed (fs_game)");
        return false;
    }
    Com_Print(common, "Com_CvarRegister: fs_game empty (vanilla: base pack only)");
    if (!Com_CvarRegister(&common->cvars, "com_expansionPak", "1", COM_CVAR_ARCHIVE)) {
        Com_Print(common, "Com_CvarRegister: failed (com_expansionPak)");
        return false;
    }
    /* r_nativeWorld: 0 keeps the guest's world draws, 1 adds the native draws after them, 2 draws the native ones in
     * place of the guest's (to diff the two pictures). */
    if (!Com_CvarRegister(&common->cvars, "r_nativeWorld", "0", COM_CVAR_ARCHIVE)) {
        Com_Print(common, "Com_CvarRegister: failed (r_nativeWorld)");
        return false;
    }
    /* r_nativeGlyph: 0 keeps the guest's text glyph commands, 1 adds the native glyph draws after them, 2 draws the native
     * ones in place of the guest's (to diff the two pictures). A development switch, so it is not archived. */
    if (!Com_CvarRegister(&common->cvars, "r_nativeGlyph", "0", COM_CVAR_NONE)) {
        Com_Print(common, "Com_CvarRegister: failed (r_nativeGlyph)");
        return false;
    }
    if (!Com_CommandRegisterHelp(&common->commands, "echo", "echo <text>: print each argument", echo_command, common) ||
        !Com_CommandRegisterHelp(&common->commands, "set", "set <cvar> <value>: change a variable", set_command,
                                 common) ||
        !Com_CommandRegisterHelp(&common->commands, "seta", "seta <cvar> <value>: change a variable and archive it",
                                 seta_command, common) ||
        !Com_CommandRegisterHelp(&common->commands, "exec", "exec <file>: run the commands of a config file",
                                 exec_command, common) ||
        !Com_CommandRegisterHelp(&common->commands, "writeconfig", "writeconfig <file>: save the archived variables",
                                 writeconfig_command, common) ||
        !Com_CommandRegisterHelp(&common->commands, "quit", "quit: save the archived settings and exit",
                                 quit_command, common)) {
        Com_Print(common, "Com_CommandRegister: failed (echo/set/seta/exec/writeconfig/quit)");
        return false;
    }
    Com_Print(common, "Com_CommandRegister: echo, set, seta, exec, writeconfig, quit registered");
    /* Quake III start order: the shipped defaults, then the user's archived config, then autoexec. */
    const char *startup_defaults = embedded_defaults ? embedded_defaults : "exec default.cfg";
#if defined(RAGE_NATIVE_CONFIG_IO)
    if (!Com_CommandAppend(&common->commands, startup_defaults)) {
#else
    if (!Com_CommandAppend(&common->commands, startup_defaults) ||
        !Com_CommandAppend(&common->commands, "exec " COM_CONFIG ";exec autoexec.cfg")) {
#endif
        Com_Print(common, "Com_CommandAppend: failed (start configs)");
        return false;
    }
    return true;
}
bool Com_WriteConfig(Com_Context *common, const char *name) {
#if defined(RAGE_NATIVE_CONFIG_IO)
    if (name && (!strcmp(name, COM_CONFIG) || !strcmp(name, RAGE_SETTINGS_FILE)))
        return NativeSettings_Save(common);
#endif
    /* exec reloads an archive through this same bounded command queue. */
    char text[COM_COMMAND_QUEUE], path[4096];
    size_t size = Com_CvarWriteArchive(&common->cvars, text, sizeof(text));
    return size && Com_FSPath(&common->files, name, path, sizeof(path)) &&
           Sys_WriteFile(path, text, size);
}
bool Com_RunLineParse(Com_RunLine *line, int argc, char **argv, char **rest, int *rest_argc, char *error,
                      size_t capacity) {
    *line = (Com_RunLine){0};
    int kept = 0;
    if (argc > 0)
        rest[kept++] = argv[0];
    for (int i = 1; i < argc; ++i) {
        const bool set = !strcmp(argv[i], "+set"), exec = !strcmp(argv[i], "+exec");
        if (argv[i][0] != '+') {
            rest[kept++] = argv[i];
            continue;
        }
        if (!set && !exec) {
            snprintf(error, capacity, "runline: unknown command line word %.64s (expected +set or +exec)", argv[i]);
            return false;
        }
        if (i + (set ? 2 : 1) >= argc) {
            snprintf(error, capacity, set ? "runline: +set needs a cvar and a value"
                                          : "runline: +exec needs a file name");
            return false;
        }
        if (line->count == COM_RUN_ITEMS) {
            snprintf(error, capacity, "runline: more than %d +set and +exec words", COM_RUN_ITEMS);
            return false;
        }
        line->items[line->count++] = (Com_RunItem){.exec = exec, .name = argv[i + 1],
                                                  .value = set ? argv[i + 2] : NULL};
        i += set ? 2 : 1;
    }
    rest[kept] = NULL;
    *rest_argc = kept;
    return true;
}
static bool exec_exists(Com_Context *common, const char *name) {
    if (!strcmp(name, "default.cfg"))
        return true;
    size_t size = 0;
    void *text = Com_FSLoad(&common->files, name, SIZE_MAX / 2, &size);
    Sys_Free(text);
    return text != NULL;
}
bool Com_RunLineApply(Com_Context *common, const Com_RunLine *line, char *error, size_t capacity) {
    if (!line->count)
        return true;
    Com_Cvars *before = malloc(sizeof *before);
    if (!before) {
        snprintf(error, capacity, "runline: out of memory");
        return false;
    }
    *before = common->cvars;
    char unknown[COM_COMMAND_TEXT] = "";
    size_t used = 0;
    bool ok = true;
    error[0] = '\0';
    for (size_t i = 0; i < line->count && ok; ++i) {
        const Com_RunItem *item = &line->items[i];
        if (item->exec) {
            char text[COM_COMMAND_TEXT];
            size_t length = 0;
            length += (size_t)snprintf(text, sizeof text, "exec \"");
            for (const char *p = item->name; *p && length + 3 < sizeof text; ++p) {
                if (*p == '"' || *p == '\\')
                    text[length++] = '\\';
                text[length++] = *p;
            }
            text[length++] = '"';
            text[length] = '\0';
            if (length + 3 >= sizeof text || !exec_exists(common, item->name)) {
                snprintf(error, capacity, "runline: +exec file not found: %.128s", item->name);
                ok = false;
            } else if (!Com_CommandAppend(&common->commands, text)) {
                snprintf(error, capacity, "runline: out of memory");
                ok = false;
            } else {
                Com_CommandExecute(&common->commands, COM_COMMAND_QUEUE);
            }
        } else if (!Com_CvarFind(&common->cvars, item->name)) {
            int n = snprintf(unknown + used, sizeof unknown - used, "%s%.64s", used ? ", " : "", item->name);
            if (n > 0 && (size_t)n < sizeof unknown - used)
                used += (size_t)n;
        } else if (!Com_CvarSet(&common->cvars, item->name, item->value)) {
            snprintf(error, capacity, "runline: %.64s refuses the value \"%.64s\"", item->name, item->value);
            ok = false;
        }
    }
    if (ok && used) {
        snprintf(error, capacity, "runline: unknown cvar: %s", unknown);
        ok = false;
    }
    if (ok) {
        /* Whatever changed, or appeared, stays out of the archive for this run. */
        for (size_t i = 0; i < common->cvars.count; ++i) {
            Com_Cvar *var = &common->cvars.entries[i];
            const Com_Cvar *old = Com_CvarFind(before, var->name);
            if (!old) {
                var->override = 2;
            } else if (strcmp(old->value, var->value)) {
                var->override = 1;
                memcpy(var->kept, old->value, sizeof var->kept);
                memcpy(var->applied, var->value, sizeof var->applied);
            }
        }
    }
    free(before);
    return ok;
}
bool Com_Quit(Com_Context *common) {
    if (!common->running)
        return common->quit_saved;
    common->quit_saved = Com_WriteConfig(common, COM_CONFIG);
#if defined(RAGE_NATIVE_CONFIG_IO)
    Com_Print(common, common->quit_saved ? "quit: archived settings saved to " RAGE_SETTINGS_FILE
                                        : "quit: failed to write " RAGE_SETTINGS_FILE);
#else
    Com_Print(common, common->quit_saved ? "quit: archived settings saved to " COM_CONFIG
                                        : "quit: failed to write " COM_CONFIG);
#endif
    common->running = false;
    Com_CommandClear(&common->commands);
    return common->quit_saved;
}
void Com_Shutdown(Com_Context *common) {
    common->running = false;
    Com_CommandBufferFree(&common->commands);
    Com_FSShutdown(&common->files);
}
