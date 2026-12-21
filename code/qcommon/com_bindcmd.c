/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_bindcmd.h"
#include "com_matchspec.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
static void say(Com_BindConsole *console, const char *format, ...) {
    char line[COM_COMMAND_TEXT];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    Com_Print(console->common, line);
}

static bool same_word(const char *a, const char *b) {
    for (; *a && *b; ++a, ++b)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b))
            return false;
    return !*a && !*b;
}

static bool parse_player(Com_BindConsole *console, const char *text, int *player) {
    if (!Com_MatchParseInt(text, 1, console->ops.players, player)) {
        say(console, "no such player \"%s\", use 1-%d", text, console->ops.players);
        return false;
    }
    --*player;
    return true;
}
static bool parse_device(Com_BindConsole *console, const char *text, int *device) {
    for (int d = 0; d < console->ops.devices; ++d)
        if (same_word(console->ops.device_name(d), text)) {
            *device = d;
            return true;
        }
    say(console, "no such device \"%s\"", text);
    return false;
}
static bool parse_action(Com_BindConsole *console, const char *text, int *action) {
    for (int a = 0; a < console->ops.actions; ++a)
        if (same_word(console->ops.action_name(a), text)) {
            *action = a;
            return true;
        }
    if (Com_MatchParseInt(text, 0, console->ops.actions - 1, action))
        return true;
    say(console, "no such action \"%s\", bindlist names them", text);
    return false;
}
static bool parse_slot(Com_BindConsole *console, const char *text, int *slot) {
    if (!Com_MatchParseInt(text, 1, console->ops.slots, slot)) {
        say(console, "no such slot \"%s\", use 1-%d", text, console->ops.slots);
        return false;
    }
    --*slot;
    return true;
}

static void show_action(Com_BindConsole *console, int player, int device, int action) {
    char text[2][64] = {"-", "-"};
    for (int s = 0; s < console->ops.slots && s < 2; ++s) {
        Com_BindControl control;
        if (console->ops.get(console->context, player, device, s, action, &control) && control.kind)
            console->ops.format(device, &control, text[s], sizeof text[s]);
    }
    say(console, "player %d %s %s: %s, %s", player + 1, console->ops.device_name(device), console->ops.action_name(action),
        text[0], text[1]);
}

static void bind_command(void *context, const Com_Command *command) {
    Com_BindConsole *console = context;
    int player, device, action, slot = 0;
    Com_BindControl control;
    char err[COM_COMMAND_TEXT - 32] = "";
    if (command->argc < 4 || command->argc > 6) {
        say(console, "usage: bind <player> <device> <action> [control [slot]]");
        return;
    }
    if (!parse_player(console, command->argv[1], &player) || !parse_device(console, command->argv[2], &device) ||
        !parse_action(console, command->argv[3], &action))
        return;
    if (command->argc == 4) {
        show_action(console, player, device, action);
        return;
    }
    if (!console->ops.parse(device, command->argv[4], &control)) {
        say(console, "bind: no %s control \"%s\"", console->ops.device_name(device), command->argv[4]);
        return;
    }
    if (command->argc == 6 && !parse_slot(console, command->argv[5], &slot))
        return;
    if (!console->ops.set(console->context, player, device, slot, action, &control, err, sizeof err))
        say(console, "bind: %s", err[0] ? err : "refused");
    else
        show_action(console, player, device, action);
}

static void unbind_command(void *context, const Com_Command *command) {
    Com_BindConsole *console = context;
    int player, device, action, slot = -1;
    const Com_BindControl none = {0};
    char err[COM_COMMAND_TEXT - 32] = "";
    if (command->argc < 4 || command->argc > 5) {
        say(console, "usage: unbind <player> <device> <action> [slot]");
        return;
    }
    if (!parse_player(console, command->argv[1], &player) || !parse_device(console, command->argv[2], &device) ||
        !parse_action(console, command->argv[3], &action))
        return;
    if (command->argc == 5 && !parse_slot(console, command->argv[4], &slot))
        return;
    for (int s = 0; s < console->ops.slots; ++s)
        if ((slot < 0 || s == slot) &&
            !console->ops.set(console->context, player, device, s, action, &none, err, sizeof err)) {
            say(console, "unbind: %s", err[0] ? err : "refused");
            return;
        }
    show_action(console, player, device, action);
}

