/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Source style in game console: a drop down text console over the game with a command line, history, tab completion
 * and a scrollable output. It is a model with no SDL and no drawing. The host feeds it keys and typed text
 * (code/sys/n64/console_input.h), the frame loop asks it for the overlay text, and the game's own text overlay draws that
 * text in the game's canonical font (capitals, as the menus draw). Every list in it grows as needed: the command line,
 * the history, the output and the queue the commands run from have no fixed size. The output keeps the newest
 * con_scrollback lines (a variable, 4096 by default, 0 keeps everything). Any thread may call it. */
#ifndef N64C_CONSOLE_H
#define N64C_CONSOLE_H
#include "../qcommon/com_public.h"
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    N64C_CONSOLE_KEY_BACKSPACE,
    N64C_CONSOLE_KEY_DELETE,
    N64C_CONSOLE_KEY_LEFT,
    N64C_CONSOLE_KEY_RIGHT,
    N64C_CONSOLE_KEY_HOME,
    N64C_CONSOLE_KEY_END,
    N64C_CONSOLE_KEY_UP,        /* the previous line of the history */
    N64C_CONSOLE_KEY_DOWN,      /* the next line of the history, then the line being typed */
    N64C_CONSOLE_KEY_PAGE_UP,   /* the output one page back */
    N64C_CONSOLE_KEY_PAGE_DOWN, /* and forward again */
    N64C_CONSOLE_KEY_TAB,       /* complete the first word: commands and variables */
    N64C_CONSOLE_KEY_ENTER,     /* run the line */
    N64C_CONSOLE_KEY_CLEAR_LINE /* drop the line (Ctrl+U) */
} N64cConsoleKey;

/* Ties the console to the common context: it takes the context's print lines (those already printed too), the variable
 * con_scrollback, the unknown command fall through to the variables, and the commands clear, help and cmdlist.
 * execute runs after a line is queued (the host runs its command queue there); NULL leaves the queue to the host's own
 * pass. False, with nothing changed, when a command name is taken or memory runs out. */
bool n64c_console_attach(Com_Context *common, void (*execute)(void *context), void *context);
/* Gives everything back and takes the commands and hooks off the context. */
void n64c_console_detach(void);

bool n64c_console_is_open(void);
void n64c_console_set_open(bool open);
void n64c_console_toggle(void);

/* A key that is not a character. Ignored while the console is closed. */
void n64c_console_key(N64cConsoleKey key);
/* Typed text, UTF-8: printable ASCII goes into the line at the caret, anything else is dropped. Ignored while closed. */
void n64c_console_type(const char *text);
/* Output a line (or lines, split at newlines) that did not come from Com_Print. */
void n64c_console_print(const char *text);
/* The visible rows and columns of the overlay, set by the frame loop from what the screen holds. */
void n64c_console_set_view(int rows, int columns);

/* The overlay text while open: a heading, the output rows (the newest at the bottom, wrapped to the columns), and the
 * prompt line with its caret, all in capitals. *selected_line is the prompt's line and *scale the text scale. NULL while
 * closed. The text stays valid until the next call. */
const char *n64c_console_text(int *selected_line, int *scale);

/* State for tests and the host's reports. */
size_t n64c_console_output_count(void);
const char *n64c_console_output_line(size_t index); /* 0 is the oldest kept line, NULL past the newest */
size_t n64c_console_history_count(void);
const char *n64c_console_history_line(size_t index);
const char *n64c_console_input(void);
size_t n64c_console_caret(void);
size_t n64c_console_scroll(void); /* rows back from the newest output, 0 at the bottom */

#ifdef __cplusplus
}
#endif
#endif
