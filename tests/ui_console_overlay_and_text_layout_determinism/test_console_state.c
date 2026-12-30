/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The console the drawer shows: command entry and line editing, the history and log rings past
 * their wrap, odd lines, clear and reset, and which of those lines UI_ConsoleEmit draws at each
 * surface size. */
#include <stdio.h>
#include <string.h>

#include "../test_text.h"
#include "motech/console.h"
#include "uco_recorder.h"
#include "ui/ui_console.h"

typedef struct Fixture {
    MoTechCvarRegistry *cvars;
    MoTechConsole *console;
} Fixture;

static Fixture open_console(void) {
    Fixture f = {motech_cvar_registry_create(), nullptr};
    f.console = motech_console_create(f.cvars);
    Test_Check(f.console != nullptr, "a console");
    motech_console_set_open(f.console, true);
    return f;
}

static void close_console(Fixture f) {
    motech_console_destroy(f.console);
    motech_cvar_registry_destroy(f.cvars);
}

static int submit(MoTechConsole *c, const char *line) {
    motech_console_input_text(c, line);
    return motech_console_submit(c);
}

static void check_editing(void) {
    const Fixture f = open_console();
    MoTechConsole *c = f.console;
    motech_console_input_backspace(c);
    Test_Check(!strcmp(motech_console_input_line(c), ""),
               "backspace on an empty line keeps it empty");
    motech_console_input_text(c, "echp");
    motech_console_input_backspace(c);
    motech_console_input_text(c, "o hi");
    Test_Check(!strcmp(motech_console_input_line(c), "echo hi"), "the end of the line is edited");
    Test_Check(motech_console_submit(c) == MOTECH_OK && !strcmp(motech_console_input_line(c), ""),
               "a submitted line runs and empties");
    Test_Check(motech_console_log_count(c) == 2 &&
                   !strcmp(motech_console_log_line(c, 0), "> echo hi") &&
                   !strcmp(motech_console_log_line(c, 1), "hi"),
               "the command stands above what it printed");
    Test_Check(submit(c, "") == MOTECH_OK && motech_console_history_count(c) == 1,
               "an empty submit records no history");
    Test_Check(submit(c, "nope") == MOTECH_ERR_NOT_FOUND && motech_console_history_count(c) == 2 &&
                   !strcmp(motech_console_log_line(c, 3), "unknown command \"nope\""),
               "an unknown command is recorded and named");

    char longer[1001];
    memset(longer, 'x', sizeof longer - 1);
    longer[sizeof longer - 1] = '\0';
    motech_console_input_text(c, longer);
    motech_console_input_text(c, "tail");
    Test_Check(strlen(motech_console_input_line(c)) == MOTECH_CONSOLE_LINE_MAX - 1 &&
                   !strchr(motech_console_input_line(c), 't'),
               "a line stops at the limit and drops what follows");
    motech_console_input_backspace(c);
    Test_Check(strlen(motech_console_input_line(c)) == MOTECH_CONSOLE_LINE_MAX - 2,
               "a full line still edits");
    motech_console_set_open(c, false);
    Test_Check(!strcmp(motech_console_input_line(c), "") && motech_console_history_count(c) == 2,
               "closing resets the pending line and keeps the history");

    motech_console_set_open(c, true);
    motech_console_input_text(c, "\001\t\033\177\xc3\xa9");
    Test_Check(strlen(motech_console_input_line(c)) == 6,
               "control and high bytes are kept as typed");
    motech_console_input_backspace(c);
    Test_Check(!strncmp(motech_console_input_line(c), "\001\t\033\177", 4) &&
                   strlen(motech_console_input_line(c)) < 6,
               "backspace after a two byte letter shortens the line and keeps what precedes it");
    close_console(f);
}

static void check_history_wrap(void) {
    const Fixture f = open_console();
    MoTechConsole *c = f.console;
    const size_t total = MOTECH_CONSOLE_HISTORY_LINES * 2 + 5;
    char line[32];
    for (size_t i = 0; i < total; ++i) {
        Test_Text(line, sizeof line, "echo %zu", i);
        Test_Check(submit(c, line) == MOTECH_OK, "a command runs");
    }
    Test_Check(motech_console_history_count(c) == MOTECH_CONSOLE_HISTORY_LINES,
               "the history is bounded");
    for (size_t i = 0; i < MOTECH_CONSOLE_HISTORY_LINES; ++i) {
        Test_Text(line, sizeof line, "echo %zu", total - MOTECH_CONSOLE_HISTORY_LINES + i);
        Test_Check(!strcmp(motech_console_history_line(c, i), line),
                   "the history keeps the newest, oldest first");
    }
    Test_Check(motech_console_history_line(c, MOTECH_CONSOLE_HISTORY_LINES) == nullptr &&
                   motech_console_history_line(c, SIZE_MAX) == nullptr,
               "a history index past the end has no line");
    motech_console_log_clear(c);
    Test_Check(motech_console_exec(c, "history") == MOTECH_OK &&
                   motech_console_log_count(c) == MOTECH_CONSOLE_HISTORY_LINES &&
                   !strcmp(motech_console_log_line(c, 0), "1  echo 69"),
               "the history command lists the kept lines");
    close_console(f);
}

