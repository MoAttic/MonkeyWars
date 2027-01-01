/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Stress of the menu units that stand on their own: the theme audit and its layout numbers, the
 * console's history, dispatch and drawer, the confirm prompt lines, the steel caps and the steel
 * cap pack loader. Windows are odd and degenerate, strings are long or broken UTF-8, and buffers
 * are sized exactly so a sanitizer sees any step past them. */
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_text.h"
#include "in_test_support.h"
#include "input/in_actions.h"
#include "input/in_keymap.h"
#include "input/in_life.h"
#include "input/in_plugin.h"
#include "input/in_seat.h"
#include "input/in_tune.h"
#include "motech/console.h"
#include "motech/engine.h"
#include "test_check.h"
#include "ui/button_icons.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "ui/prompt_line.h"
#include "ui/steel_caps.h"
#include "ui/steel_pack.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_assets.h"
#include "ui/ui_console.h"
#include "../source_tree.h"

enum { CELL_W = 4, CELL_H = 8, PLAYERS = 4 };

static const float k_windows[][2] = {
    {1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}, {20000.0f, 10984.0f}, {320.0f, 240.0f}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0] };

/* Words a menu never writes: broken and overlong UTF-8, a lone continuation, a surrogate, control
 * bytes. */
static const char *const k_bad_words[] = {
    "",
    "\xC3",
    "\x80\x80\x80\x80\x80\x80",
    "\xC0\xAF",
    "\xED\xA0\x80",
    "\xF4\x90\x80\x80",
    "\xFF\xFE\xFD\xFC\xFB\xFA\xF9",
    "caf\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x90\x92",
    "a\tb\nc\x01\x7F",
    "%s%n%d",
};
enum { BAD_WORDS = sizeof k_bad_words / sizeof k_bad_words[0] };

/**
 * Makes a long string of one repeated pattern.
 * @param out the buffer
 * @param size its size, above 0
 * @param pattern the pattern
 */
static void repeat(char *out, size_t size, const char *pattern) {
    const size_t n = strlen(pattern);
    for (size_t i = 0; i + 1 < size; ++i)
        out[i] = pattern[i % n];
    out[size - 1] = '\0';
}

/* ---- theme ---- */

/**
 * Audits a theme into buffers of many sizes: the count never depends on the room and the report
 * always ends.
 * @param theme the theme
 * @return the defect count
 */
static int audit(const MwuiTheme *theme) {
    const int count = mwui_theme_audit(theme, nullptr, 0);
    for (int capacity = 1; capacity <= 96; ++capacity) {
        char *report = malloc((size_t)capacity);
        Test_Check(report != nullptr, "report room");
        memset(report, 'x', (size_t)capacity);
        Test_Check(mwui_theme_audit(theme, report, capacity) == count,
                   "the defect count at any capacity");
        Test_Check(memchr(report, '\0', (size_t)capacity) != nullptr,
                   "the report ends inside its room");
        Test_Check(count != 0 || report[0] == '\0', "a clean theme reports nothing");
        free(report);
    }
    return count;
}

