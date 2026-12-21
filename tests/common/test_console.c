/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the in game console model (code/ui/n64c_console.h) over a real command buffer and variables. No window, no game. */
#include "ui/n64c_console.h"
#include "qcommon/com_matchspec.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

/* Only logging and platform I/O are stubbed; Com_Print is the real one. */
void Sys_Log(const char *message) { (void)message; }
void Sys_Free(void *memory) { free(memory); }
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    (void)path;
    (void)maximum;
    *size = 0;
    return NULL;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path;
    (void)buffer;
    (void)capacity;
    *size = 0;
    return false;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    (void)path;
    (void)buffer;
    (void)size;
    return false;
}

static Com_Context common;
static size_t executed_passes;
static char said[256];

static void execute(void *context) {
    Com_Context *c = context;
    ++executed_passes;
    Com_CommandExecute(&c->commands, SIZE_MAX);
}
static void say_command(void *context, const Com_Command *command) {
    Com_Context *c = context;
    snprintf(said, sizeof said, "%s", command->argc > 1 ? command->argv[1] : "");
    Com_Print(c, command->argc > 1 ? command->argv[1] : "(nothing)");
}
static void nop_command(void *context, const Com_Command *command) {
    (void)context;
    (void)command;
}
static void type(const char *text) { n64c_console_type(text); }
static void key(N64cConsoleKey k) { n64c_console_key(k); }
static void submit(const char *text) {
    type(text);
    key(N64C_CONSOLE_KEY_ENTER);
}
static bool has_output(const char *text) {
    for (size_t i = 0; i < n64c_console_output_count(); ++i)
        if (!strcmp(n64c_console_output_line(i), text)) return true;
    return false;
}
static const char *last_output(void) {
    size_t n = n64c_console_output_count();
    return n ? n64c_console_output_line(n - 1) : "";
}

static void closed_and_attach(void) {
    Com_Print(&common, "before the console");
    int selected, scale;
    Test_Check(!n64c_console_is_open() && !n64c_console_text(&selected, &scale), "nothing before attach");
    Test_Check(n64c_console_attach(&common, execute, &common), "attach");
    Test_Check(!n64c_console_attach(&common, execute, &common), "a second attach is refused");
    Test_Check(Com_CommandFind(&common.commands, "clear") && Com_CommandFind(&common.commands, "help") &&
                   Com_CommandFind(&common.commands, "cmdlist") && Com_CvarFind(&common.cvars, "con_scrollback"),
               "the console's commands and variable");
    Test_Check(has_output("before the console"), "lines printed before attach are kept");
    Test_Check(!n64c_console_is_open() && !n64c_console_text(&selected, &scale), "attached but closed draws nothing");
    type("ignored");
    key(N64C_CONSOLE_KEY_ENTER);
    Test_Check(!n64c_console_input()[0] && executed_passes == 0, "a closed console takes no text and no keys");
    n64c_console_toggle();
    Test_Check(n64c_console_is_open(), "toggle opens");
    n64c_console_toggle();
    Test_Check(!n64c_console_is_open(), "toggle closes");
    n64c_console_set_open(true);
    Test_Check(n64c_console_is_open(), "set_open opens");
}

static void editing(void) {
    type("echo hi");
    Test_Check(!strcmp(n64c_console_input(), "echo hi") && n64c_console_caret() == 7, "typed text");
    key(N64C_CONSOLE_KEY_LEFT);
    key(N64C_CONSOLE_KEY_LEFT);
    type("X");
    Test_Check(!strcmp(n64c_console_input(), "echo Xhi") && n64c_console_caret() == 6, "insert at the caret");
    key(N64C_CONSOLE_KEY_BACKSPACE);
    Test_Check(!strcmp(n64c_console_input(), "echo hi") && n64c_console_caret() == 5, "backspace");
    key(N64C_CONSOLE_KEY_DELETE);
    Test_Check(!strcmp(n64c_console_input(), "echo i") && n64c_console_caret() == 5, "delete");
    key(N64C_CONSOLE_KEY_HOME);
    key(N64C_CONSOLE_KEY_BACKSPACE);
    key(N64C_CONSOLE_KEY_LEFT);
    Test_Check(n64c_console_caret() == 0 && !strcmp(n64c_console_input(), "echo i"), "nothing before the start");
    key(N64C_CONSOLE_KEY_END);
    key(N64C_CONSOLE_KEY_RIGHT);
    key(N64C_CONSOLE_KEY_DELETE);
    Test_Check(n64c_console_caret() == 6 && !strcmp(n64c_console_input(), "echo i"), "nothing past the end");
    type("\t\x01\xc3\xa9\n");
    Test_Check(!strcmp(n64c_console_input(), "echo i"), "control characters and non ASCII text are dropped");
    key(N64C_CONSOLE_KEY_CLEAR_LINE);
    Test_Check(!n64c_console_input()[0] && n64c_console_caret() == 0, "clear line");
}

