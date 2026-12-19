/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "n64c_console.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { DEFAULT_ROWS = 18, DEFAULT_COLUMNS = 56, DEFAULT_SCROLLBACK = 4096, TEXT_SCALE = 2 };

/* A growing list of owned strings. `first` is the oldest kept entry, so dropping the oldest costs nothing until a compaction. */
typedef struct {
    char **items;
    size_t first, count, capacity; /* items[first .. first + count) */
} Lines;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
typedef struct {
    Com_Context *common;
    void (*execute)(void *context);
    void *execute_context;
    bool attached, open;
    char *input;
    size_t input_length, input_capacity, caret;
    Lines output, history;
    size_t history_position; /* history.count while the line being typed is showing */
    char *draft;             /* the line being typed, kept while the history shows */
    size_t scroll;
    int rows, columns;
    char *render;
    size_t render_capacity;
} Console;
static Console con = {.rows = DEFAULT_ROWS, .columns = DEFAULT_COLUMNS};

static char *copy_text(const char *text, size_t length)
{
    char *copy = malloc(length + 1);
    if (copy) {
        memcpy(copy, text, length);
        copy[length] = '\0';
    }
    return copy;
}
static bool lines_push(Lines *lines, const char *text, size_t length)
{
    if (lines->first + lines->count == lines->capacity) {
        if (lines->first > 0 && lines->first >= lines->count) { /* compact the dropped front */
            memmove(lines->items, lines->items + lines->first, lines->count * sizeof *lines->items);
            lines->first = 0;
        } else {
            size_t capacity = lines->capacity ? lines->capacity * 2 : 64;
            char **grown = realloc(lines->items, capacity * sizeof *grown);
            if (!grown) return false;
            lines->items = grown;
            lines->capacity = capacity;
        }
    }
    char *copy = copy_text(text, length);
    if (!copy) return false;
    lines->items[lines->first + lines->count++] = copy;
    return true;
}
static const char *lines_at(const Lines *lines, size_t index)
{
    return index < lines->count ? lines->items[lines->first + index] : NULL;
}
static void lines_drop_oldest(Lines *lines, size_t drop)
{
    if (drop > lines->count) drop = lines->count;
    for (size_t i = 0; i < drop; ++i) free(lines->items[lines->first + i]);
    lines->first += drop;
    lines->count -= drop;
    if (!lines->count) lines->first = 0;
}
static void lines_free(Lines *lines)
{
    lines_drop_oldest(lines, lines->count);
    free(lines->items);
    *lines = (Lines){0};
}

/* ---- the output */

static size_t rows_of(size_t length)
{
    const size_t columns = (size_t)(con.columns > 1 ? con.columns : 1);
    return length ? (length + columns - 1) / columns : 1;
}
static size_t total_rows(void)
{
    size_t total = 0;
    for (size_t i = 0; i < con.output.count; ++i) total += rows_of(strlen(lines_at(&con.output, i)));
    return total;
}
static size_t scrollback_limit(void)
{
    const Com_Cvar *var = con.common ? Com_CvarFind(&con.common->cvars, "con_scrollback") : NULL;
    if (!var) return DEFAULT_SCROLLBACK;
    const float limit = Com_CvarNumber(&con.common->cvars, "con_scrollback");
    return limit > 0.0f ? (size_t)limit : 0;
}
/* One output line, locked. Tabs and control characters print as spaces. */
static void output_line(const char *text, size_t length)
{
    char *clean = copy_text(text, length);
    if (!clean) return;
    for (size_t i = 0; i < length; ++i)
        if ((unsigned char)clean[i] < ' ' || clean[i] == 0x7f) clean[i] = ' ';
    if (lines_push(&con.output, clean, length) && con.scroll) con.scroll += rows_of(length); /* the view stays put */
    free(clean);
    const size_t limit = scrollback_limit();
    if (limit && con.output.count > limit) lines_drop_oldest(&con.output, con.output.count - limit);
}
static void output_text(const char *text)
{
    const char *p = text;
    do {
        const char *end = strchr(p, '\n');
        const size_t length = end ? (size_t)(end - p) : strlen(p);
        output_line(p, length);
        p = end ? end + 1 : p + length;
    } while (*p);
}
void n64c_console_print(const char *text)
{
    if (!text) return;
    pthread_mutex_lock(&lock);
    output_text(text);
    pthread_mutex_unlock(&lock);
}
static void print_sink(void *context, const char *message)
{
    (void)context;
    n64c_console_print(message);
}