static void stress_theme(void) {
    const MwuiTheme *shared = mwui_theme_shared();
    Test_Check(audit(shared) == 0, "the shared theme is clean");
    Test_Check(audit(nullptr) == 1, "a missing theme is one defect");
    Test_Check(mwui_theme_skin(shared, MWUI_SKIN_NONE) == nullptr &&
                   mwui_theme_skin(shared, MWUI_SKIN_COUNT) == nullptr &&
                   mwui_theme_skin(nullptr, MWUI_SKIN_BUTTON) == nullptr,
               "no spec outside the skins");
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; ++i) {
        MwuiTheme t = *shared;
        t.skin[i].pack_path = "";
        Test_Check(audit(&t) >= 1, "a skin with no path");
        t = *shared;
        t.skin[i].inset_left = t.skin[i].width;
        Test_Check(audit(&t) >= 1, "insets with no centre");
        t = *shared;
        t.skin[i].texel = NAN;
        Test_Check(audit(&t) >= 1, "a texel that is no number");
        t = *shared;
        t.skin_pad[i].y = -1.0f;
        Test_Check(audit(&t) >= 1, "a negative pad");
    }
    for (int i = 0; i < MWUI_COLOR_COUNT; ++i) {
        MwuiTheme t = *shared;
        t.color[i] &= 0x00FFFFFFu;
        Test_Check(audit(&t) >= 1, "a clear color");
    }
    MwuiTheme empty = {0};
    Test_Check(audit(&empty) > MWUI_SKIN_COUNT + MWUI_COLOR_COUNT,
               "an empty theme has many defects");
    MwuiTheme t = *shared;
    t.spacing.panel_max_w = NAN;
    t.design_w = NAN;
    Test_Check(audit(&t) >= 2, "numbers that are none");

    const MwuiNode wide = {.kind = MWUI_PANEL};
    const MwuiNode stretched = {.kind = MWUI_PANEL, .stretch = 1};
    for (int z = 0; z < WINDOWS; ++z) {
        const float w = k_windows[z][0];
        const float scale = fminf(w / shared->design_w, k_windows[z][1] / shared->design_h);
        for (int step = 0; step <= 14; ++step) {
            const float measured = w * (float)step / 7.0f;
            const float cross = mwui_panel_cross(&wide, shared, scale, measured, w);
            Test_Check(cross <= w && cross >= fminf(shared->spacing.panel_min_w * scale, w) &&
                           cross <= shared->spacing.panel_max_w * scale + 0.01f,
                       "a centred panel keeps its band and its box");
            Test_Check(mwui_panel_cross(&stretched, shared, scale, measured, w) == w,
                       "a stretched panel takes its box");
        }
        const float track = mwui_slider_track(shared, scale, w);
        Test_Check(track > 0.0f && track <= w * 0.25f + 0.001f,
                   "a slider track leaves the words room");
    }
    Test_Check(mwui_panel_cross(&wide, shared, 0.0f, 1.0f, 1.0f) == 0.0f &&
                   mwui_panel_cross(&wide, shared, NAN, 1.0f, 1.0f) == 0.0f &&
                   mwui_panel_cross(&wide, shared, 1.0f, 1.0f, INFINITY) == 0.0f,
               "a panel with no usable scale or box has no width");
}

/* ---- console ---- */

typedef struct Probe {
    int calls, argc;
    char last[MOTECH_CONSOLE_LINE_MAX];
} Probe;

static void probe_command(MoTechConsole *console, void *user, int argc, const char *const *argv) {
    (void)console;
    Probe *p = user;
    ++p->calls;
    p->argc = argc;
    Test_Text(p->last, sizeof p->last, "%s", argv[argc - 1]);
}

typedef struct Draws {
    int slices, quads;
    float width;
} Draws;

static int draw_begin(void *s, uint32_t w, uint32_t h) {
    (void)s;
    (void)w;
    (void)h;
    return MOTECH_OK;
}
static int draw_clear(void *s, MoTechColor c) {
    (void)s;
    (void)c;
    return MOTECH_OK;
}
static int draw_view(void *s, MoTechViewport v) {
    (void)s;
    (void)v;
    return MOTECH_OK;
}
static int draw_camera(void *s, const MoTechCamera *c) {
    (void)s;
    (void)c;
    return MOTECH_OK;
}
static int draw_quad(void *s, const MoTechQuad *q) {
    Draws *d = s;
    ++d->quads;
    const float slack = 1.0f;
    Test_Check(isfinite(q->dst.x) && isfinite(q->dst.y) && q->dst.w >= 0.0f && q->dst.h >= 0.0f &&
                   q->dst.x >= -slack && q->dst.x + q->dst.w <= d->width + slack,
               "a console glyph stays across the window");
    return MOTECH_OK;
}
static int draw_slice(void *s, const MoTech9Slice *q) {
    (void)q;
    ++((Draws *)s)->slices;
    return MOTECH_OK;
}
static int draw_mesh(void *s, const MoTechMesh *m) {
    (void)s;
    (void)m;
    return MOTECH_OK;
}
static int draw_done(void *s) {
    (void)s;
    return MOTECH_OK;
}
static int draw_read(void *s, uint8_t *out, size_t capacity, uint32_t *w, uint32_t *h) {
    (void)s;
    (void)out;
    (void)capacity;
    (void)w;
    (void)h;
    return MOTECH_OK;
}

