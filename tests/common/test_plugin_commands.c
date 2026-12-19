/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: Quake III style plugins. An external module owns some state, registers any number of commands with that state as
 * their context, is called back through the host's command queue, and unloads by taking all of its commands off again. The
 * host's registry has no fixed count, name length, argument count or argument length. */
#include "qcommon/com_public.h"
#include "../test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PLUGINS = 30, COMMANDS_EACH = 50 };

typedef struct {
    Com_CommandBuffer *host;
    int id;
    size_t calls[COMMANDS_EACH];
    char last_argument[64];
    size_t last_argc;
    bool unload_on_call;
} Plugin;

static size_t unknown_calls;
static char unknown_name[64];

static void plugin_command(void *context, const Com_Command *command) {
    Plugin *plugin = context;
    int k = -1;
    Test_Check(command->argc >= 1 && sscanf(command->argv[0], "plug%*d_cmd%d", &k) == 1 && k >= 0 && k < COMMANDS_EACH,
               "a plugin command is called by one of its own names");
    ++plugin->calls[k];
    plugin->last_argc = command->argc;
    snprintf(plugin->last_argument, sizeof plugin->last_argument, "%.40s", command->argc > 1 ? command->argv[1] : "");
    if (plugin->unload_on_call) /* a command may unload its own plugin while it runs */
        Test_Check(Com_CommandUnregisterContext(plugin->host, plugin) == COMMANDS_EACH, "unload from inside a command");
}
static void unknown_command(void *context, const Com_Command *command) {
    (void)context;
    ++unknown_calls;
    snprintf(unknown_name, sizeof unknown_name, "%.60s", command->argv[0]);
}
static void core_command(void *context, const Com_Command *command) {
    ++*(size_t *)context;
    (void)command;
}

/* Loading a plugin: its commands, each with help, registered against its own state. */
static bool plugin_load(Plugin *plugin, Com_CommandBuffer *host, int id) {
    *plugin = (Plugin){.host = host, .id = id};
    for (int k = 0; k < COMMANDS_EACH; ++k) {
        char name[32], help[48];
        snprintf(name, sizeof name, "plug%d_cmd%d", id, k);
        snprintf(help, sizeof help, "plugin %d command %d", id, k);
        if (!Com_CommandRegisterHelp(host, name, help, plugin_command, plugin)) {
            (void)Com_CommandUnregisterContext(host, plugin); /* a failed load leaves nothing behind */
            return false;
        }
    }
    return true;
}