/* ---- the command line */

static bool input_reserve(size_t extra)
{
    if (con.input_length + extra + 1 <= con.input_capacity) return true;
    size_t capacity = con.input_capacity ? con.input_capacity : 128;
    while (capacity < con.input_length + extra + 1) capacity *= 2;
    char *grown = realloc(con.input, capacity);
    if (!grown) return false;
    con.input = grown;
    con.input_capacity = capacity;
    return true;
}
static void input_set(const char *text)
{
    const size_t length = strlen(text);
    if (!input_reserve(length)) return;
    memcpy(con.input, text, length + 1);
    con.input_length = con.caret = length;
}
static void input_insert(char c)
{
    if (!input_reserve(1)) return;
    memmove(con.input + con.caret + 1, con.input + con.caret, con.input_length - con.caret + 1);
    con.input[con.caret++] = c;
    ++con.input_length;
}
static void input_erase(size_t at)
{
    memmove(con.input + at, con.input + at + 1, con.input_length - at);
    --con.input_length;
}

/* ---- completion */

static int by_name(const void *a, const void *b) { return strcmp(*(const char *const *)a, *(const char *const *)b); }

/* The names of the commands and variables that start with prefix, in order and without repeats, into a new array. */
static const char **gather(const char *prefix, size_t *count)
{
    const size_t length = strlen(prefix);
    const Com_CommandBuffer *commands = &con.common->commands;
    const Com_Cvars *vars = &con.common->cvars;
    const char **names = malloc((commands->count + vars->count + 1) * sizeof *names);
    size_t n = 0;
    if (!names) return NULL;
    for (size_t i = 0; i < commands->count; ++i)
        if (!strncmp(commands->entries[i].name, prefix, length)) names[n++] = commands->entries[i].name;
    for (size_t i = 0; i < vars->count; ++i)
        if (!strncmp(vars->entries[i].name, prefix, length)) names[n++] = vars->entries[i].name;
    qsort(names, n, sizeof *names, by_name);
    size_t unique = 0;
    for (size_t i = 0; i < n; ++i)
        if (!unique || strcmp(names[unique - 1], names[i])) names[unique++] = names[i];
    *count = unique;
    return names;
}
static void output_candidate(const char *name)
{
    const Com_CommandEntry *entry = Com_CommandFind(&con.common->commands, name);
    const Com_Cvar *var = entry ? NULL : Com_CvarFind(&con.common->cvars, name);
    const char *help = entry ? entry->help : "";
    size_t size = strlen(name) + strlen(help) + (var ? strlen(var->value) : 0) + 16;
    char *line = malloc(size);
    if (!line) return;
    if (entry) snprintf(line, size, "  %s%s%s", name, *help ? "  " : "", help);
    else snprintf(line, size, "  %s = \"%s\"", name, var ? var->value : "");
    output_line(line, strlen(line));
    free(line);
}
/* Tab: the first word, when the caret is in it. One match completes whole with a space, several complete to what they
 * share, and when that is no more than typed they are listed with their help. */