static void unbindall_command(void *context, const Com_Command *command) {
    Com_BindConsole *console = context;
    int player, device = -1;
    char err[COM_COMMAND_TEXT - 32] = "";
    if (command->argc < 2 || command->argc > 3) {
        say(console, "usage: unbindall <player> [device]");
        return;
    }
    if (!parse_player(console, command->argv[1], &player) || (command->argc == 3 && !parse_device(console, command->argv[2], &device)))
        return;
    for (int d = 0; d < console->ops.devices; ++d)
        if ((device < 0 || d == device) && !console->ops.clear_device(console->context, player, d, err, sizeof err)) {
            say(console, "unbindall: %s", err[0] ? err : "refused");
            return;
        }
    say(console, "player %d %s unbound", player + 1, device < 0 ? "controls" : console->ops.device_name(device));
}

static void bindlist_command(void *context, const Com_Command *command) {
    Com_BindConsole *console = context;
    int first = 0, last = console->ops.players - 1, player, device, dfirst = 0, dlast = console->ops.devices - 1;
    size_t shown = 0;
    if (command->argc > 3) {
        say(console, "usage: bindlist [player] [device]");
        return;
    }
    if (command->argc > 1) {
        if (!parse_player(console, command->argv[1], &player))
            return;
        first = last = player;
    }
    if (command->argc > 2) {
        if (!parse_device(console, command->argv[2], &device))
            return;
        dfirst = dlast = device;
    }
    for (int p = first; p <= last; ++p)
        for (int d = dfirst; d <= dlast; ++d)
            for (int a = 0; a < console->ops.actions; ++a) {
                Com_BindControl control;
                bool bound = false;
                for (int s = 0; s < console->ops.slots; ++s)
                    bound |= console->ops.get(console->context, p, d, s, a, &control) && control.kind;
                if (bound) {
                    show_action(console, p, d, a);
                    ++shown;
                }
            }
    say(console, "%zu bound", shown);
}

static const struct {
    const char *name, *help;
    Com_CommandFn function;
} commands[] = {
    {"bind", "bind <player> <device> <action> [control [slot]] : show or set a binding", bind_command},
    {"unbind", "unbind <player> <device> <action> [slot] : clear a binding", unbind_command},
    {"unbindall", "unbindall <player> [device] : clear every binding of a device", unbindall_command},
    {"bindlist", "bindlist [player] [device] : list the bindings", bindlist_command},
};
#define COMMANDS (sizeof commands / sizeof commands[0])

bool Com_BindConsoleInit(Com_BindConsole *console, Com_Context *common, const Com_BindOps *ops, void *context) {
    if (!console || !common || !ops || ops->players <= 0 || ops->devices <= 0 || ops->slots <= 0 || ops->actions <= 0 ||
        !ops->device_name || !ops->action_name || !ops->parse || !ops->format || !ops->get || !ops->set ||
        !ops->clear_device)
        return false;
    for (size_t i = 0; i < COMMANDS; ++i)
        if (Com_CommandFind(&common->commands, commands[i].name))
            return false;
    *console = (Com_BindConsole){.common = common, .ops = *ops, .context = context};
    for (size_t i = 0; i < COMMANDS; ++i)
        if (!Com_CommandRegisterHelp(&common->commands, commands[i].name, commands[i].help, commands[i].function,
                                     console)) {
            while (i--)
                (void)Com_CommandUnregister(&common->commands, commands[i].name);
            return false;
        }
    return true;
}

void Com_BindConsoleShutdown(Com_BindConsole *console) {
    if (!console || !console->common)
        return;
    for (size_t i = 0; i < COMMANDS; ++i) {
        const Com_CommandEntry *entry = Com_CommandFind(&console->common->commands, commands[i].name);
        if (entry && entry->context == console)
            (void)Com_CommandUnregister(&console->common->commands, commands[i].name);
    }
}