static void stress_console_lines(MoTechConsole *console) {
    static Probe probe;
    Test_Check(motech_console_register(console, "probe", probe_command, &probe, "probe") ==
                   MOTECH_OK,
               "a command");
    Test_Check(motech_console_exec(console, "probe a \"b c\" // gone") == MOTECH_OK &&
                   probe.calls == 1 && probe.argc == 3 && !strcmp(probe.last, "b c"),
               "quotes group and a comment ends the line");
    Test_Check(motech_console_exec(console, "PROBE x;probe y\nprobe z") == MOTECH_OK &&
                   probe.calls == 4 && !strcmp(probe.last, "z"),
               "statements run in order and names ignore case");
    Test_Check(motech_console_exec(console, "no_such_command 1") != MOTECH_OK,
               "an unknown name is a failure");
    for (int i = 0; i < BAD_WORDS; ++i) {
        (void)motech_console_exec(console, k_bad_words[i]);
        motech_console_print(console, k_bad_words[i]);
    }
    static char huge[4096];
    repeat(huge, sizeof huge, "probe \xC3\xA9 \"");
    (void)motech_console_exec(console, huge);
    motech_console_print(console, huge);

    const int total = (int)MOTECH_CONSOLE_HISTORY_LINES + 36;
    for (int i = 0; i < total; ++i) {
        char line[32];
        Test_Text(line, sizeof line, "echo %d", i);
        motech_console_input_text(console, line);
        Test_Check(motech_console_submit(console) == MOTECH_OK, "a submitted line runs");
        Test_Check(motech_console_input_line(console)[0] == '\0', "a submit empties the line");
    }
    Test_Check(motech_console_history_count(console) == MOTECH_CONSOLE_HISTORY_LINES,
               "the history is bounded");
    for (size_t i = 0; i < MOTECH_CONSOLE_HISTORY_LINES; ++i) {
        char want[32];
        Test_Text(want, sizeof want, "echo %d", total - (int)MOTECH_CONSOLE_HISTORY_LINES + (int)i);
        Test_Check(!strcmp(motech_console_history_line(console, i), want),
                   "the history keeps the newest in order");
    }
    for (int i = 0; i < (int)MOTECH_CONSOLE_LOG_LINES * 2; ++i)
        motech_console_log(console, k_bad_words[i % BAD_WORDS]);
    Test_Check(motech_console_log_count(console) == MOTECH_CONSOLE_LOG_LINES, "the log is bounded");

    motech_console_input_text(console, huge);
    size_t length = strlen(motech_console_input_line(console));
    Test_Check(length > 0 && length <= MOTECH_CONSOLE_LINE_MAX, "the typed line is bounded");
    while (length > 0) {
        motech_console_input_backspace(console);
        const size_t next = strlen(motech_console_input_line(console));
        Test_Check(next < length, "backspace shortens the line");
        length = next;
    }
    motech_console_input_backspace(console);
    Test_Check(motech_console_input_line(console)[0] == '\0', "an empty line stays empty");
}

static void stress_console(void) {
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    static uint8_t pixel[4];
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    MoTechImage skins[MWUI_SKIN_COUNT];
    for (int i = 0; i < MWUI_SKIN_COUNT; ++i)
        skins[i] = (MoTechImage){1, 1, pixel};
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, pixel}, {1, 1, pixel}};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets");
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(console != nullptr && motech_console_is_complete(console),
               "a console with its built ins");
    motech_console_set_open(console, true);
    stress_console_lines(console);
    static char typed[MOTECH_CONSOLE_LINE_MAX * 2];
    repeat(typed, sizeof typed, "W\xF0\x9F\x90\x92 ");
    motech_console_input_text(console, typed);

    Draws draws = {0};
    const MoTechRendererApi api = {&draws,      draw_begin, draw_clear, draw_view,
                                   draw_camera, draw_quad,  draw_slice, draw_mesh,
                                   draw_done,   draw_read,  draw_done};
    for (int z = 0; z < WINDOWS; ++z) {
        draws = (Draws){.width = k_windows[z][0]};
        Test_Check(UI_ConsoleEmit(assets, &api, console, k_windows[z][0], k_windows[z][1],
                                  240.0f) == MOTECH_OK &&
                       draws.slices == 1,
                   "the drawer draws in an odd window");
        const int quads = draws.quads;
        draws = (Draws){.width = k_windows[z][0]};
        Test_Check(UI_ConsoleEmit(assets, &api, console, k_windows[z][0], k_windows[z][1],
                                  240.0f) == MOTECH_OK &&
                       draws.quads == quads,
                   "the same console draws the same way twice");
    }
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    UI_AssetsFree(assets);
}

/* ---- prompt lines ---- */