static void complete(void)
{
    if (!con.common) return;
    size_t start = 0;
    while (start < con.caret && con.input[start] == ' ') ++start;
    for (size_t i = start; i < con.caret; ++i)
        if (con.input[i] == ' ' || con.input[i] == ';') return; /* only the first word completes */
    char *prefix = copy_text(con.input + start, con.caret - start);
    size_t count = 0;
    const char **names = prefix ? gather(prefix, &count) : NULL;
    if (names && count) {
        size_t shared = strlen(names[0]);
        for (size_t i = 1; i < count; ++i) {
            size_t n = 0;
            while (n < shared && names[i][n] == names[0][n]) ++n;
            shared = n;
        }
        const size_t typed = con.caret - start;
        if (count == 1 || shared > typed) {
            char *rest = copy_text(con.input + con.caret, con.input_length - con.caret);
            char *head = copy_text(con.input, start);
            if (rest && head) {
                const size_t keep = count == 1 ? strlen(names[0]) : shared;
                const bool space = count == 1 && (!*rest || *rest != ' ');
                size_t size = start + keep + (space ? 1 : 0) + strlen(rest) + 1;
                char *line = malloc(size);
                if (line) {
                    snprintf(line, size, "%s%.*s%s%s", head, (int)keep, names[0], space ? " " : "", rest);
                    input_set(line);
                    con.caret = start + keep + (space ? 1 : 0);
                    free(line);
                }
            }
            free(rest);
            free(head);
        } else {
            for (size_t i = 0; i < count; ++i) output_candidate(names[i]);
        }
    }
    free(names);
    free(prefix);
}

/* ---- keys */

static void history_show(size_t position)
{
    if (con.history_position == con.history.count) { /* leaving the line being typed */
        free(con.draft);
        con.draft = copy_text(con.input ? con.input : "", con.input_length);
    }
    con.history_position = position;
    input_set(position < con.history.count ? lines_at(&con.history, position) : con.draft ? con.draft : "");
}
static void page(bool back)
{
    const size_t total = total_rows();
    const size_t rows = (size_t)(con.rows > 1 ? con.rows : 1);
    const size_t step = rows > 1 ? rows - 1 : 1;
    const size_t max_scroll = total > rows ? total - rows : 0;
    if (back) con.scroll = con.scroll + step > max_scroll ? max_scroll : con.scroll + step;
    else con.scroll = con.scroll > step ? con.scroll - step : 0;
}

void n64c_console_key(N64cConsoleKey key)
{
    char *line = NULL;
    pthread_mutex_lock(&lock);
    if (!con.attached || !con.open) {
        pthread_mutex_unlock(&lock);
        return;
    }
    switch (key) {
    case N64C_CONSOLE_KEY_BACKSPACE:
        if (con.caret > 0) input_erase(--con.caret);
        break;
    case N64C_CONSOLE_KEY_DELETE:
        if (con.caret < con.input_length) input_erase(con.caret);
        break;
    case N64C_CONSOLE_KEY_LEFT:
        if (con.caret > 0) --con.caret;
        break;
    case N64C_CONSOLE_KEY_RIGHT:
        if (con.caret < con.input_length) ++con.caret;
        break;
    case N64C_CONSOLE_KEY_HOME: con.caret = 0; break;
    case N64C_CONSOLE_KEY_END: con.caret = con.input_length; break;
    case N64C_CONSOLE_KEY_UP:
        if (con.history_position > 0) history_show(con.history_position - 1);
        break;
    case N64C_CONSOLE_KEY_DOWN:
        if (con.history_position < con.history.count) history_show(con.history_position + 1);
        break;
    case N64C_CONSOLE_KEY_PAGE_UP: page(true); break;
    case N64C_CONSOLE_KEY_PAGE_DOWN: page(false); break;
    case N64C_CONSOLE_KEY_TAB: complete(); break;
    case N64C_CONSOLE_KEY_CLEAR_LINE:
        con.input_length = con.caret = 0;
        if (con.input) con.input[0] = '\0';
        break;
    case N64C_CONSOLE_KEY_ENTER:
        line = copy_text(con.input ? con.input : "", con.input_length);
        con.input_length = con.caret = 0;
        if (con.input) con.input[0] = '\0';
        free(con.draft);
        con.draft = NULL;
        con.scroll = 0;
        if (line && *line) {
            const char *last = lines_at(&con.history, con.history.count - (con.history.count ? 1 : 0));
            if (!con.history.count || strcmp(last, line)) (void)lines_push(&con.history, line, strlen(line));
            size_t size = strlen(line) + 3;
            char *echo = malloc(size);
            if (echo) {
                snprintf(echo, size, "> %s", line);
                output_line(echo, strlen(echo));
                free(echo);
            }
        }
        con.history_position = con.history.count;
        break;
    }
    Com_Context *common = con.common;
    void (*execute)(void *) = con.execute;
    void *execute_context = con.execute_context;
    pthread_mutex_unlock(&lock);
    if (line) {
        /* The lock is off: the commands print, and their lines come back through the print sink. */
        if (*line && common) {
            if (!Com_CommandAppend(&common->commands, line)) n64c_console_print("the command line could not be queued");
            else if (execute) execute(execute_context);
        }
        free(line);
    }
}

