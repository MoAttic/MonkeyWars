/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_public.h"
#include "../test_check.h"
#include <string.h>

typedef struct {
    Com_CommandBuffer *buffer;
    size_t calls;
    char value[COM_COMMAND_TEXT];
} Capture;
static void capture_command(void *context, const Com_Command *command) {
    Capture *capture = context;
    ++capture->calls;
    if (command->argc > 1)
        memcpy(capture->value, command->argv[1], sizeof(capture->value));
    if (command->argc > 1 && strcmp(command->argv[1], "append") == 0)
        Test_Check(Com_CommandAppend(capture->buffer, "record nested"),
                   "callback enqueues another command");
}
int main(void) {
    Com_Command command;
    const char *remaining;
    Test_Check(Com_ParseCommand("record \"two; words\" \"\";record next", &command, &remaining),
               "parse quoted delimiter");
    Test_Check(command.argc == 3 && strcmp(command.argv[1], "two; words") == 0 &&
                   !command.argv[2][0] && strcmp(remaining, "record next") == 0,
               "quote and remainder contents");
    Test_Check(Com_ParseCommand("record \"a\\\"b\\\\c\"\n", &command, &remaining) &&
                   strcmp(command.argv[1], "a\"b\\c") == 0,
               "escaped quote and slash");
    Test_Check(Com_ParseCommand("record x // skip; command\nrecord y", &command, &remaining) &&
                   command.argc == 2 && strcmp(remaining, "record y") == 0,
               "line comments");
    Test_Check(!Com_ParseCommand("record \"unterminated", &command, &remaining),
               "unterminated quote rejected");
    Test_Check(!Com_ParseCommand("a a a a a a a a a a a a a a a a a", &command, &remaining),
               "argument overflow");
    char token[COM_COMMAND_TEXT + 1];
    memset(token, 'a', sizeof(token) - 1);
    token[sizeof(token) - 1] = '\0';
    Test_Check(!Com_ParseCommand(token, &command, &remaining), "long token rejected");
    Com_CommandBuffer buffer = {0};
    Capture capture = {.buffer = &buffer};
    Test_Check(Com_CommandRegister(&buffer, "record", capture_command, &capture),
               "register command");
    Test_Check(!Com_CommandRegister(&buffer, "record", capture_command, &capture),
               "duplicate registration rejected");
    Test_Check(Com_CommandAppend(&buffer, "record first;record second"),
               "append multiple commands");
    Test_Check(Com_CommandExecute(&buffer, 1) == 1 && capture.calls == 1 &&
                   strcmp(capture.value, "first") == 0,
               "execution budget retains remainder");
    Test_Check(Com_CommandExecute(&buffer, 10) == 1 && capture.calls == 2 && !buffer.length,
               "drain remainder");
    Test_Check(Com_CommandAppend(&buffer, "record append") &&
                   Com_CommandExecute(&buffer, 10) == 2 && strcmp(capture.value, "nested") == 0,
               "callback safely appends");
    Test_Check(Com_CommandAppend(&buffer, "unknown;record \"bad") &&
                   Com_CommandExecute(&buffer, 10) == 2 && capture.calls == 4,
               "unknown and malformed commands do not call handlers");
    char large[COM_COMMAND_QUEUE];
    memset(large, 'x', sizeof(large) - 1);
    large[sizeof(large) - 1] = '\0';
    Test_Check(!Com_CommandAppend(&buffer, large) && !buffer.length,
               "queue overflow leaves queue intact");
    Test_Check(Com_CommandAppend(&buffer, "record pending") &&
                   Com_CommandExecute(&buffer, 0) == 0 && buffer.length > 0,
               "zero budget does not consume queue");
    return 0;
}
