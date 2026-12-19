/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_public.h"
#include "../test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    Com_CommandBuffer *buffer;
    size_t calls;
    char *value;
} Capture;
static void capture_command(void *context, const Com_Command *command) {
    Capture *capture = context;
    ++capture->calls;
    free(capture->value);
    capture->value = NULL;
    if (command->argc > 1) {
        capture->value = malloc(strlen(command->argv[1]) + 1);
        Test_Check(capture->value != NULL, "capture memory");
        strcpy(capture->value, command->argv[1]);
    }
    if (command->argc > 1 && strcmp(command->argv[1], "append") == 0)
        Test_Check(Com_CommandAppend(capture->buffer, "record nested"),
                   "callback enqueues another command");
}
static size_t other_calls;
static void other_command(void *context, const Com_Command *command) {
    (void)context;
    (void)command;
    ++other_calls;
}
/* A handler that removes itself and registers another while it runs. */
static void churn_command(void *context, const Com_Command *command) {
    Com_CommandBuffer *buffer = context;
    (void)command;
    Test_Check(Com_CommandUnregister(buffer, "churn"), "a command removes itself while it runs");
    for (int i = 0; i < 64; ++i) {
        char name[16];
        snprintf(name, sizeof name, "grown%d", i);
        Test_Check(Com_CommandRegister(buffer, name, other_command, NULL), "register while running");
    }
}

static void parsing(void) {
    Com_Command command;
    const char *remaining;
    Test_Check(Com_ParseCommand("record \"two; words\" \"\";record next", &command, &remaining),
               "parse quoted delimiter");
    Test_Check(command.argc == 3 && strcmp(command.argv[1], "two; words") == 0 &&
                   !command.argv[2][0] && !command.argv[3] && strcmp(remaining, "record next") == 0,
               "quote and remainder contents");
    Com_CommandRelease(&command);
    Test_Check(Com_ParseCommand("record \"a\\\"b\\\\c\"\n", &command, &remaining) &&
                   strcmp(command.argv[1], "a\"b\\c") == 0,
               "escaped quote and slash");
    Com_CommandRelease(&command);
    Test_Check(Com_ParseCommand("record x // skip; command\nrecord y", &command, &remaining) &&
                   command.argc == 2 && strcmp(remaining, "record y") == 0,
               "line comments");
    Com_CommandRelease(&command);
    Test_Check(!Com_ParseCommand("record \"unterminated", &command, &remaining) && !command.argc &&
                   !command.argv && !command.storage,
               "unterminated quote rejected with an empty command");
    Test_Check(Com_ParseCommand("   ", &command, &remaining) && !command.argc && !*remaining,
               "blank text is an empty command");
    Com_CommandRelease(&command);
    /* No argument count and no argument length limit. */
    enum { ARGS = 500, LONG = 5000 };
    char *many = malloc(ARGS * 2 + 1);
    char *token = malloc(LONG + 1);
    Test_Check(many && token, "fixture memory");
    for (int i = 0; i < ARGS; ++i) {
        many[i * 2] = 'a';
        many[i * 2 + 1] = ' ';
    }
    many[ARGS * 2] = '\0';
    Test_Check(Com_ParseCommand(many, &command, &remaining) && command.argc == ARGS &&
                   !command.argv[ARGS] && !strcmp(command.argv[ARGS - 1], "a"),
               "five hundred arguments parse");
    Com_CommandRelease(&command);
    memset(token, 'b', LONG);
    token[LONG] = '\0';
    Test_Check(Com_ParseCommand(token, &command, &remaining) && command.argc == 1 &&
                   strlen(command.argv[0]) == LONG,
               "a five thousand byte argument parses whole");
    Com_CommandRelease(&command);
    Com_CommandRelease(&command);
    free(many);
    free(token);
}