void n64c_console_type(const char *text)
{
    if (!text) return;
    pthread_mutex_lock(&lock);
    if (con.attached && con.open) {
        for (const unsigned char *p = (const unsigned char *)text; *p; ++p)
            if (*p >= ' ' && *p < 0x7f) input_insert((char)*p);
        if (con.history_position != con.history.count) { /* typing on a history line makes it the line being typed */
            con.history_position = con.history.count;
            free(con.draft);
            con.draft = NULL;
        }
    }
    pthread_mutex_unlock(&lock);
}

bool n64c_console_is_open(void)
{
    pthread_mutex_lock(&lock);
    const bool open = con.attached && con.open;
    pthread_mutex_unlock(&lock);
    return open;
}
void n64c_console_set_open(bool open)
{
    pthread_mutex_lock(&lock);
    if (con.attached) {
        con.open = open;
        if (open) con.scroll = 0;
    }
    pthread_mutex_unlock(&lock);
}
void n64c_console_toggle(void)
{
    pthread_mutex_lock(&lock);
    if (con.attached) {
        con.open = !con.open;
        if (con.open) con.scroll = 0;
    }
    pthread_mutex_unlock(&lock);
}
void n64c_console_set_view(int rows, int columns)
{
    pthread_mutex_lock(&lock);
    if (rows > 0) con.rows = rows;
    if (columns > 8) con.columns = columns;
    pthread_mutex_unlock(&lock);
}

/* ---- the overlay text */

static bool render_reserve(size_t size)
{
    if (size <= con.render_capacity) return true;
    char *grown = realloc(con.render, size);
    if (!grown) return false;
    con.render = grown;
    con.render_capacity = size;
    return true;
}
const char *n64c_console_text(int *selected_line, int *scale)
{
    pthread_mutex_lock(&lock);
    if (!con.attached || !con.open) {
        pthread_mutex_unlock(&lock);
        return NULL;
    }
    const size_t rows = (size_t)con.rows, columns = (size_t)con.columns;
    const size_t total = total_rows();
    const size_t max_scroll = total > rows ? total - rows : 0;
    if (con.scroll > max_scroll) con.scroll = max_scroll;
    const size_t window_end = total - con.scroll;
    const size_t window_start = window_end > rows ? window_end - rows : 0;
    /* heading, a blank row, the rows, the prompt (its text is cut to the columns around the caret) */
    if (!render_reserve(64 + (rows + 1) * (columns + 2) + con.input_length + 8)) {
        pthread_mutex_unlock(&lock);
        return NULL;
    }
    char *out = con.render;
    size_t n = con.scroll ? (size_t)sprintf(out, "CONSOLE  PAGE UP %zu\n\n", con.scroll)
                          : (size_t)sprintf(out, "CONSOLE\n\n");
    for (size_t pad = window_end - window_start; pad < rows; ++pad) out[n++] = '\n';
    size_t row = 0;
    for (size_t i = 0; i < con.output.count && row < window_end; ++i) {
        const char *text = lines_at(&con.output, i);
        const size_t length = strlen(text);
        for (size_t part = 0; part < rows_of(length) && row < window_end; ++part, ++row) {
            if (row < window_start) continue;
            const size_t at = part * columns;
            const size_t take = length > at ? (length - at < columns ? length - at : columns) : 0;
            memcpy(out + n, text + at, take);
            n += take;
            out[n++] = '\n';
        }
    }
    out[n++] = '>';
    out[n++] = ' ';
    /* The caret is an underscore inserted at its place; a long line shows the stretch that holds the caret. */
    const size_t room = columns > 4 ? columns - 4 : 1;
    const size_t shown_from = con.caret + 1 > room ? con.caret + 1 - room : 0;
    size_t emitted = 0;
    for (size_t i = shown_from; i <= con.input_length && emitted < room + 1; ++i) {
        if (i == con.caret) {
            out[n++] = '_';
            ++emitted;
        }
        if (i < con.input_length && emitted < room + 1) {
            out[n++] = con.input[i];
            ++emitted;
        }
    }
    out[n] = '\0';
    for (size_t i = 0; i < n; ++i)
        if (out[i] >= 'a' && out[i] <= 'z') out[i] = (char)(out[i] - 'a' + 'A');
    *selected_line = 2 + (int)rows;
    *scale = TEXT_SCALE;
    pthread_mutex_unlock(&lock);
    return out;
}