/**
 * Reads a prompt into every capacity: a line is whole or empty, never cut.
 * @param words the strap words, or nullptr for the confirm cap
 */
static void check_capacities(const char *words) {
    char whole[PROMPT_LINE_BYTES];
    const int status = words ? prompt_strap(words, whole, sizeof whole)
                             : prompt_confirm_cap(whole, sizeof whole);
    Test_Check(status == MOTECH_OK || status == MOTECH_ERR_NOT_FOUND ||
                   status == MOTECH_ERR_INVALID,
               "a prompt status");
    for (size_t capacity = 1; capacity <= PROMPT_LINE_BYTES; ++capacity) {
        char *out = malloc(capacity);
        Test_Check(out != nullptr, "prompt room");
        const int got =
            words ? prompt_strap(words, out, capacity) : prompt_confirm_cap(out, capacity);
        if (status != MOTECH_ERR_INVALID && strlen(whole) < capacity)
            Test_Check(got == status && !strcmp(out, whole), "a line that fits is whole");
        else
            Test_Check(got == MOTECH_ERR_INVALID && out[0] == '\0',
                       "a line that does not fit is empty");
        free(out);
    }
}

static void stress_prompts(void) {
    static const char *const binds[] = {"enter",  "space",  "f12", "mouse1",
                                        "mouse2", "mouse3", "a",   "tab"};
    static const char *const layouts[] = {"1", "2"}; /* the south and the east value of the confirm button row */
    static char long_words[1024];
    repeat(long_words, sizeof long_words, "\xE2\x82\xAC\x80");
    for (size_t b = 0; b < sizeof binds / sizeof binds[0]; ++b) {
        motech_config_unbind_all(IN_Config());
        Test_Check(IN_KeymapAssignMenu(IN_Config(), binds[b], IN_MENU_CONFIRM) == MOTECH_OK &&
                       IN_KeymapAssignMenu(IN_Config(), "f5", IN_MENU_OPTIONS) == MOTECH_OK,
                   binds[b]);
        char confirm[PROMPT_LINE_BYTES];
        Test_Check(prompt_confirm_cap(confirm, sizeof confirm) == MOTECH_OK, binds[b]);
        check_capacities(nullptr);
        check_capacities("OPTIONS");
        for (int i = 0; i < BAD_WORDS; ++i)
            check_capacities(k_bad_words[i]);
        check_capacities(long_words);
    }
    for (int family = 0; family < MOTECH_PROMPT_FAMILY_COUNT; ++family)
        for (size_t layout = 0; layout < sizeof layouts / sizeof layouts[0]; ++layout) {
            if (family != MOTECH_PROMPT_KEYBOARD) {
                Test_Check(IN_SeatFamilySet(0, (MoTechPromptFamily)family) == MOTECH_OK &&
                               motech_cvar_set(motech_engine_cvars(InTest_Engine()),
                                               IN_TuneName(0, IN_TUNE_CONFIRM_BUTTON), layouts[layout]) == MOTECH_OK,
                           "Player 1 takes a pad");
            }
            char alone[PROMPT_LINE_BYTES], line[PROMPT_LINE_BYTES];
            Test_Check(prompt_confirm_cap(alone, sizeof alone) == MOTECH_OK,
                       "the confirm cap of a family");
            for (int players = 2; players <= PLAYERS; ++players) {
                Test_Check(IN_SeatFamilySet(
                               players - 1,
                               (MoTechPromptFamily)(1 + (family + players) %
                                                            (MOTECH_PROMPT_FAMILY_COUNT - 1))) ==
                               MOTECH_OK,
                           "another player joins");
                Test_Check(prompt_confirm_cap(line, sizeof line) == MOTECH_OK &&
                               !strcmp(line, alone),
                           "only Player 1 decides the cap");
                for (int port = 0; port < players; ++port) {
                    InputFamily seat;
                    SteelCap cap;
                    PromptNoun noun;
                    if (input_player_family(port, &seat) != MOTECH_OK)
                        continue;
                    for (int glyph = 0; glyph < PROMPT_COUNT; ++glyph) {
                        Test_Check(steel_cap_for_player(1, seat, (PromptGlyph)glyph, IN_Config(),
                                                        &cap, &noun) == 1 &&
                                       (cap.icon[0] || cap.code[0]),
                                   "every player has a cap for every glyph");
                        Test_Check(steel_cap_for_player(0, seat, (PromptGlyph)glyph, IN_Config(),
                                                        &cap, &noun) == 0,
                                   "a port nobody plays has none");
                    }
                }
            }
            check_capacities(nullptr);
            check_capacities("OPTIONS");
            for (int port = 0; port < PLAYERS; ++port)
                IN_SeatUnbind(port);
        }
    motech_config_unbind_all(IN_Config());
}

