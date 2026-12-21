/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_public.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

/* Compile the production entry into this unit so dispatch uses its real body.
 * Only the window-thread identity and event delivery are replaced. */
#define main quit_test_game_entry
#define SDL_IsMainThread quit_test_is_main_thread
#define SDL_PushEvent quit_test_push_event
#include "../../code/sys/n64/game_entry.c"
#include "../console_host_stubs.h"
#undef SDL_PushEvent
#undef SDL_IsMainThread
#undef main

static bool window_thread = true, accept_event = true;
static size_t quit_events;
bool SDLCALL quit_test_is_main_thread(void) { return window_thread; }
bool SDLCALL quit_test_push_event(SDL_Event *event) {
    Test_Check(event->type == SDL_EVENT_QUIT, "dispatch uses the runtime quit event");
    ++quit_events;
    return accept_event;
}
const InstGame inst_game = {.package = "test"};
/* The Shimmy adapters game_entry.c calls: no install here, so the crash capture stays off. */
bool shimmy_uninstall_parse_args(int argc, char **argv, ShimmyUninstallArgs *args, char *err, size_t err_cap) {
    (void)argc;
    (void)argv;
    (void)err;
    (void)err_cap;
    *args = (ShimmyUninstallArgs){0};
    return true;
}
int shimmy_uninstall_main(const ShimmyGameDescriptor *desc, int argc, char **argv) {
    (void)desc;
    (void)argc;
    (void)argv;
    return -1;
}
const ShimmyGameDescriptor *inst_shimmy_game(void) {
    static const ShimmyGameDescriptor game = {.id = "test", .title = "Test"};
    return &game;
}
bool inst_shimmy_paths(const char *option, ShimmyPaths *paths, char *err, size_t err_size) {
    (void)option;
    (void)paths;
    snprintf(err, err_size, "no install in this test");
    return false;
}
int inst_shimmy_user_dir(const char *option, char *out, size_t capacity, char *err, size_t err_size) {
    (void)option;
    (void)err;
    (void)err_size;
    return snprintf(out, capacity, "user") >= (int)capacity ? -1 : 0;
}
int inst_user_prepare(const char *user) {
    (void)user;
    return 0;
}
int n64c_game_main(int argc, char **argv) {
    (void)argc;
    (void)argv;
    return 0;
}
/* The program runs in this process, as on Linux (os_posix_proc.c). */
int n64c_host_process_start(int argc, char **argv) {
    (void)argc;
    (void)argv;
    return -1;
}
void n64c_control_scheme_set(int scheme) { (void)scheme; }

/* Real commands, cvars and filesystem; only platform I/O and logging are mocked. */
static Com_Context common;
static char saved[COM_COMMAND_QUEUE], diagnostic[COM_COMMAND_TEXT];
static const char *startup;
static bool fail_write;
static size_t writes;