/* ---- the commands and hooks the console owns */

static void clear_command(void *context, const Com_Command *command)
{
    (void)context;
    (void)command;
    pthread_mutex_lock(&lock);
    lines_drop_oldest(&con.output, con.output.count);
    con.scroll = 0;
    pthread_mutex_unlock(&lock);
}
static void cmdlist_command(void *context, const Com_Command *command)
{
    Com_Context *common = context;
    const char *prefix = command->argc > 1 ? command->argv[1] : "";
    char line[COM_COMMAND_TEXT];
    const size_t matches = Com_CommandCompleteCount(&common->commands, prefix);
    snprintf(line, sizeof line, "%zu commands", matches);
    Com_Print(common, line);
    for (size_t i = 0; i < matches; ++i) {
        const Com_CommandEntry *entry = Com_CommandCompleteAt(&common->commands, prefix, i);
        if (!entry) continue;
        size_t size = strlen(entry->name) + strlen(entry->help) + 8;
        char *text = malloc(size);
        if (!text) return;
        snprintf(text, size, "  %s%s%s", entry->name, *entry->help ? "  " : "", entry->help);
        Com_Print(common, text);
        free(text);
    }
}
static void help_command(void *context, const Com_Command *command)
{
    Com_Context *common = context;
    if (command->argc < 2) {
        Com_Print(common, "help <command>: what a command does. cmdlist [prefix]: every command. Tab completes.");
        return;
    }
    const char *help = Com_CommandHelp(&common->commands, command->argv[1]);
    const Com_Cvar *var = help ? NULL : Com_CvarFind(&common->cvars, command->argv[1]);
    size_t size = strlen(command->argv[1]) + (help ? strlen(help) : 0) + (var ? strlen(var->value) : 0) + 48;
    char *text = malloc(size);
    if (!text) return;
    if (help) snprintf(text, size, "%s: %s", command->argv[1], *help ? help : "no help text");
    else if (var) snprintf(text, size, "%s is a variable, now \"%s\"", command->argv[1], var->value);
    else snprintf(text, size, "no command or variable named \"%s\"", command->argv[1]);
    Com_Print(common, text);
    free(text);
}
/* Quake III's fall through: a variable's name alone shows it, with a value sets it, and anything else is unknown. */
static void unknown_command(void *context, const Com_Command *command)
{
    Com_Context *common = context;
    const char *name = command->argv[0];
    const Com_Cvar *var = Com_CvarFind(&common->cvars, name);
    size_t size = strlen(name) + 160;
    char *text = malloc(size);
    if (!text) return;
    if (!var) snprintf(text, size, "unknown command \"%s\"", name);
    else if (command->argc == 1) snprintf(text, size, "%s is \"%s\"", name, var->value);
    else if (command->argc == 2 && Com_CvarSet(&common->cvars, name, command->argv[1]))
        snprintf(text, size, "%s is now \"%s\"", name, Com_CvarFind(&common->cvars, name)->value);
    else snprintf(text, size, "%s: expected one writable value", name);
    Com_Print(common, text);
    free(text);
}