/* ---- steel caps ---- */

/**
 * Checks one cap: its size, its key read back, its pictures in exact buffers and its node.
 * @param cap the cap
 */
static void check_cap(const SteelCap *cap) {
    Test_Check(memchr(cap->icon, '\0', sizeof cap->icon) &&
                   memchr(cap->code, '\0', sizeof cap->code) && (cap->icon[0] || cap->code[0]),
               "a cap names an icon or a code");
    int w = 0, h = 0;
    steel_cap_size(cap, &w, &h);
    Test_Check(w > 0 && h == STEEL_CAP_H, "a cap has a size");
    char key[STEEL_CAP_KEY_MAX], again[STEEL_CAP_KEY_MAX];
    SteelCap back;
    Test_Check(steel_cap_key(cap, key) == 0 && steel_cap_from_key(key, &back) == 0 &&
                   steel_cap_key(&back, again) == 0 && !strcmp(key, again),
               "a key reads back to its cap");
    const int drawn = w > STEEL_CAP_MAX_W ? STEEL_CAP_MAX_W : w;
    for (int scale = 1; scale <= 3; scale += 2) {
        const size_t bytes = (size_t)(drawn * scale) * (size_t)(h * scale) * 4u;
        uint8_t *px = calloc(bytes, 1);
        Test_Check(px != nullptr, "cap room");
        steel_cap_render(cap, px, drawn * scale, scale);
        steel_cap_render(cap, px, drawn * scale - 1, scale);
        free(px);
    }
    MwuiNode node;
    char node_key[STEEL_CAP_KEY_MAX];
    Test_Check(steel_cap_node(cap, &node, node_key) == 0 && node.kind == MWUI_IMAGE &&
                   node.min_w == (float)w,
               "a cap makes its node");
    Test_Check(steel_cap_inline_trail_gap(cap, -1) == steel_cap_trail_gap_for_width(w, -1),
               "the gap follows the width");
}

