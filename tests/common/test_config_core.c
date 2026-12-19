/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_public.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

static char archive[COM_COMMAND_QUEUE * 4];
static size_t archive_size;
static bool refuse_write;
void Sys_Log(const char *message) { (void)message; }
void Sys_Free(void *memory) { free(memory); }
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path; (void)buffer; (void)capacity; *size = 0; return false;
}
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    const char *body = NULL;
    if (strstr(path, "/outer.cfg"))
        body = "seta order outer;exec inner.cfg;seta after inner-return";
    else if (strstr(path, "/inner.cfg"))
        body = "seta order inner";
    else if (strstr(path, "/saved.cfg"))
        body = archive;
    else if (!strcmp(path, "fixture/" COM_CONFIG))
        body = "seta startup native-preference";
    else if (!strcmp(path, "fixture/autoexec.cfg"))
        body = "seta startupAuto after-default";
    *size = body ? strlen(body) : 0;
    if (!body || *size > maximum) return NULL;
    char *copy = malloc(*size);
    Test_Check(copy != NULL, "allocate file seam");
    memcpy(copy, body, *size);
    return copy;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    Test_Check(strstr(path, "/saved.cfg") != NULL, "real config resolves destination");
    if (refuse_write) return false;
    Test_Check(size < sizeof archive, "archive seam capacity");
    memcpy(archive, buffer, size); archive[size] = 0; archive_size = size;
    return true;
}
static bool validate(void *context, const char *value) {
    return strcmp(value, context) == 0;
}
static void check_roundtrip(const char *value) {
    Com_Cvars vars = {0};
    Test_Check(Com_CvarRegister(&vars, "test.option-1/path", value, COM_CVAR_ARCHIVE),
               "command-token-safe punctuation accepted");
    char text[COM_NAME + COM_VALUE * 2 + 16];
    size_t size = Com_CvarWriteArchive(&vars, text, sizeof text);
    Test_Check(size != 0, "archive escaped value");
    Com_Command parsed; const char *rest;
    Test_Check(Com_ParseCommand(text, &parsed, &rest) && parsed.argc == 3 && !*rest &&
               !strcmp(parsed.argv[1], "test.option-1/path") && !strcmp(parsed.argv[2], value),
               "production archive/parser exact roundtrip");
    Com_CommandRelease(&parsed);
    char exact[sizeof text];
    Test_Check(Com_CvarWriteArchive(&vars, exact, size + 1) == size && !strcmp(exact, text),
               "exact archive capacity accepted");
    Test_Check(!Com_CvarWriteArchive(&vars, exact, size) && !exact[0],
               "one byte short archive refuses");
}
int main(void) {
    const char *values[] = {"", "quote\"", "slash\\", "line\nnext", "line\rnext",
                            "\\\"\n\r; // literal \\n"};
    for (size_t i = 0; i < sizeof values / sizeof *values; ++i) check_roundtrip(values[i]);
    char bound[COM_VALUE];
    memset(bound, '\\', sizeof bound - 1); bound[sizeof bound - 1] = 0;
    check_roundtrip(bound);
    Com_Cvars vars = {0};
    Com_Cvar *var = Com_CvarRegister(&vars, "option", "yes", COM_CVAR_ARCHIVE);
    Test_Check(var && !Com_CvarSetValidator(&vars, "option", validate, "no") && !var->validate,
               "invalid current value refuses validator atomically");
    Test_Check(Com_CvarSetValidator(&vars, "option", validate, "yes") &&
               !Com_CvarSet(&vars, "option", "no") && !strcmp(var->value, "yes"),
               "validator rejects change preserving previous value");
    Test_Check(Com_CvarSet(&vars, "option", "yes") &&
               !Com_CvarSetValidator(&vars, "option", validate, "yes") &&
               !Com_CvarSetValidator(&vars, "missing", validate, "yes") &&
               !Com_CvarSetValidator(&vars, "option", NULL, NULL), "validator contract");
    const char *bad[] = {"", "//comment", "a b", "a\tb", "a\nb", "a\rb", "a;b", "a\"b", "a\\b", "a\177b"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(!Com_CvarRegister(&vars, bad[i], "x", 0), "unsafe command name refused");
    char oversized[COM_VALUE + 1]; memset(oversized, 'x', COM_VALUE); oversized[COM_VALUE] = 0;
    Test_Check(!Com_CvarSet(&vars, "option", oversized) && !strcmp(var->value, "yes"),
               "bounded value refusal preserves old value");
    Com_CommandBuffer queue = {0};
    Test_Check(Com_CommandAppend(&queue, "echo pending"), "seed pending queue");
    char before[64];
    snprintf(before, sizeof before, "%s", queue.text);
    Test_Check(!Com_CommandPrepend(&queue, NULL) && !strcmp(queue.text, before) && queue.length == strlen(before),
               "null prepend preserves queue");
    /* The queue has no size limit: a prepend bigger than the old 8 KiB bound queues ahead of the pending command. */
    char *full = malloc((size_t)COM_COMMAND_QUEUE * 2);
    Test_Check(full != NULL, "fixture memory");
    memset(full, 'x', (size_t)COM_COMMAND_QUEUE * 2 - 1);
    full[(size_t)COM_COMMAND_QUEUE * 2 - 1] = 0;
    Test_Check(Com_CommandPrepend(&queue, full) && queue.length == (size_t)COM_COMMAND_QUEUE * 2 + strlen(before) &&
                   !strcmp(queue.text + (size_t)COM_COMMAND_QUEUE * 2, before),
               "a prepend past the old bound queues whole ahead of the pending text");
    free(full);
    Com_CommandBufferFree(&queue);
    Com_Context common;
    Test_Check(Com_InitWithDefaults(&common, "fixture", "fixture",
                                  "seta startup standalone;seta embedded 1", false),
               "initialize from embedded program defaults");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "embedded")->value, "1") &&
               !strcmp(Com_CvarFind(&common.cvars, "startup")->value, "native-preference") &&
               !strcmp(Com_CvarFind(&common.cvars, "startupAuto")->value, "after-default"),
               "embedded defaults load before archived preferences and autoexec");
    Com_Shutdown(&common);
    Test_Check(Com_Init(&common, "fixture", "fixture"), "initialize production commands");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(Com_CommandAppend(&common.commands, "exec outer.cfg;seta order following;writeconfig saved.cfg"),
               "queue nested exec and following write");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "order")->value, "following") &&
               !strcmp(Com_CvarFind(&common.cvars, "after")->value, "inner-return"),
               "nested bodies precede caller continuation");
    Test_Check(strstr(archive, "seta order \"following\"") && archive_size == strlen(archive),
               "writeconfig observes nested execution ordering");
    Test_Check(Com_CvarRegister(&common.cvars, "escaped", values[5], COM_CVAR_ARCHIVE) &&
               Com_WriteConfig(&common, "saved.cfg"), "real config writer escapes values");
    Com_Context readback; Test_Check(Com_Init(&readback, "fixture", "fixture"), "second context");
    Com_CommandExecute(&readback.commands, COM_COMMAND_QUEUE);
    Test_Check(Com_CommandAppend(&readback.commands, "exec saved.cfg"), "read archive through exec");
    Com_CommandExecute(&readback.commands, COM_COMMAND_QUEUE);
    Test_Check(!strcmp(Com_CvarFind(&readback.cvars, "escaped")->value, values[5]),
               "actual command/cvar/archive roundtrip");
    refuse_write = true;
    Test_Check(!Com_WriteConfig(&common, "saved.cfg"), "write refusal propagated");
    Test_Check(Com_CommandAppend(&common.commands, "writeconfig saved.cfg"), "queue refused write");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(!strcmp(common.console[(common.console_line - 1) % COM_CONSOLE_LINES],
                       "writeconfig: expected a writable config name"), "command reports refusal");
    Com_Shutdown(&common); Com_Shutdown(&readback);
    return 0;
}