static void many_plugins(void) {
    Com_CommandBuffer host = {0};
    static Plugin plugins[PLUGINS];
    size_t core_calls = 0;
    Test_Check(Com_CommandRegisterHelp(&host, "echo", "the host's own", core_command, &core_calls), "a host command");
    for (int id = 0; id < PLUGINS; ++id) Test_Check(plugin_load(&plugins[id], &host, id), "a plugin loads");
    Test_Check(host.count == 1 + PLUGINS * COMMANDS_EACH && host.capacity >= host.count,
               "fifteen hundred plugin commands registered beside the host's");

    /* Every command answers its own plugin, with its own arguments, in one queue pass. */
    for (int id = 0; id < PLUGINS; ++id)
        for (int k = 0; k < COMMANDS_EACH; ++k) {
            char text[64];
            snprintf(text, sizeof text, "plug%d_cmd%d arg%d", id, k, id);
            Test_Check(Com_CommandAppend(&host, text), "queue a plugin command");
        }
    Test_Check(Com_CommandAppend(&host, "echo") && Com_CommandExecute(&host, SIZE_MAX) == PLUGINS * COMMANDS_EACH + 1,
               "the whole queue runs in one pass");
    Test_Check(core_calls == 1, "the host's command still answers");
    bool all_once = true;
    for (int id = 0; id < PLUGINS; ++id) {
        char expect[16];
        snprintf(expect, sizeof expect, "arg%d", id);
        all_once = all_once && plugins[id].last_argc == 2 && !strcmp(plugins[id].last_argument, expect);
        for (int k = 0; k < COMMANDS_EACH; ++k) all_once = all_once && plugins[id].calls[k] == 1;
    }
    Test_Check(all_once, "each command reached its own plugin exactly once with its own argument");

    /* Names and help are the registry's own copies: the caller's strings may go. */
    Test_Check(!strcmp(Com_CommandHelp(&host, "plug7_cmd9"), "plugin 7 command 9") &&
                   Com_CommandCompleteCount(&host, "plug7_") == COMMANDS_EACH &&
                   Com_CommandCompleteCount(&host, "plug") == PLUGINS * COMMANDS_EACH && Com_CommandCompleteCount(&host, "e") == 1,
               "help and prefix completion see every plugin");

    /* Another module may not take a name that is in use. */
    Test_Check(!Com_CommandRegister(&host, "echo", plugin_command, &plugins[0]) &&
                   !Com_CommandRegister(&host, "plug3_cmd4", plugin_command, &plugins[0]),
               "a name in use is refused, host's and plugin's alike");

    /* Unload plugin 7: its commands go, no other does, and a second unload finds nothing. */
    host.unknown = unknown_command;
    Test_Check(Com_CommandUnregisterContext(&host, &plugins[7]) == COMMANDS_EACH &&
                   host.count == 1 + (PLUGINS - 1) * COMMANDS_EACH,
               "unload takes exactly the plugin's commands");
    Test_Check(Com_CommandUnregisterContext(&host, &plugins[7]) == 0 && Com_CommandUnregisterContext(&host, NULL) == 0,
               "a second unload and a NULL context take nothing");
    Test_Check(!Com_CommandFind(&host, "plug7_cmd0") && Com_CommandFind(&host, "plug6_cmd49") &&
                   Com_CommandFind(&host, "plug8_cmd0") && Com_CommandCompleteCount(&host, "plug7_") == 0,
               "the neighbours stay");
    Test_Check(!strcmp(host.entries[0].name, "echo") && !strcmp(host.entries[1].name, "plug0_cmd0") &&
                   !strcmp(host.entries[1 + 7 * COMMANDS_EACH].name, "plug8_cmd0"),
               "the order of the others is kept");
    unknown_calls = 0;
    Test_Check(Com_CommandAppend(&host, "plug7_cmd3 now;plug8_cmd3") && Com_CommandExecute(&host, 10) == 2 && unknown_calls == 1 &&
                   !strcmp(unknown_name, "plug7_cmd3") && plugins[8].calls[3] == 2 && plugins[7].calls[3] == 1,
               "an unloaded plugin's command is unknown, the others run");
    /* The freed names are free for another module. */
    Plugin reborn;
    Test_Check(plugin_load(&reborn, &host, 7) && host.count == 1 + PLUGINS * COMMANDS_EACH, "the plugin loads again");
    Test_Check(Com_CommandAppend(&host, "plug7_cmd3 again") && Com_CommandExecute(&host, 10) == 1 && reborn.calls[3] == 1 &&
                   !strcmp(reborn.last_argument, "again"),
               "and answers again");

    /* A plugin unloads itself from inside its own command. */
    plugins[12].unload_on_call = true;
    Test_Check(Com_CommandAppend(&host, "plug12_cmd5;plug12_cmd6;plug13_cmd6") && Com_CommandExecute(&host, 10) == 3 &&
                   plugins[12].calls[5] == 1 && plugins[12].calls[6] == 0 && plugins[13].calls[6] == 2 &&
                   !Com_CommandFind(&host, "plug12_cmd0") && Com_CommandFind(&host, "plug13_cmd0"),
               "a self unload stops that plugin's later commands and nobody else's");
    Com_CommandBufferFree(&host);
    Test_Check(!host.count && !host.entries, "the host frees what is left");
}

/* A failed load takes back what it registered. */
static void failed_load(void) {
    Com_CommandBuffer host = {0};
    Plugin squatter, loser;
    Test_Check(Com_CommandRegister(&host, "plug5_cmd20", plugin_command, &squatter), "another module holds one of the names");
    Test_Check(!plugin_load(&loser, &host, 5) && host.count == 1 && Com_CommandFind(&host, "plug5_cmd20") &&
                   !Com_CommandFind(&host, "plug5_cmd0"),
               "a load that meets a taken name leaves nothing of itself");
    Com_CommandBufferFree(&host);
}

/* No limit on a name, an argument or an argument count either. */
static void no_limits(void) {
    Com_CommandBuffer host = {0};
    size_t calls = 0;
    char *name = malloc(5001), *text = malloc(5001 + 1 + 100000 + 1);
    Test_Check(name && text, "fixture memory");
    memset(name, 'n', 5000);
    name[5000] = '\0';
    Test_Check(Com_CommandRegister(&host, name, core_command, &calls), "a five thousand byte command name registers");
    memcpy(text, name, 5000);
    size_t at = 5000;
    for (int i = 0; i < 20000; ++i) {
        text[at++] = ' ';
        text[at++] = 'a';
        text[at++] = 'b';
        text[at++] = 'c';
    }
    text[at] = '\0';
    Test_Check(Com_CommandAppend(&host, text) && Com_CommandExecute(&host, 1) == 1 && calls == 1,
               "and runs with twenty thousand arguments");
    free(name);
    free(text);
    Com_CommandBufferFree(&host);
}

int main(void) {
    many_plugins();
    failed_load();
    no_limits();
    return 0;
}