static void stress_caps(void) {
    SteelCap cap;
    for (int code = -3; code <= 300; ++code) {
        Test_Check(steel_cap_for_key(code, &cap) >= 0, "every scancode has a cap");
        check_cap(&cap);
    }
    static const int extremes[] = {
        INT_MIN, -1, 0, 1, 2, 3, 4, 5, 6, IN_CODE_WHEEL_UP, IN_CODE_WHEEL_DOWN, INT_MAX};
    for (size_t i = 0; i < sizeof extremes / sizeof extremes[0]; ++i) {
        Test_Check(steel_cap_for_mouse_button(extremes[i], &cap) >= 0,
                   "every mouse button has a cap");
        check_cap(&cap);
    }
    for (int family = -2; family <= INPUT_FAMILY_COUNT + 1; ++family) {
        for (int button = -3; button <= 40; ++button) {
            Test_Check(steel_cap_for_pad_button((InputFamily)family, button, &cap) >= 0,
                       "every pad button has a cap");
            check_cap(&cap);
        }
        for (int axis = -3; axis <= 12; ++axis)
            for (int dir = -1; dir <= 1; ++dir) {
                Test_Check(steel_cap_for_pad_axis((InputFamily)family, axis, dir, &cap) >= 0,
                           "every axis has a cap");
                check_cap(&cap);
            }
    }
    for (int family = 0; family < INPUT_FAMILY_COUNT; ++family)
        for (int glyph = 0; glyph < PROMPT_COUNT; ++glyph) {
            steel_cap_for_prompt((InputFamily)family, (PromptGlyph)glyph, &cap);
            check_cap(&cap);
            for (int scale = -2; scale <= BTN_ICON_MAX_SCALE + 2; ++scale) {
                int w = 0, h = 0;
                button_icon_size((InputFamily)family, (PromptGlyph)glyph, scale, &w, &h);
                Test_Check(w > 0 && w <= button_icon_width(scale) && h == button_icon_height(scale),
                           "a prompt fits its cell at any scale");
            }
        }

    static char long_name[4096];
    repeat(long_name, sizeof long_name, "enter\xC3");
    static const char *const names[] = {
        "mouse0", "mouse10", "mousex", "enter",         "pad",
        "pad-1",  "pad 1",   "pad1x",  "pad4294967296", "pad99999999999999999999",
        "=====",  "cap/=A"};
    const char *words[BAD_WORDS + sizeof names / sizeof names[0] + 1];
    size_t n = 0;
    for (int i = 0; i < BAD_WORDS; ++i)
        words[n++] = k_bad_words[i];
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i)
        words[n++] = names[i];
    words[n++] = long_name;
    for (size_t i = 0; i < n; ++i) {
        steel_cap_blank(words[i], &cap);
        check_cap(&cap);
        if (words[i][0]) {
            Test_Check(steel_cap_for_key_name(words[i], &cap) >= 0, "any key name has a cap");
            check_cap(&cap);
            Test_Check(steel_cap_for_binding(words[i], &cap) >= 0, "any binding has a cap");
            check_cap(&cap);
        } else {
            Test_Check(steel_cap_for_key_name(words[i], &cap) == -1 &&
                           steel_cap_for_binding(words[i], &cap) == -1 && !cap.icon[0] &&
                           !cap.code[0],
                       "an empty name has none");
        }
        if (strncmp(words[i], "cap/", 4) != 0)
            Test_Check(steel_cap_from_key(words[i], &cap) == -1, "words are no cap key");
    }
    for (int pad = 0; pad <= 40; ++pad) {
        char name[16];
        Test_Text(name, sizeof name, "pad%d", pad);
        Test_Check(steel_cap_for_binding(name, &cap) >= 0, "every pad input has a cap");
        check_cap(&cap);
    }
    static const char *const bad_keys[] = {"",
                                           "cap",
                                           "cap/",
                                           "cap/=",
                                           "cap/=ABCDEFGHIJ",
                                           "cap/no_such_icon",
                                           "cap/mouse_leftmouse_leftmouse_left",
                                           "CAP/mouse_left"};
    for (size_t i = 0; i < sizeof bad_keys / sizeof bad_keys[0]; ++i)
        Test_Check(steel_cap_from_key(bad_keys[i], &cap) == -1, "a broken cap key is refused");
}

static int fit_quad(void *s, const MoTechQuad *q) {
    const MoTechRect *dst = s;
    const float slack = 0.01f + dst->w * 1.0e-6f;
    Test_Check(q->dst.w > 0.0f && q->dst.h > 0.0f && q->dst.x >= dst->x - slack &&
                   q->dst.y >= dst->y - slack && q->dst.x + q->dst.w <= dst->x + dst->w + slack &&
                   q->dst.y + q->dst.h <= dst->y + dst->h + slack,
               "a cap is fitted inside its rect");
    return MOTECH_OK;
}

/* Runs last: the emitter keeps every distinct cap for the life of the process and fills here. */
static void stress_emit(void) {
    MoTechRect dst = {0};
    const MoTechRendererApi api = {.self = &dst, .draw_quad = fit_quad};
    const MoTechColor white = {255, 255, 255, 255};
    SteelCap cap;
    int held = 0;
    for (int i = 0; i < STEEL_EMIT_SLOTS + 8; ++i) {
        char text[8];
        Test_Text(text, sizeof text, "#%d", i); /* no key of the keyboard, which has a place of its own */
        steel_cap_blank(text, &cap);
        const float *window = k_windows[i % WINDOWS];
        dst = (MoTechRect){0.0f, 0.0f, window[0], window[1]};
        const int status = steel_cap_emit(&cap, &api, dst, white);
        Test_Check(status == (i < STEEL_EMIT_SLOTS ? MOTECH_OK : MOTECH_ERR_NOMEM),
                   "the emitter holds its slots");
        held += status == MOTECH_OK;
    }
    Test_Check(held == STEEL_EMIT_SLOTS, "every slot is used");
    steel_cap_blank("#0", &cap);
    Test_Check(steel_cap_emit(&cap, &api, dst, white) == MOTECH_OK,
               "a held cap still draws when the slots are full");
    const MoTechRect empty[] = {{0, 0, 0, 1}, {0, 0, 1, -1}, {NAN, 0, 1, 1}, {0, 0, INFINITY, 1}};
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; ++i)
        Test_Check(steel_cap_emit(&cap, &api, empty[i], white) == MOTECH_ERR_INVALID,
                   "an unusable rect is refused");
}