static const struct {
    const char *name, *help;
    Com_CommandFn function;
} own_commands[] = {
    {"clear", "clear: empty the console output", clear_command},
    {"cmdlist", "cmdlist [prefix]: list the commands with their help", cmdlist_command},
    {"help", "help <command>: say what a command does", help_command},
};
#define OWN (sizeof own_commands / sizeof own_commands[0])

bool n64c_console_attach(Com_Context *common, void (*execute)(void *context), void *context)
{
    if (!common) return false;
    pthread_mutex_lock(&lock);
    if (con.attached) {
        pthread_mutex_unlock(&lock);
        return false;
    }
    for (size_t i = 0; i < OWN; ++i)
        if (Com_CommandFind(&common->commands, own_commands[i].name)) {
            pthread_mutex_unlock(&lock);
            return false;
        }
    size_t added = 0;
    for (; added < OWN; ++added)
        if (!Com_CommandRegisterHelp(&common->commands, own_commands[added].name, own_commands[added].help,
                                     own_commands[added].function, common))
            break;
    if (added < OWN) {
        while (added--) (void)Com_CommandUnregister(&common->commands, own_commands[added].name);
        pthread_mutex_unlock(&lock);
        return false;
    }
    (void)Com_CvarRegister(&common->cvars, "con_scrollback", "4096", COM_CVAR_ARCHIVE);
    con.common = common;
    con.execute = execute;
    con.execute_context = context;
    con.attached = true;
    con.open = false;
    con.scroll = 0;
    con.history_position = con.history.count;
    common->commands.unknown = unknown_command;
    common->commands.unknown_context = common;
    /* The lines the context printed before the console came up. */
    const size_t printed = common->console_line;
    for (size_t i = printed > COM_CONSOLE_LINES ? printed - COM_CONSOLE_LINES : 0; i < printed; ++i)
        output_text(common->console[i % COM_CONSOLE_LINES]);
    common->print_sink = print_sink;
    common->print_context = NULL;
    pthread_mutex_unlock(&lock);
    return true;
}

void n64c_console_detach(void)
{
    pthread_mutex_lock(&lock);
    if (con.attached && con.common) {
        Com_Context *common = con.common;
        for (size_t i = 0; i < OWN; ++i) {
            const Com_CommandEntry *entry = Com_CommandFind(&common->commands, own_commands[i].name);
            if (entry && entry->function == own_commands[i].function) (void)Com_CommandUnregister(&common->commands, own_commands[i].name);
        }
        if (common->commands.unknown == unknown_command) common->commands.unknown = NULL;
        if (common->print_sink == print_sink) common->print_sink = NULL;
    }
    lines_free(&con.output);
    lines_free(&con.history);
    free(con.input);
    free(con.draft);
    free(con.render);
    con = (Console){.rows = DEFAULT_ROWS, .columns = DEFAULT_COLUMNS};
    pthread_mutex_unlock(&lock);
}

/* ---- state for tests */

size_t n64c_console_output_count(void) { return con.output.count; }
const char *n64c_console_output_line(size_t index) { return lines_at(&con.output, index); }
size_t n64c_console_history_count(void) { return con.history.count; }
const char *n64c_console_history_line(size_t index) { return lines_at(&con.history, index); }
const char *n64c_console_input(void) { return con.input ? con.input : ""; }
size_t n64c_console_caret(void) { return con.caret; }
size_t n64c_console_scroll(void) { return con.scroll; }