static void registry(void) {
    Com_CommandBuffer buffer = {0};
    Capture capture = {.buffer = &buffer};
    Test_Check(Com_CommandRegister(&buffer, "record", capture_command, &capture), "register command");
    Test_Check(!Com_CommandRegister(&buffer, "record", capture_command, &capture),
               "duplicate registration rejected");
    Test_Check(!Com_CommandRegister(&buffer, "", capture_command, NULL) &&
                   !Com_CommandRegister(&buffer, NULL, capture_command, NULL) &&
                   !Com_CommandRegister(&buffer, "two words", capture_command, NULL) &&
                   !Com_CommandRegister(&buffer, "semi;colon", capture_command, NULL) &&
                   !Com_CommandRegister(&buffer, "quo\"te", capture_command, NULL) &&
                   !Com_CommandRegister(&buffer, "x", NULL, NULL) && buffer.count == 1,
               "unusable names and no function rejected");
    Test_Check(Com_CommandAppend(&buffer, "record first;record second"), "append multiple commands");
    Test_Check(Com_CommandExecute(&buffer, 1) == 1 && capture.calls == 1 && strcmp(capture.value, "first") == 0,
               "execution budget retains remainder");
    Test_Check(Com_CommandExecute(&buffer, 10) == 1 && capture.calls == 2 && !buffer.length,
               "drain remainder");
    Test_Check(Com_CommandAppend(&buffer, "record append") && Com_CommandExecute(&buffer, 10) == 2 &&
                   strcmp(capture.value, "nested") == 0,
               "callback safely appends");
    Test_Check(Com_CommandAppend(&buffer, "unknown;record \"bad") && Com_CommandExecute(&buffer, 10) == 2 &&
                   capture.calls == 4,
               "unknown and malformed commands do not call handlers");
    /* The queue has no fixed size: a megabyte of text queues whole, runs, and a NULL text refuses. */
    size_t huge_size = (size_t)1 << 20;
    char *huge = malloc(huge_size + 1);
    Test_Check(huge != NULL, "fixture memory");
    memcpy(huge, "record ", 7);
    memset(huge + 7, 'x', huge_size - 7);
    huge[huge_size] = '\0';
    Test_Check(Com_CommandAppend(&buffer, huge) && buffer.length == huge_size + 1 && buffer.text_capacity > huge_size,
               "a megabyte command queues");
    Test_Check(!Com_CommandAppend(&buffer, NULL) && !Com_CommandPrepend(&buffer, NULL) && buffer.length == huge_size + 1,
               "NULL text refuses and leaves the queue");
    Test_Check(Com_CommandExecute(&buffer, 1) == 1 && capture.calls == 5 && strlen(capture.value) == huge_size - 7,
               "the megabyte command ran as one command with its whole argument");
    free(huge);
    Test_Check(!buffer.length, "the queue drained");
    Com_CommandClear(&buffer);
    Test_Check(Com_CommandAppend(&buffer, "record pending") && Com_CommandExecute(&buffer, 0) == 0 &&
                   buffer.length > 0,
               "zero budget does not consume queue");
    Com_CommandBufferFree(&buffer);
    Test_Check(!buffer.length && !buffer.count && !buffer.entries, "free empties the buffer and its queue");
    free(capture.value);
}

static void growth_and_removal(void) {
    Com_CommandBuffer buffer = {0};
    /* Far past any small fixed table, with help text kept per command. */
    for (int i = 0; i < 1000; ++i) {
        char name[24], help[40];
        snprintf(name, sizeof name, "cmd%04d", i);
        snprintf(help, sizeof help, "help %d", i);
        Test_Check(Com_CommandRegisterHelp(&buffer, name, i % 2 ? help : NULL, other_command, NULL),
                   "register one of a thousand");
    }
    Test_Check(buffer.count == 1000 && buffer.capacity >= 1000, "a thousand commands registered");
    Test_Check(!strcmp(Com_CommandHelp(&buffer, "cmd0001"), "help 1") && !strcmp(Com_CommandHelp(&buffer, "cmd0000"), "") &&
                   !Com_CommandHelp(&buffer, "cmd1000"),
               "help text, none, and unknown");
    /* Names longer than the old 63 byte limit. */
    char longname[300];
    memset(longname, 'n', sizeof longname - 1);
    longname[sizeof longname - 1] = '\0';
    Test_Check(Com_CommandRegister(&buffer, longname, other_command, NULL) && Com_CommandFind(&buffer, longname),
               "a long command name registers");
    Test_Check(Com_CommandUnregister(&buffer, longname) && !Com_CommandFind(&buffer, longname),
               "and unregisters");
    Test_Check(!Com_CommandUnregister(&buffer, "cmd9999") && !Com_CommandUnregister(&buffer, longname) &&
                   !Com_CommandUnregister(&buffer, NULL),
               "removing an unknown command refuses");
    Test_Check(Com_CommandUnregister(&buffer, "cmd0000") && Com_CommandUnregister(&buffer, "cmd0500") &&
                   Com_CommandUnregister(&buffer, "cmd0999") && buffer.count == 997,
               "first, middle and last remove");
    Test_Check(!strcmp(buffer.entries[0].name, "cmd0001") && !strcmp(buffer.entries[498].name, "cmd0499") &&
                   !strcmp(buffer.entries[499].name, "cmd0501") && !strcmp(buffer.entries[996].name, "cmd0998"),
               "the others keep their order");
    Test_Check(Com_CommandRegister(&buffer, "cmd0500", other_command, NULL) && Com_CommandFind(&buffer, "cmd0500"),
               "a removed name registers again");
    other_calls = 0;
    Test_Check(Com_CommandAppend(&buffer, "cmd0001;cmd0000;cmd0500") && Com_CommandExecute(&buffer, 10) == 3 &&
                   other_calls == 2,
               "a removed command no longer runs, the others do");
    Com_CommandBufferFree(&buffer);
}

