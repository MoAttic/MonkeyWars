/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_public.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

/* Real commands, cvars and filesystem; only platform I/O and logging are mocked. */
static Com_Context common;
static char saved[COM_COMMAND_QUEUE];
static size_t writes;
static size_t log_lines;
static char last_log[COM_COMMAND_TEXT];

void Sys_Log(const char *message) {
    ++log_lines;
    snprintf(last_log, sizeof last_log, "%s", message);
}
void Sys_Free(void *memory) {
    free(memory);
}
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    const char *text = !strcmp(path, "user/" COM_CONFIG) ? saved
                       : !strcmp(path, "user/extra.cfg")  ? "set r_fpsUnlock 1\nseta session_only \"x y\"\n"
                                                           : NULL;
    *size = text ? strlen(text) : 0;
    if (!*size || *size > maximum)
        return NULL;
    char *copy = malloc(*size + 1);
    Test_Check(copy != NULL, "mock config allocation");
    memcpy(copy, text, *size + 1);
    return copy;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path;
    (void)buffer;
    (void)capacity;
    *size = 0;
    return false;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    Test_Check(!strcmp(path, "user/" COM_CONFIG), "only the user config is written");
    Test_Check(size < sizeof saved, "archive fits");
    memcpy(saved, buffer, size);
    saved[size] = '\0';
    ++writes;
    return true;
}

static void init(void) {
    Test_Check(Com_Init(&common, "user", "user"), "common init");
    Test_Check(Com_CvarRegister(&common.cvars, "r_fpsUnlock", "0", COM_CVAR_ARCHIVE), "register r_fpsUnlock");
    Test_Check(Com_CvarRegister(&common.cvars, "r_note", "plain", COM_CVAR_ARCHIVE), "register r_note");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(!common.commands.length, "startup configs drained");
}
static bool run(char **argv, int argc, char *error, int *rest_argc) {
    Com_RunLine line;
    char *rest[16];
    Test_Check(Com_RunLineParse(&line, argc, argv, rest, rest_argc, error, COM_COMMAND_TEXT), "parse");
    return Com_RunLineApply(&common, &line, error, COM_COMMAND_TEXT);
}
static const char *value(const char *name) {
    const Com_Cvar *var = Com_CvarFind(&common.cvars, name);
    return var ? var->value : "(none)";
}