static void check_log_wrap_and_clear(void) {
    const Fixture f = open_console();
    MoTechConsole *c = f.console;
    char line[32];
    for (size_t i = 0; i < MOTECH_CONSOLE_LOG_LINES + 44; ++i) {
        Test_Text(line, sizeof line, "%zu", i);
        motech_console_print(c, line);
    }
    Test_Check(motech_console_log_count(c) == MOTECH_CONSOLE_LOG_LINES &&
                   !strcmp(motech_console_log_line(c, 0), "44") &&
                   !strcmp(motech_console_log_line(c, MOTECH_CONSOLE_LOG_LINES - 1), "299") &&
                   motech_console_log_line(c, MOTECH_CONSOLE_LOG_LINES) == nullptr,
               "the log drops its oldest lines");
    motech_console_print(c, "");
    Test_Check(!strcmp(motech_console_log_line(c, MOTECH_CONSOLE_LOG_LINES - 1), ""),
               "an empty line is kept");
    Test_Check(submit(c, "clear") == MOTECH_OK && motech_console_log_count(c) == 0 &&
                   motech_console_log_line(c, 0) == nullptr && motech_console_history_count(c) == 1,
               "clear empties the log and keeps the history");
    motech_console_print(c, "again");
    Test_Check(motech_console_log_count(c) == 1 && !strcmp(motech_console_log_line(c, 0), "again"),
               "the cleared log starts over");
    close_console(f);
}

/* The rows a line takes when it is cut at every whole glyph, which is where a line without blanks
 * wraps. A line feed ends a row and any other odd byte is a question mark. */
static size_t wrapped_rows(const char *line, size_t fit, char rows[][UI_TEXT_CLIP_MAX], size_t cap) {
    size_t count = 0;
    do {
        Test_Check(count < cap, "the test holds every row");
        size_t n = 0;
        while (*line && *line != '\n' && n < fit) {
            const unsigned char ch = (unsigned char)*line++;
            const int upper = ch >= 'a' && ch <= 'z' ? ch - 'a' + 'A' : ch;
            rows[count][n++] = (char)(ch < 32 || ch > 127 ? '?' : upper);
        }
        line += *line == '\n';
        rows[count++][n] = '\0';
    } while (*line);
    return count;
}

/* The drawer's rows, computed from the contract of the view: rows are 0.035 of the height, the
 * drawer 0.45 of it. */
typedef struct Rows {
    float row_h, side, bottom, limit;
} Rows;

static Rows rows_of(float h, float design_h) {
    const MwuiSkinSpec *spec = mwui_theme_skin(mwui_theme_shared(), MWUI_SKIN_CONSOLE);
    const float texel = mwui_skin_texel(spec) * (h / design_h);
    const float row_h = h * 0.035f;
    return (Rows){row_h, (float)spec->inset_left * texel + row_h * 0.5f,
                  h * 0.45f - (float)spec->inset_bottom * texel, (float)spec->inset_top * texel};
}