static void running(void) {
    Test_Check(Com_CommandRegister(&common.commands, "say", say_command, &common), "register say");
    executed_passes = 0;
    submit("say hello");
    Test_Check(executed_passes == 1 && !strcmp(said, "hello"), "the line ran through the host's execute");
    Test_Check(has_output("]say hello") && !strcmp(last_output(), "hello"), "the echo and the command's output");
    Test_Check(!n64c_console_input()[0] && n64c_console_history_count() == 1, "the line left the prompt for the history");
    key(N64C_CONSOLE_KEY_ENTER);
    Test_Check(executed_passes == 1 && n64c_console_history_count() == 1, "an empty line runs nothing and is not kept");
    submit("say hello");
    Test_Check(n64c_console_history_count() == 1, "a repeat of the last line is not kept twice");
    submit("say \"two words\"");
    Test_Check(!strcmp(said, "two words") && n64c_console_history_count() == 2, "quotes reach the command");
    submit("say a;say b");
    Test_Check(!strcmp(said, "b"), "a semicolon runs both");
    submit("nonsense now");
    Test_Check(!strcmp(last_output(), "Unknown command \"nonsense\""), "an unknown command is said");
    submit("con_scrollback");
    Test_Check(!strcmp(last_output(), "\"con_scrollback\" is \"4096\""), "a variable's name shows it");
    submit("con_scrollback 100");
    Test_Check(!strcmp(last_output(), "]con_scrollback 100") && !strcmp(Com_CvarFind(&common.cvars, "con_scrollback")->value, "100"),
               "a variable's name and value sets it without comment");
    submit("con_scrollback 4096");
    submit("con_scrollback 1 2");
    Test_Check(!strcmp(last_output(), "usage: con_scrollback [value]"), "too many values print the usage");
}

static void history(void) {
    n64c_console_set_open(false);
    n64c_console_set_open(true);
    type("half typed");
    key(N64C_CONSOLE_KEY_UP);
    Test_Check(!strcmp(n64c_console_input(), "con_scrollback 1 2"), "up shows the newest line");
    const size_t count = n64c_console_history_count();
    for (size_t i = 0; i < count + 3; ++i) key(N64C_CONSOLE_KEY_UP);
    Test_Check(!strcmp(n64c_console_input(), n64c_console_history_line(0)) && n64c_console_caret() == strlen(n64c_console_input()),
               "up stops at the oldest line, caret at its end");
    for (size_t i = 0; i < count + 3; ++i) key(N64C_CONSOLE_KEY_DOWN);
    Test_Check(!strcmp(n64c_console_input(), "half typed"), "down past the newest brings back the line being typed");
    key(N64C_CONSOLE_KEY_UP);
    type("!");
    key(N64C_CONSOLE_KEY_DOWN);
    Test_Check(!strcmp(n64c_console_input(), "con_scrollback 1 2!"), "typing on a history line makes it the line");
    key(N64C_CONSOLE_KEY_CLEAR_LINE);
    /* No history limit. */
    for (int i = 0; i < 1500; ++i) {
        char line[32];
        snprintf(line, sizeof line, "say \"line %d\"", i);
        submit(line);
    }
    Test_Check(n64c_console_history_count() >= 1500 && !strcmp(said, "line 1499"), "fifteen hundred lines are all kept");
    key(N64C_CONSOLE_KEY_UP);
    Test_Check(!strcmp(n64c_console_input(), "say \"line 1499\""), "and the newest is one up");
}