/* ---- steel pack ---- */

/* The text atlas.json reads as, or nullptr for the committed file. */
static const char *g_atlas;

static int lent_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    static const char name[] = "data/ui/buttons/atlas.json";
    const size_t length = strlen(path);
    if (g_atlas && length >= sizeof name - 1 && !strcmp(path + length - (sizeof name - 1), name)) {
        const size_t bytes = strlen(g_atlas) + 1;
        char *copy = malloc(bytes);
        if (!copy)
            return MOTECH_ERR_NOMEM;
        memcpy(copy, g_atlas, bytes);
        *data = copy;
        *size = bytes - 1;
        return MOTECH_OK;
    }
    const MoTechFs *real = motech_fs_host();
    return real->read(real->self, path, max, data, size);
}

/**
 * Loads the pack with a damaged atlas.json: a refusal leaves the pack in use where it was.
 * @param vfs the vfs over the lent file system
 * @param atlas the damaged text
 */
static void try_atlas(MoTechVfs *vfs, const char *atlas) {
    const SteelPack *before = SteelPack_Current();
    const int icons = before->icon_count;
    g_atlas = atlas;
    const int status = SteelPack_Load(vfs);
    g_atlas = nullptr;
    Test_Check(SteelPack_Current() != nullptr, "a pack stays in use");
    if (status != MOTECH_OK)
        Test_Check(SteelPack_Current() == before && before->icon_count == icons,
                   "a refused pack changes nothing");
}

static void stress_pack(void) {
    MoTechFs lent = *motech_fs_host();
    lent.read = lent_read;
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(vfs != nullptr, "a vfs");
    motech_vfs_set_fs(vfs, &lent);
    Test_Check(motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) == MOTECH_OK &&
                   SteelPack_Load(vfs) == MOTECH_OK,
               "the committed pack loads");
    void *data = nullptr;
    size_t size = 0;
    Test_Check(motech_vfs_read(vfs, "data/ui/buttons/atlas.json", &data, &size) == MOTECH_OK &&
                   size > 0,
               "the atlas");
    char *good = calloc(size + 1, 1), *bad = calloc(size + 1, 1);
    Test_Check(good && bad, "atlas room");
    memcpy(good, data, size);
    motech_vfs_free(data);

    for (size_t cut = 0; cut < size; cut += size / 97 + 1) {
        memcpy(bad, good, cut);
        bad[cut] = '\0';
        try_atlas(vfs, bad);
    }
    static const char marks[] = {'"', '{', '}', '[', ']', '\\', ':', ',', '-', '9', '\xC3', '\xFF'};
    for (size_t at = 0, i = 0; at < size; at += size / 151 + 1, ++i) {
        memcpy(bad, good, size + 1);
        bad[at] = marks[i % sizeof marks];
        try_atlas(vfs, bad);
    }
    for (int i = 0; i < BAD_WORDS; ++i)
        try_atlas(vfs, k_bad_words[i]);
    Test_Check(SteelPack_Load(vfs) == MOTECH_OK && steel_icon_exists("mouse_left"),
               "the committed pack loads again");
    free(good);
    free(bad);
    motech_vfs_destroy(vfs);
}

/* The caps case fills the emitter after it has swept every cap. */
static void stress_caps_and_emit(void) {
    stress_caps();
    stress_emit();
}

static const struct {
    const char *name;
    void (*run)(void);
} k_cases[] = {
    {"theme_console", stress_theme},
    {"prompts", stress_prompts},
    {"caps", stress_caps_and_emit},
    {"pack", stress_pack},
};

int main(int argc, char **argv) {
    size_t chosen = 0;
    const size_t cases = sizeof k_cases / sizeof k_cases[0];
    while (argc == 2 && chosen < cases && strcmp(argv[1], k_cases[chosen].name) != 0)
        ++chosen;
    Test_Check(argc == 2 && chosen < cases, "one case is named");
    ui_test_pack_load();
    Test_Check(InTest_Engine() != nullptr, "the test engine builds");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK,
               "the input plugin registers");
    k_cases[chosen].run();
    if (k_cases[chosen].run == stress_theme)
        stress_console();
    IN_Shutdown();
    InTest_Destroy();
    SteelPack_Unload();
    (void)puts("ui_nav_stress: ok");
    return 0;
}
