/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_cheatcmd.h"
#include "com_matchspec.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#if defined(__GNUC__)
__attribute__((format(printf, 2, 3)))
#endif
static void say(Com_CheatConsole *console, const char *format, ...) {
    char line[COM_COMMAND_TEXT];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);
    Com_Print(console->common, line);
}

static void describe(Com_CheatConsole *console, int i) {
    const Com_CheatOps *ops = &console->ops;
    if (ops->locked(i))
        say(console, "cheat %d: %s, locked until %d unlocks (have %d)", i, ops->is_on(i) ? "on" : "off", ops->need(i),
            ops->total());
    else
        say(console, "cheat %d: %s", i, ops->is_on(i) ? "on" : "off");
}

/* Sets cheat i to want (1 on, 0 off, -1 flip) and reports. A locked cheat is left alone and said so. */
static void apply(Com_CheatConsole *console, int i, int want) {
    const Com_CheatOps *ops = &console->ops;
    if (ops->locked(i)) {
        say(console, "cheat %d: locked until %d unlocks (have %d)", i, ops->need(i), ops->total());
        return;
    }
    ops->set(i, want < 0 ? !ops->is_on(i) : want);
    describe(console, i);
}

static void cheat_command(void *context, const Com_Command *command) {
    Com_CheatConsole *console = context;
    const Com_CheatOps *ops = &console->ops;
    const char *verb = command->argc > 1 ? command->argv[1] : "list";
    int want = 0, which = -1;

    if (!strcmp(verb, "list")) {
        for (int i = 0; i < ops->count; ++i)
            describe(console, i);
        say(console, "%d cheats, %d unlocks earned", ops->count, ops->total());
        return;
    }
    if (!strcmp(verb, "unlock")) {
        ops->unlock_all();
        say(console, "all cheats unlocked");
        return;
    }
    if (!strcmp(verb, "on") || !strcmp(verb, "off") || !strcmp(verb, "toggle")) {
        want = verb[0] == 'o' ? verb[1] == 'n' : -1;
        if (command->argc != 3 ||
            (strcmp(command->argv[2], "all") && !Com_MatchParseInt(command->argv[2], 0, ops->count - 1, &which))) {
            say(console, "usage: cheat %s <0-%d|all>", verb, ops->count - 1);
            return;
        }
        if (which >= 0) {
            apply(console, which, want);
            return;
        }
        for (int i = 0; i < ops->count; ++i)
            if (!ops->locked(i))
                apply(console, i, want);
            else if (want == 0 && ops->is_on(i))
                apply(console, i, 0); /* reports the lock: Cheat_Set keeps a locked cheat as it is */
        return;
    }
    say(console, "usage: cheat <list|on|off|toggle|unlock> [n|all]");
}

bool Com_CheatConsoleInit(Com_CheatConsole *console, Com_Context *common, const Com_CheatOps *ops) {
    if (!console || !common || !ops || ops->count <= 0 || !ops->is_on || !ops->set || !ops->need || !ops->total ||
        !ops->locked || !ops->unlock_all)
        return false;
    *console = (Com_CheatConsole){.common = common, .ops = *ops};
    if (Com_CommandFind(&common->commands, "cheat"))
        return false;
    return Com_CommandRegisterHelp(&common->commands, "cheat",
                                   "cheat <list|on|off|toggle|unlock> [n|all] : the cartridge cheats", cheat_command,
                                   console);
}

void Com_CheatConsoleShutdown(Com_CheatConsole *console) {
    if (!console || !console->common)
        return;
    const Com_CommandEntry *entry = Com_CommandFind(&console->common->commands, "cheat");
    if (entry && entry->context == console)
        (void)Com_CommandUnregister(&console->common->commands, "cheat");
}