static void completion(void) {
    Test_Check(Com_CommandRegister(&common.commands, "map", nop_command, NULL) &&
                   Com_CommandRegisterHelp(&common.commands, "matchspec", "matchspec : print the seed", nop_command, NULL) &&
                   Com_CommandRegister(&common.commands, "mode", nop_command, NULL) &&
                   Com_CommandRegister(&common.commands, "players", nop_command, NULL) &&
                   Com_CvarRegister(&common.cvars, "r_fpsx", "1", COM_CVAR_NONE),
               "fixtures");
    key(N64C_CONSOLE_KEY_CLEAR_LINE);
    type("pl");
    key(N64C_CONSOLE_KEY_TAB);
    Test_Check(!strcmp(n64c_console_input(), "players ") && n64c_console_caret() == 8, "one match completes whole with a space");
    key(N64C_CONSOLE_KEY_CLEAR_LINE);
    type("ma");
    key(N64C_CONSOLE_KEY_TAB);
    Test_Check(!strcmp(n64c_console_input(), "ma") && has_output("map") &&
                   has_output("matchspec : print the seed"),
               "matches that share only what is typed are listed, with their help");
    type("t");
    key(N64C_CONSOLE_KEY_TAB);
    Test_Check(!strcmp(n64c_console_input(), "matchspec "), "mat completes matchspec");
    key(N64C_CONSOLE_KEY_CLEAR_LINE);
    type("m");
    key(N64C_CONSOLE_KEY_TAB);
    Test_Check(!strcmp(n64c_console_input(), "m") && has_output("mode"), "m lists map, matchspec and mode");
    key(N64C_CONSOLE_KEY_CLEAR_LINE);
    type("r_fp");
    key(N64C_CONSOLE_KEY_TAB);
    Test_Check(!strcmp(n64c_console_input(), "r_fpsx "), "variables complete too");
    key(N64C_CONSOLE_KEY_CLEAR_LINE);
    type("zzz");
    key(N64C_CONSOLE_KEY_TAB);
    Test_Check(!strcmp(n64c_console_input(), "zzz"), "no match leaves the line");
    type(" pl");
    key(N64C_CONSOLE_KEY_TAB);
    Test_Check(!strcmp(n64c_console_input(), "zzz pl"), "only the first word completes");
    key(N64C_CONSOLE_KEY_CLEAR_LINE);
    type("pl rest");
    for (int i = 0; i < 5; ++i) key(N64C_CONSOLE_KEY_LEFT);
    key(N64C_CONSOLE_KEY_TAB);
    Test_Check(!strcmp(n64c_console_input(), "players rest"), "completion inside the line keeps what follows");
    key(N64C_CONSOLE_KEY_CLEAR_LINE);
    submit("cmdlist ma");
    Test_Check(has_output("2 commands") && has_output("matchspec : print the seed"), "cmdlist lists with help");
    Test_Check(!strcmp(last_output(), "2 commands"), "cmdlist ends with the count");
    submit("help matchspec");
    Test_Check(!strcmp(last_output(), "matchspec : print the seed"), "help shows help for a command");
    submit("help r_fpsx");
    Test_Check(!strcmp(last_output(), "\"r_fpsx\" is \"1\""), "help shows a variable");
    submit("help nothing");
    Test_Check(!strcmp(last_output(), "Unknown command \"nothing\""), "help knows what it does not know");
    submit("help");
    Test_Check(!strcmp(last_output(), "usage: help <command>"), "bare help prints its usage");
}