static void check_view_at(const UcoAssets *fx, const MoTechConsole *c, UcoSize size) {
    static UcoRecorder rec;
    rec.font_atlas = UI_AssetsFont(fx->assets)->banks[0];
    uco_recorder_clear(&rec);
    const MoTechRendererApi api = uco_api(&rec);
    const float w = (float)size.width, h = (float)size.height;
    Test_Check(UI_ConsoleEmit(fx->assets, &api, c, w, h, 240) == MOTECH_OK && rec.slices == 1,
               "the drawer draws");
    const Rows rows = rows_of(h, 240);
    const float glyph_w = rows.row_h * UCO_CELL_W / UCO_CELL_H;
    const size_t fit = (size_t)((w - 2.0f * rows.side) / glyph_w);
    Test_Check(fit > 4, "the matrix size leaves room for words");
    for (size_t i = 0; i < rec.glyph_count; ++i) {
        const MoTechRect d = rec.glyphs[i].dst;
        Test_Check(d.x >= rows.side - 1.0f && d.x + d.w <= w - rows.side + 1.0f &&
                       d.y + d.h <= rows.bottom + 1.0f && d.y >= rows.limit - 1.0f,
                   "every glyph stays inside the drawer");
    }

    /* The prompt keeps its mark and the end of the line, where the caret is. */
    char words[UI_TEXT_CLIP_MAX];
    float y1 = rows.bottom;
    uco_row_words(&rec, roundf(y1 - rows.row_h), words, sizeof words);
    Test_Check(words[0] == '>' && words[strlen(words) - 1] == 'W', "the prompt shows its end");
    Test_Check(rec.last_fill.y == roundf(y1 - rows.row_h) && rec.last_fill.x > w * 0.5f &&
                   rec.last_fill.x + rec.last_fill.w <= w - rows.side + 1.5f,
               "the caret stands behind it in the drawer");

    /* The newest line sits on the prompt, older ones above it, until the drawer's top. */
    const size_t count = motech_console_log_count(c);
    y1 -= rows.row_h;
    size_t drawn = 0;
    static char want[256][UI_TEXT_CLIP_MAX];
    while (drawn < count && y1 - rows.row_h >= rows.limit) {
        const char *line = motech_console_log_line(c, count - 1 - drawn);
        for (size_t row = wrapped_rows(line, fit, want, 256); row-- > 0;) {
            if (y1 - rows.row_h < rows.limit)
                break;
            uco_row_words(&rec, roundf(y1 - rows.row_h), words, sizeof words);
            Test_Check(!strcmp(words, want[row]),
                       "a line goes on in the next row, odd bytes as question marks");
            y1 -= rows.row_h;
        }
        ++drawn;
    }
    Test_Check(drawn > 0 && drawn < count, "the oldest lines are above the drawer and not drawn");
}

static void check_view(void) {
    const Fixture f = open_console();
    UcoAssets fx;
    uco_assets_open(&fx);
    char line[600];
    for (int i = 0; i < 40; ++i) {
        Test_Text(line, sizeof line, "%02d-line", i);
        motech_console_print(f.console, line);
    }
    memset(line, 'w', sizeof line - 1);
    line[sizeof line - 1] = '\0';
    motech_console_print(f.console, line);
    motech_console_print(f.console, "");
    motech_console_print(f.console, "a\001b\tc\xff\r\n");
    motech_console_input_text(f.console, line);
    for (size_t i = 0; i < UCO_SIZE_COUNT; ++i)
        check_view_at(&fx, f.console, uco_sizes[i]);

    /* A closed console draws nothing, a reopened one has an empty prompt. */
    static UcoRecorder rec;
    rec.font_atlas = UI_AssetsFont(fx.assets)->banks[0];
    const MoTechRendererApi api = uco_api(&rec);
    motech_console_toggle(f.console);
    Test_Check(UI_ConsoleEmit(fx.assets, &api, f.console, 640, 480, 240) == MOTECH_OK &&
                   !rec.slices && !rec.quads,
               "a closed console draws nothing");
    motech_console_toggle(f.console);
    motech_console_log_clear(f.console);
    Test_Check(UI_ConsoleEmit(fx.assets, &api, f.console, 640, 480, 240) == MOTECH_OK &&
                   rec.glyph_count == 1 && rec.glyphs[0].c == '>' && rec.quads == 2,
               "a cleared and reopened console is the bare prompt with its caret");

    /* A line breaks behind the last word that fits, and the blank at the break is not drawn. */
    motech_console_print(f.console, "aaaa bbbb");
    const Rows rows = rows_of(480, 240);
    const float narrow = 2.0f * rows.side + 6.5f * rows.row_h * UCO_CELL_W / UCO_CELL_H;
    uco_recorder_clear(&rec);
    Test_Check(UI_ConsoleEmit(fx.assets, &api, f.console, narrow, 480, 240) == MOTECH_OK,
               "a narrow drawer draws");
    char words[UI_TEXT_CLIP_MAX];
    uco_row_words(&rec, roundf(rows.bottom - 2.0f * rows.row_h), words, sizeof words);
    Test_Check(!strcmp(words, "BBBB"), "the second word is on the last row");
    uco_row_words(&rec, roundf(rows.bottom - 3.0f * rows.row_h), words, sizeof words);
    Test_Check(!strcmp(words, "AAAA"), "the first word is above it");
    uco_assets_close(&fx);
    close_console(f);
}

int main(void) {
    check_editing();
    check_history_wrap();
    check_log_wrap_and_clear();
    check_view();
    return 0;
}