void Sys_Log(const char *message) {
    if (strstr(message, "Writing ") || strstr(message, "Couldn't write"))
        snprintf(diagnostic, sizeof(diagnostic), "%s", message);
}
void Sys_Free(void *memory) {
    free(memory);
}
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    const char *text = !strcmp(path, "user/autoexec.cfg") ? startup
                       : !strcmp(path, "user/" COM_CONFIG) ? saved
                                                          : NULL;
    *size = text ? strlen(text) : 0;
    if (!*size)
        return NULL;
    Test_Check(*size <= maximum, "exec read is bounded");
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
    Test_Check(common.running && !strcmp(common.files.root, "user"),
               "persistence precedes stopping the common context and filesystem teardown");
    Test_Check(!strcmp(path, "user/" COM_CONFIG) || !strcmp(path, "user/manual.cfg"),
               "settings use the existing user config store");
    ++writes;
    if (fail_write)
        return false;
    Test_Check(size && size < sizeof(saved), "nonempty reloadable archive");
    memcpy(saved, buffer, size);
    saved[size] = '\0';
    return true;
}
static void execute(const char *text) {
    Test_Check(Com_CommandAppend(&common.commands, text), "queue command");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(!common.commands.length, "command buffer drained");
}
static void init(void) {
    Test_Check(Com_Init(&common, "user", "user"), "common init");
    Com_CommandExecute(&common.commands, COM_COMMAND_QUEUE);
    Test_Check(!common.commands.length, "startup configs drained");
}
int main(void) {
    init();
    Test_Check(Com_CvarRegister(&common.cvars, "transient", "temporary", COM_CVAR_NONE),
               "register transient cvar");
    execute("seta exit_probe \"saved value\";seta quoted \"a\\\"b\\\\c;d\";writeconfig manual.cfg");
    Test_Check(writes == 1 && common.running && strstr(saved, "seta exit_probe \"saved value\""),
               "writeconfig shares the archive writer without quitting");
    Test_Check(Com_CvarRegister(&common.cvars, "multiline", "first\nsecond\rthird", COM_CVAR_ARCHIVE),
               "register a parser-representable multiline value");
    execute("quit;seta exit_probe changed_after_quit");
    Test_Check(!common.running && common.quit_saved && writes == 2 &&
                   strstr(saved, "seta exit_probe \"saved value\"") && !strstr(saved, "transient") &&
                   !strstr(saved, "changed_after_quit"),
               "quit persists archived values and stops later commands");
    Test_Check(Com_Quit(&common) && writes == 2, "quit is idempotent");
    Com_Shutdown(&common);
    Test_Check(!common.files.root[0] && writes == 2, "teardown follows one quit save");

    init();
    const Com_Cvar *probe = Com_CvarFind(&common.cvars, "exit_probe");
    const Com_Cvar *quoted = Com_CvarFind(&common.cvars, "quoted");
    Test_Check(probe && !strcmp(probe->value, "saved value") && quoted &&
                   !strcmp(quoted->value, "a\"b\\c;d") && !Com_CvarFind(&common.cvars, "transient"),
               "startup exec restores spaces, quotes, backslashes and semicolons without transients");
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "multiline")->value, "first\nsecond\rthird"),
               "quoted multiline archive round-trips without needless value restrictions");
    execute("seta exit_probe edited;exec " COM_CONFIG);
    Test_Check(!strcmp(Com_CvarFind(&common.cvars, "exit_probe")->value, "saved value"),
               "explicit exec restores the saved value");
    fail_write = true;
    execute("quit");
    Test_Check(!common.running && !common.quit_saved && writes == 3 &&
                   strstr(diagnostic, "Couldn't write " COM_CONFIG),
               "failed persistence is observable and never reports a successful quit save");
    Test_Check(!Com_Quit(&common) && writes == 3, "failed quit remains failed without duplicate I/O");
    Com_Shutdown(&common);

    fail_write = false;
    startup = "seta startup_probe startup;quit;seta startup_probe unreachable";
    init();
    Test_Check(!common.running && common.quit_saved && writes == 4 &&
                   strstr(saved, "seta startup_probe \"startup\"") && !strstr(saved, "unreachable"),
               "autoexec quit saves and prevents later startup commands");
    Com_Shutdown(&common);

    startup = NULL;
    init();
    char value[COM_VALUE];
    memset(value, '"', sizeof(value) - 1);
    value[sizeof(value) - 1] = '\0';
    while (common.cvars.count < COM_CVARS) {
        char name[COM_NAME];
        snprintf(name, sizeof(name), "long_archive_%zu", common.cvars.count);
        Test_Check(Com_CvarRegister(&common.cvars, name, value, COM_CVAR_ARCHIVE), "fill archive");
    }
    Test_Check(!Com_Quit(&common) && writes == 4 && strstr(diagnostic, "Couldn't write"),
               "an archive larger than exec capacity refuses before truncating the saved file");
    Com_Shutdown(&common);
    saved[0] = '\0';
    init();
    SDL_Event event = {.type = SDL_EVENT_KEY_UP};
    Test_Check(Com_CommandAppend(&common.commands, "seta dispatch_probe window;quit;seta ignored later"),
               "queue window commands");
    window_thread = false;
    Test_Check(dispatch_commands(&common, &event) && common.running && common.commands.length &&
                   quit_events == 0, "producer thread cannot execute common commands");
    window_thread = true;
    Test_Check(dispatch_commands(&common, &event) && !common.running && common.quit_saved &&
                   !common.commands.length && quit_events == 1 &&
                   strstr(saved, "seta dispatch_probe \"window\"") && !strstr(saved, "ignored"),
               "window thread saves commands and delivers runtime quit once");
    Test_Check(dispatch_commands(&common, &event) && quit_events == 1,
               "stopped context cannot dispatch another quit");
    Com_Shutdown(&common);

    init();
    accept_event = false;
    Test_Check(Com_CommandAppend(&common.commands, "quit"), "queue refused runtime quit");
    Test_Check(dispatch_commands(&common, &event) && !common.running && !common.quit_saved &&
                   quit_events == 2 && !Com_Quit(&common),
               "runtime event refusal cannot be reported as successful quit");
    Com_Shutdown(&common);
    puts("quit: command, persistence, reload, escaping, ordering and failure cases passed");
    return 0;
}