static void scrolling(void) {
    submit("clear");
    Test_Check(n64c_console_output_count() == 0, "clear empties the output");
    n64c_console_set_view(5, 20);
    for (int i = 0; i < 100; ++i) {
        char line[32];
        snprintf(line, sizeof line, "output %03d", i);
        Com_Print(&common, line);
    }
    int selected = 0, scale = 0;
    const char *text = n64c_console_text(&selected, &scale);
    Test_Check(text && selected == 5 && scale == 2 && strstr(text, "OUTPUT 099") && strstr(text, "OUTPUT 095") &&
                   !strstr(text, "OUTPUT 094") && !strncmp(text, "OUTPUT 095\n", 11),
               "the newest five rows, in capitals, with no heading");
    Test_Check(strstr(text, "\n]_") != NULL, "the prompt and caret");
    key(N64C_CONSOLE_KEY_PAGE_UP);
    Test_Check(n64c_console_scroll() == 4, "a page back is rows minus one");
    text = n64c_console_text(&selected, &scale);
    Test_Check(strstr(text, "OUTPUT 095") && strstr(text, "OUTPUT 091") && !strstr(text, "OUTPUT 099"),
               "the view moved back");
    Com_Print(&common, "output new");
    Test_Check(n64c_console_scroll() == 5, "new output keeps the view where it was");
    text = n64c_console_text(&selected, &scale);
    Test_Check(strstr(text, "OUTPUT 095") && !strstr(text, "OUTPUT NEW"), "and does not pull it down");
    for (int i = 0; i < 100; ++i) key(N64C_CONSOLE_KEY_PAGE_UP);
    Test_Check(n64c_console_scroll() == n64c_console_output_count() - 5, "the oldest row is the end");
    text = n64c_console_text(&selected, &scale);
    Test_Check(strstr(text, "OUTPUT 000"), "the oldest line shows at the end of the scroll");
    for (int i = 0; i < 100; ++i) key(N64C_CONSOLE_KEY_PAGE_DOWN);
    Test_Check(n64c_console_scroll() == 0, "page down returns to the newest");
    key(N64C_CONSOLE_KEY_PAGE_UP);
    submit("say x");
    Test_Check(n64c_console_scroll() == 0, "running a line goes back to the newest");

    /* Wrapping at the columns. */
    n64c_console_set_view(6, 10);
    Com_Print(&common, "abcdefghijklmnopqrstuvwxy");
    text = n64c_console_text(&selected, &scale);
    Test_Check(strstr(text, "ABCDEFGHIJ\nKLMNOPQRST\nUVWXY\n") != NULL, "a long line wraps at the columns");
    n64c_console_set_view(18, 56);
}

static void limits(void) {
    submit("clear");
    Test_Check(Com_CvarSet(&common.cvars, "con_scrollback", "50"), "limit the scrollback to 50");
    for (int i = 0; i < 400; ++i) {
        char line[32];
        snprintf(line, sizeof line, "kept %d", i);
        Com_Print(&common, line);
    }
    Test_Check(n64c_console_output_count() == 50 && !strcmp(last_output(), "kept 399") &&
                   !strcmp(n64c_console_output_line(0), "kept 350"),
               "the scrollback keeps the newest lines the variable names");
    Test_Check(Com_CvarSet(&common.cvars, "con_scrollback", "0"), "no scrollback limit");
    for (int i = 0; i < 6000; ++i) Com_Print(&common, "more");
    Test_Check(n64c_console_output_count() >= 6000, "zero keeps everything");
    Test_Check(Com_CvarSet(&common.cvars, "con_scrollback", "4096"), "restore");

    /* A command line far past the old 8 KiB queue, and an argument past the old 255 bytes. */
    const size_t size = 40000;
    char *line = malloc(size + 8);
    Test_Check(line != NULL, "fixture memory");
    memcpy(line, "say ", 4);
    memset(line + 4, 'q', size);
    line[4 + size] = '\0';
    submit("clear");
    type(line);
    Test_Check(strlen(n64c_console_input()) == size + 4, "a forty thousand byte line is typed whole");
    key(N64C_CONSOLE_KEY_ENTER);
    Test_Check(strlen(last_output()) == size, "the command took the whole argument and printed it whole");
    free(line);
}

static void detaching(void) {
    n64c_console_detach();
    Test_Check(!n64c_console_is_open() && !Com_CommandFind(&common.commands, "clear") &&
                   !Com_CommandFind(&common.commands, "help") && !common.print_sink && !common.commands.unknown &&
                   n64c_console_output_count() == 0 && n64c_console_history_count() == 0,
               "detach takes everything back");
    Com_Print(&common, "after detach");
    n64c_console_type("x");
    int selected, scale;
    Test_Check(!n64c_console_text(&selected, &scale) && n64c_console_output_count() == 0, "a detached console takes nothing");
    Test_Check(n64c_console_attach(&common, NULL, NULL), "attach again");
    n64c_console_set_open(true);
    submit("say once");
    Test_Check(common.commands.length > 0, "with no host execute the line waits in the queue for the host's own pass");
    Com_CommandExecute(&common.commands, SIZE_MAX);
    Test_Check(!strcmp(said, "once"), "and runs then");
    n64c_console_detach();
}

int main(void) {
    closed_and_attach();
    editing();
    running();
    history();
    completion();
    scrolling();
    limits();
    detaching();
    Com_CommandBufferFree(&common.commands);
    return 0;
}