int main(void) {
    char error[COM_COMMAND_TEXT] = "";
    char *rest[16];
    int rest_argc = 0;
    Com_RunLine line;

    /* Parsing: the engine words leave, everything else stays in order. */
    char *mixed[] = {"ragewars", "--pak", "on", "+set", "r_fpsUnlock", "1", "+exec", "extra.cfg", "--no-dialog"};
    Test_Check(Com_RunLineParse(&line, 9, mixed, rest, &rest_argc, error, sizeof error) && line.count == 2 &&
                   !line.items[0].exec && !strcmp(line.items[0].name, "r_fpsUnlock") &&
                   !strcmp(line.items[0].value, "1") && line.items[1].exec &&
                   !strcmp(line.items[1].name, "extra.cfg") && rest_argc == 4 &&
                   !strcmp(rest[0], "ragewars") && !strcmp(rest[1], "--pak") && !strcmp(rest[2], "on") &&
                   !strcmp(rest[3], "--no-dialog") && !rest[4],
               "parse splits +set and +exec from the game's own words");
    char *short_set[] = {"ragewars", "+set", "r_fpsUnlock"};
    Test_Check(!Com_RunLineParse(&line, 3, short_set, rest, &rest_argc, error, sizeof error) &&
                   strstr(error, "+set needs a cvar and a value"),
               "+set without a value is refused");
    char *short_exec[] = {"ragewars", "+exec"};
    Test_Check(!Com_RunLineParse(&line, 2, short_exec, rest, &rest_argc, error, sizeof error) &&
                   strstr(error, "+exec needs a file name"),
               "+exec without a file is refused");
    char *odd[] = {"ragewars", "+map", "x"};
    Test_Check(!Com_RunLineParse(&line, 3, odd, rest, &rest_argc, error, sizeof error) &&
                   strstr(error, "+map"),
               "an unknown plus word is refused and named");

    /* +set applies for the run and never reaches the archive. */
    init();
    char *set_one[] = {"ragewars", "+set", "r_fpsUnlock", "1"};
    Test_Check(run(set_one, 4, error, &rest_argc) && !strcmp(value("r_fpsUnlock"), "1"), "+set changes the cvar");
    Test_Check(Com_WriteConfig(&common, COM_CONFIG) && writes == 1 && strstr(saved, "seta r_fpsUnlock \"0\"") &&
                   !strstr(saved, "seta r_fpsUnlock \"1\""),
               "the archive keeps the value from before +set");
    Com_Shutdown(&common);

    /* Quoting: spaces, quotes, backslashes and semicolons arrive as one value. */
    init();
    char *quoted[] = {"ragewars", "+set", "r_note", "a b;\"c\"\\d"};
    Test_Check(run(quoted, 4, error, &rest_argc) && !strcmp(value("r_note"), "a b;\"c\"\\d") && !common.commands.length,
               "+set takes the next word whole, with no command parsing");
    Test_Check(Com_WriteConfig(&common, COM_CONFIG) && strstr(saved, "seta r_note \"plain\""), "quoted value is not archived");
    Com_Shutdown(&common);

    /* Unknown cvars: every one is named, none is created. */
    init();
    char *unknown[] = {"ragewars", "+set", "r_nope", "1", "+set", "r_fpsUnlock", "1", "+set", "also_nope", "2"};
    Test_Check(!run(unknown, 10, error, &rest_argc) && !strcmp(error, "runline: unknown cvar: r_nope, also_nope") &&
                   !Com_CvarFind(&common.cvars, "r_nope") && !Com_CvarFind(&common.cvars, "also_nope"),
               "unknown cvars are refused with a line naming them");
    Com_Shutdown(&common);

    /* A cvar that refuses its value is refused too. */
    init();
    Test_Check(Com_CvarSet(&common.cvars, "r_note", "plain") && common.cvars.count > 0, "setup");
    common.cvars.entries[Com_CvarFind(&common.cvars, "r_note") - common.cvars.entries].flags |= COM_CVAR_READONLY;
    char *readonly[] = {"ragewars", "+set", "r_note", "x"};
    Test_Check(!run(readonly, 4, error, &rest_argc) && strstr(error, "r_note refuses"), "a refused value is named");
    Com_Shutdown(&common);

    /* +exec runs a config for this run only, including what it registers. */
    init();
    char *exec_cfg[] = {"ragewars", "+exec", "extra.cfg"};
    Test_Check(run(exec_cfg, 3, error, &rest_argc) && !strcmp(value("r_fpsUnlock"), "1") &&
                   !strcmp(value("session_only"), "x y"),
               "+exec runs the config");
    Test_Check(Com_WriteConfig(&common, COM_CONFIG) && strstr(saved, "seta r_fpsUnlock \"0\"") &&
                   !strstr(saved, "session_only"),
               "exec changes and new cvars stay out of the archive");
    Com_Shutdown(&common);

    /* A missing config is refused. */
    init();
    char *missing[] = {"ragewars", "+exec", "nothing.cfg"};
    Test_Check(!run(missing, 3, error, &rest_argc) && strstr(error, "nothing.cfg"), "a missing +exec file is named");
    Com_Shutdown(&common);

    /* A later change by the player is archived: only the override itself is kept out. */
    init();
    Test_Check(run(set_one, 4, error, &rest_argc), "+set again");
    Test_Check(Com_CvarSet(&common.cvars, "r_fpsUnlock", "0") && Com_WriteConfig(&common, COM_CONFIG) &&
                   strstr(saved, "seta r_fpsUnlock \"0\""),
               "a change made after the command line is archived as the player's");
    Com_Shutdown(&common);

    /* The archive calls: the archived value reads through a run line override, a set ends it, a restore brings it back. */
    init();
    Test_Check(!strcmp(Com_CvarArchivedValue(&common.cvars, "r_fpsUnlock"), "0") &&
                   !Com_CvarArchivedValue(&common.cvars, "r_nope"),
               "an untouched variable archives its value and an unknown one has none");
    Test_Check(run(set_one, 4, error, &rest_argc) && !strcmp(value("r_fpsUnlock"), "1") &&
                   !strcmp(Com_CvarArchivedValue(&common.cvars, "r_fpsUnlock"), "0"),
               "a run line value is live and the archive still holds the old one");
    char live_before[COM_VALUE], kept_before[COM_VALUE];
    snprintf(live_before, sizeof live_before, "%s", value("r_fpsUnlock"));
    snprintf(kept_before, sizeof kept_before, "%s", Com_CvarArchivedValue(&common.cvars, "r_fpsUnlock"));
    Test_Check(Com_CvarSetArchived(&common.cvars, "r_fpsUnlock", "1") &&
                   !strcmp(Com_CvarArchivedValue(&common.cvars, "r_fpsUnlock"), "1"),
               "a set ends the override even when it equals the run line value");
    Test_Check(Com_WriteConfig(&common, COM_CONFIG) && strstr(saved, "seta r_fpsUnlock \"1\""),
               "the player's choice that equals the run line value is archived as chosen");
    Test_Check(Com_CvarRestore(&common.cvars, "r_fpsUnlock", live_before, kept_before) &&
                   !strcmp(value("r_fpsUnlock"), "1") &&
                   !strcmp(Com_CvarArchivedValue(&common.cvars, "r_fpsUnlock"), "0"),
               "a restore brings back both the live value and the archived one");
    Test_Check(Com_WriteConfig(&common, COM_CONFIG) && strstr(saved, "seta r_fpsUnlock \"0\""),
               "after the restore the archive keeps the old value again");
    Test_Check(!Com_CvarSetArchived(&common.cvars, "r_nope", "1") &&
                   !Com_CvarRestore(&common.cvars, "r_nope", "1", "1"),
               "an unknown variable is refused by both calls");
    Test_Check(Com_CvarRestore(&common.cvars, "r_note", "x", NULL) && !Com_CvarArchivedValue(&common.cvars, "r_note"),
               "a restore with no archived value makes the variable session only");
    Com_Shutdown(&common);

    /* No items: nothing changes. */
    init();
    char *none[] = {"ragewars"};
    Test_Check(run(none, 1, error, &rest_argc) && !strcmp(value("r_fpsUnlock"), "0"), "an empty run line is a no-op");
    Com_Shutdown(&common);

    log_lines = 0;
    Test_Check(Com_InitWithDefaults(&common, "user", "user", "echo startup marker", true),
               "initialize with deferred startup output");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(run(exec_cfg, 3, error, &rest_argc) && log_lines == 0, "startup output stays deferred through run line");
    size_t pending = common.console_line;
    Com_FlushConsole(&common);
    Test_Check(log_lines == pending && !strcmp(last_log, "exec: extra.cfg queued"),
               "accepted startup flushes the retained output in order");
    Com_FlushConsole(&common);
    Com_Print(&common, "runtime marker");
    Test_Check(log_lines == pending + 1 && !strcmp(last_log, "runtime marker"),
               "flush is final and runtime output is immediate");
    Com_Shutdown(&common);
    puts("runline: set, exec, unknown cvar, quoting, archive and refusal cases passed");
    return 0;
}