static void running_changes(void) {
    Com_CommandBuffer buffer = {0};
    other_calls = 0;
    Test_Check(Com_CommandRegister(&buffer, "churn", churn_command, &buffer) &&
                   Com_CommandAppend(&buffer, "churn;grown63;churn") && Com_CommandExecute(&buffer, 10) == 3,
               "a handler registers and removes commands while the queue runs");
    Test_Check(other_calls == 1 && !Com_CommandFind(&buffer, "churn") && buffer.count == 64,
               "the commands it added run, the one it removed does not");
    Com_CommandBufferFree(&buffer);
}

static void completion(void) {
    Com_CommandBuffer buffer = {0};
    static const char *const names[] = {"map", "mode", "matchspec", "players", "demo", "bots", "echo", "exec", "set",
                                        "seta"};
    for (size_t i = 0; i < sizeof names / sizeof *names; ++i)
        Test_Check(Com_CommandRegister(&buffer, names[i], other_command, NULL), "register for completion");
    char common[64];
    Test_Check(Com_CommandCompleteCount(&buffer, "m") == 3 && Com_CommandCompleteCount(&buffer, "") == 10 &&
                   Com_CommandCompleteCount(&buffer, "zz") == 0 && Com_CommandCompleteCount(&buffer, "set") == 2,
               "match counts");
    Test_Check(!strcmp(Com_CommandCompleteAt(&buffer, "m", 0)->name, "map") &&
                   !strcmp(Com_CommandCompleteAt(&buffer, "m", 1)->name, "matchspec") &&
                   !strcmp(Com_CommandCompleteAt(&buffer, "m", 2)->name, "mode") &&
                   !Com_CommandCompleteAt(&buffer, "m", 3) && !Com_CommandCompleteAt(&buffer, "zz", 0),
               "matches come in name order");
    Test_Check(!strcmp(Com_CommandCompleteAt(&buffer, "", 0)->name, "bots") &&
                   !strcmp(Com_CommandCompleteAt(&buffer, "", 9)->name, "seta"),
               "an empty prefix lists every command in order");
    Test_Check(Com_CommandComplete(&buffer, "ma", common, sizeof common) == 2 && !strcmp(common, "ma"),
               "ma shares ma");
    Test_Check(Com_CommandComplete(&buffer, "mat", common, sizeof common) == 1 && !strcmp(common, "matchspec"),
               "one match completes whole");
    Test_Check(Com_CommandComplete(&buffer, "e", common, sizeof common) == 2 && !strcmp(common, "e"),
               "echo and exec share only e");
    Test_Check(Com_CommandComplete(&buffer, "se", common, sizeof common) == 2 && !strcmp(common, "set"),
               "set and seta share set");
    Test_Check(Com_CommandComplete(&buffer, "zz", common, sizeof common) == 0 && !strcmp(common, "zz"),
               "no match keeps the prefix");
    Test_Check(Com_CommandComplete(&buffer, "mat", common, 4) == 1 && !strcmp(common, "mat"),
               "a small output is cut and terminated");
    Test_Check(Com_CommandComplete(&buffer, NULL, common, sizeof common) == 0 && !common[0] &&
                   Com_CommandCompleteCount(&buffer, NULL) == 0,
               "no prefix is no match");
    Test_Check(Com_CommandUnregister(&buffer, "mode") && Com_CommandComplete(&buffer, "m", common, sizeof common) == 2 &&
                   !strcmp(common, "ma"),
               "completion follows unregistration");
    Com_CommandBufferFree(&buffer);
}

int main(void) {
    parsing();
    registry();
    growth_and_removal();
    running_changes();
    completion();
    return 0;
}
