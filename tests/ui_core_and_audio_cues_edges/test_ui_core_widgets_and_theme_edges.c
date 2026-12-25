/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edges of the menu UI helpers: odd window sizes and refresh rates, empty, huge and control byte
 * text, and bounds. */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/fs.h"
#include "motech/pack.h"
#include "test_check.h"
#include "ui/menu_grade.h"
#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "ui/mwui_transition.h"
#include "ui/name_entry.h"
#include "ui/prompt_marks.h"
#include "ui/steel_caps.h"
#include "ui/steel_pack.h"
#include "ui/ui_fade.h"
#include "ui/ui_filter.h"
#include "ui/ui_screen.h"
#include "ui/ui_text.h"

#define CHECK(condition) Test_Check((condition), #condition)
#define COUNT(a) (sizeof(a) / sizeof *(a))

enum { MENU_RATE = 30, HUGE_TEXT = 100000 };

static const int k_rates[] = {1, 37, 984};
static const float k_views[][2] = {{1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}};

static int g_quads;
static MoTechQuad g_last;

static int count_quad(void *self, const MoTechQuad *quad) {
    (void)self;
    g_last = *quad;
    ++g_quads;
    return MOTECH_OK;
}

static const MoTechRendererApi k_renderer = {.draw_quad = count_quad};

/* Reads an out of range enum value back from text, so it arrives as input does, at run time. */
static int hostile(int value) {
    char text[16];
    (void)snprintf(text, sizeof text, "%d", value);
    return (int)strtol(text, nullptr, 10);
}

static void check_fade(void) {
    static const double bad_low[] = {NAN, -INFINITY, -1.0, 0.0};
    for (size_t i = 0; i < COUNT(bad_low); i++)
        CHECK(UI_FadeAlphaAt(10, 200, bad_low[i]) == 10);
    CHECK(UI_FadeAlphaAt(10, 200, INFINITY) == 200 && UI_FadeAlphaAt(10, 200, 2.0) == 200);
    CHECK(UI_FadeAlphaAt(255, 0, 0.5) == 128);

    for (size_t r = 0; r < COUNT(k_rates); r++) {
        UI_FadeReset();
        UI_FadeBuilt(0);
        UI_FadeBuilt(200);
        int last = 0;
        for (int frame = 0; frame < k_rates[r]; frame++) {
            const double phase = (double)frame / (double)k_rates[r];
            UI_FadePhaseSet(phase);
            g_quads = 0;
            CHECK(UI_FadeEmit(&k_renderer, 1337.0f, 777.0f) == MOTECH_OK);
            const int alpha = g_quads ? g_last.color.a : 0;
            CHECK(alpha >= last && alpha <= 200);
            last = alpha;
        }
    }
    /* A dt of zero, below zero or not a number stands at the older built frame. */
    UI_FadeReset();
    UI_FadeBuilt(100);
    UI_FadeBuilt(200);
    static const double stalled[] = {0.0, -0.5, NAN};
    for (size_t i = 0; i < COUNT(stalled); i++) {
        UI_FadePhaseSet(stalled[i]);
        g_quads = 0;
        CHECK(UI_FadeEmit(&k_renderer, 1.0f, 1.0f) == MOTECH_OK && g_quads == 1 &&
              g_last.color.a == 100);
    }
    for (size_t v = 0; v < COUNT(k_views); v++) {
        CHECK(UI_FadeEmit(&k_renderer, k_views[v][0], k_views[v][1]) == MOTECH_OK);
        CHECK(g_last.dst.w == k_views[v][0] && g_last.dst.h == k_views[v][1]);
    }
    static const float refused[][2] = {{0.0f, 0.0f}, {-1.0f, 1.0f}, {NAN, 1.0f}, {1.0f, INFINITY}};
    g_quads = 0;
    for (size_t i = 0; i < COUNT(refused); i++)
        CHECK(UI_FadeEmit(&k_renderer, refused[i][0], refused[i][1]) == MOTECH_ERR_INVALID);
    const MoTechRendererApi blind = {0};
    CHECK(UI_FadeEmit(nullptr, 1.0f, 1.0f) == MOTECH_ERR_INVALID);
    CHECK(UI_FadeEmit(&blind, 1.0f, 1.0f) == MOTECH_ERR_INVALID && g_quads == 0);
    UI_FadeReset();
    CHECK(UI_FadeEmit(&k_renderer, 1.0f, 1.0f) == MOTECH_OK && g_quads == 0);
}

static void check_panel(const MwuiTransition *t) {
    CHECK(t->x >= 0.0f && t->x <= 1.0f);
    CHECK(t->y >= 0.049f && t->y <= 1.201f);
}

static void check_transition(void) {
    mwui_transition_init(nullptr);
    mwui_transition_show(nullptr);
    CHECK(mwui_transition_open(nullptr) == 0 && mwui_transition_close(nullptr) == 0);
    CHECK(mwui_transition_step(nullptr) == 0 && !mwui_transition_visible(nullptr));

    for (size_t r = 0; r < COUNT(k_rates); r++) {
        MwuiTransition now;
        mwui_transition_init(&now);
        MwuiTransition before = now;
        CHECK(mwui_transition_open(&now) == MWUI_EVENT_OPEN_SOUND &&
              mwui_transition_open(&now) == 0);
        int ticked = 0;
        for (int frame = 0; frame <= 2 * k_rates[r]; frame++) {
            const double ticks = (double)frame * MENU_RATE / (double)k_rates[r];
            for (; ticked < (int)ticks; ticked++) {
                before = now;
                (void)mwui_transition_step(&now);
            }
            const MwuiTransition drawn = mwui_transition_at(&before, &now, ticks - floor(ticks));
            check_panel(&drawn);
        }
        CHECK(now.state == MWUI_OPEN && now.x == 1.0f && now.y == 1.0f);
        CHECK(mwui_transition_close(&now) == MWUI_EVENT_CLOSE_SOUND &&
              mwui_transition_close(&now) == 0);
        for (int tick = 0; tick < MWUI_CLOSE_TICKS; tick++) {
            check_panel(&now);
            (void)mwui_transition_step(&now);
        }
        CHECK(now.state == MWUI_CLOSED && !mwui_transition_visible(&now));
    }

    const MwuiTransition a = {MWUI_OPENING, 0.0f, 0.05f}, b = {MWUI_OPENING, 1.0f, 1.0f};
    CHECK(mwui_transition_at(&a, &b, NAN).x == 0.0f && mwui_transition_at(&a, &b, -5.0).x == 0.0f);
    CHECK(mwui_transition_at(&a, &b, INFINITY).x == 1.0f);
    CHECK(mwui_transition_at(nullptr, &b, 1.0).state == MWUI_CLOSED);
    CHECK(mwui_transition_at(&a, nullptr, 1.0).state == MWUI_CLOSED);

    static const float wild[] = {NAN, INFINITY, -INFINITY, 1.0e30f, -1.0f, 2.0f};
    for (size_t i = 0; i < COUNT(wild); i++) {
        for (int closing = 0; closing < 2; closing++) {
            MwuiTransition t = {closing ? MWUI_CLOSING : MWUI_OPENING, wild[i], wild[i]};
            const MwuiTransition drawn = mwui_transition_at(&t, &t, 0.5);
            CHECK(isfinite(drawn.x) && isfinite(drawn.y));
            const MwuiLifecycle end = closing ? MWUI_CLOSED : MWUI_OPEN;
            for (int tick = 0; tick < 400 && t.state != end; tick++)
                (void)mwui_transition_step(&t);
            CHECK(t.state == end);
        }
    }
}

static void check_name_entry(void) {
    static const int refused[] = {INT_MIN, -1,  0,   1,   '\b', '\t', '\n',   27,
                                  31,      '!', '_', 127, 128,  0xE9, INT_MAX};
    for (size_t i = 0; i < COUNT(refused); i++)
        CHECK(name_entry_char(refused[i]) == 0);
    CHECK(name_entry_char('a') == 'A' && name_entry_char('z') == 'Z' &&
          name_entry_char(' ') == ' ');

    name_entry_reset();
    NameKey key = {0};
    CHECK(!name_entry_screen_up() && !name_entry_offer(NAME_KEY_CHAR, 'a') &&
          !name_entry_take(0, &key));
    name_entry_set_active(0xFFFFFFF0u); /* no player's bit */
    name_entry_tick(0);
    CHECK(!name_entry_screen_up());
    name_entry_set_active(~0u);
    static const int nobody[] = {INT_MIN, -1, NAME_ENTRY_PLAYERS, INT_MAX};
    for (size_t i = 0; i < COUNT(nobody); i++) {
        name_entry_tick(nobody[i]);
        CHECK(!name_entry_screen_up());
    }
    name_entry_tick(NAME_ENTRY_PLAYERS - 1);
    CHECK(name_entry_screen_up());
    CHECK(!name_entry_offer(-1, 'a') && !name_entry_offer(UI_NAME_KEY_CANCEL + 1, 'a') &&
          !name_entry_offer(INT_MAX, 'a') && !name_entry_offer(NAME_KEY_CHAR, 0x1B));

    int taken = 0;
    for (int i = 0; i < HUGE_TEXT; i++)
        taken += name_entry_offer(NAME_KEY_CHAR, 'a' + i % 26);
    CHECK(taken > 0 && taken < HUGE_TEXT);
    CHECK(!name_entry_take(-1, &key) && !name_entry_take(NAME_ENTRY_PLAYERS, &key) &&
          !name_entry_take(3, nullptr));
    CHECK(!name_entry_take(0, &key)); /* queued for another player */
    for (int i = 0; i < taken; i++)
        CHECK(name_entry_take(3, &key) && key.kind == NAME_KEY_CHAR && key.ch == 'A' + i % 26);
    CHECK(!name_entry_take(3, &key));

    CHECK(name_entry_offer(UI_NAME_KEY_BACKSPACE, 'q'));
    name_entry_tick(1); /* the keyboard moved on, so the queued key is stale */
    CHECK(!name_entry_take(3, &key) && !name_entry_take(1, &key));
    CHECK(name_entry_offer(NAME_KEY_CONFIRM, 'q') && name_entry_take(1, &key) && key.ch == 0);
    name_entry_reset();
}

static void check_font_metrics(void) {
    uint8_t bytes[UI_FONT_METRICS_BYTES + 1] = {0};
    UI_FontMetrics m = {0};
    uint8_t *tail = bytes + (size_t)UI_FONT_COUNT * 2u;
    tail[2] = 12; /* line height */
    tail[6] = 1;  /* banks */
    CHECK(UI_FontMetricsDecode(bytes, UI_FONT_METRICS_BYTES, &m) == MOTECH_OK &&
          m.line_height == 12);
    CHECK(UI_FontMetricsDecode(bytes, 0, &m) == MOTECH_ERR_FORMAT);
    CHECK(UI_FontMetricsDecode(bytes, UI_FONT_METRICS_BYTES - 1, &m) == MOTECH_ERR_FORMAT);
    CHECK(UI_FontMetricsDecode(bytes, UI_FONT_METRICS_BYTES + 1, &m) == MOTECH_ERR_FORMAT);
    CHECK(UI_FontMetricsDecode(nullptr, UI_FONT_METRICS_BYTES, &m) == MOTECH_ERR_INVALID);
    static const uint8_t banks[][2] = {{0, 0}, {UI_FONT_BANKS_MAX + 1, 0}, {0xFF, 0xFF}};
    for (size_t i = 0; i < COUNT(banks); i++) {
        memcpy(tail + 6, banks[i], 2);
        CHECK(UI_FontMetricsDecode(bytes, UI_FONT_METRICS_BYTES, &m) == MOTECH_ERR_FORMAT);
    }
    tail[6] = 1;
    tail[7] = 0;
    tail[2] = 0xFF;
    tail[3] = 0xFF;
    CHECK(UI_FontMetricsDecode(bytes, UI_FONT_METRICS_BYTES, &m) == MOTECH_ERR_FORMAT);
    CHECK(m.line_height == 12); /* nothing is written on a refusal */
}

static void check_text(void) {
    static uint8_t pixels[128 * 72 * 4];
    const MoTechImage atlas = {128, 72, pixels};
    const MoTechImage *const banks[] = {&atlas};
    UI_FontMetrics metrics = {.line_height = 12, .bank_count = 1};
    memset(metrics.widths, 8, sizeof metrics.widths);
    UI_Font font = {0};
    CHECK(UI_FontInit(&font, banks, &metrics) == MOTECH_OK);
    const MoTechImage crooked = {129, 72, pixels}, empty = {0, 0, pixels};
    const MoTechImage *const bad_banks[] = {&crooked}, *const no_banks[] = {&empty};
    CHECK(UI_FontInit(&font, bad_banks, &metrics) == MOTECH_ERR_FORMAT);
    CHECK(UI_FontInit(&font, no_banks, &metrics) == MOTECH_ERR_FORMAT);

    CHECK(UI_TextMeasure(&font, "", 12.0f) == 0.0f);
    CHECK(UI_TextMeasure(&font, "\x01", 12.0f) < 0.0f &&
          UI_TextMeasure(&font, "a\nb", 12.0f) < 0.0f);
    CHECK(UI_TextMeasure(&font, "\x80\xff", 12.0f) < 0.0f &&
          UI_TextMeasure(&font, "\x7f", 12.0f) == 8.0f);
    static const float heights[] = {0.0f, -1.0f, NAN, INFINITY};
    for (size_t i = 0; i < COUNT(heights); i++)
        CHECK(UI_TextMeasure(&font, "A", heights[i]) < 0.0f);

    static char huge[HUGE_TEXT + 1];
    memset(huge, 'A', HUGE_TEXT);
    CHECK(UI_TextMeasure(&font, huge, 12.0f) == 8.0f * HUGE_TEXT);

    float left = 0.0f, scale = 0.0f, glyph_h = 0.0f, top = 0.0f;
    const UI_TextBox dot = {0, 0, 1, 1}, none = {0, 0, 0, 0}, lost = {NAN, 0, 10, 12},
                     endless = {0, 0, INFINITY, 12};
    CHECK(UI_TextLayout(&font, "A", dot, UI_TEXT_CENTRE, &left, &scale, &glyph_h, &top) ==
          MOTECH_OK);
    CHECK(UI_TextLayout(&font, "AAAA", dot, UI_TEXT_LEFT, &left, &scale, &glyph_h, &top) ==
          MOTECH_ERR_FULL);
    CHECK(UI_TextLayout(&font, "", dot, UI_TEXT_LEFT, &left, &scale, &glyph_h, &top) ==
          MOTECH_ERR_INVALID);
    const UI_TextBox refused[] = {none, lost, endless};
    for (size_t i = 0; i < COUNT(refused); i++)
        CHECK(UI_TextLayout(&font, "A", refused[i], UI_TEXT_LEFT, &left, &scale, &glyph_h, &top) ==
              MOTECH_ERR_INVALID);
    CHECK(UI_TextLayout(&font, "A", dot, (UI_TextAlign)hostile(-1), &left, &scale, &glyph_h,
                        &top) == MOTECH_ERR_INVALID);

    const UI_TextBox row = {0, 0, 80, 12};
    const MoTechColor white = {255, 255, 255, 255};
    g_quads = 0;
    CHECK(UI_TextEmit(&font, &k_renderer, "", row, UI_TEXT_LEFT, white) == MOTECH_OK);
    CHECK(UI_TextEmit(&font, &k_renderer, "A\tB", row, UI_TEXT_LEFT, white) == MOTECH_ERR_FORMAT);
    CHECK(UI_TextEmit(&font, &k_renderer, huge, row, UI_TEXT_LEFT, white) == MOTECH_ERR_FULL);
    CHECK(UI_TextEmitStyle(&font, &k_renderer, "A", row, UI_TEXT_LEFT, UI_FONT_STYLE_HIGHLIGHT,
                           white) == MOTECH_ERR_INVALID);
    CHECK(g_quads == 0);

    for (int keep_tail = 0; keep_tail < 2; keep_tail++) {
        g_quads = 0;
        CHECK(UI_TextEmitClipped(&font, &k_renderer, huge, row, UI_TEXT_LEFT, white, keep_tail) ==
              MOTECH_OK);
        CHECK(g_quads == 10);
        g_quads = 0;
        CHECK(UI_TextEmitClipped(&font, &k_renderer, "\x01\x1b\x80", row, UI_TEXT_RIGHT, white,
                                 keep_tail) == MOTECH_OK);
        CHECK(g_quads == 3); /* each shows as a question mark */
        g_quads = 0;
        CHECK(UI_TextEmitClipped(&font, &k_renderer, huge, dot, UI_TEXT_LEFT, white, keep_tail) ==
              MOTECH_OK);
        CHECK(g_quads == 1);
        CHECK(UI_TextEmitClipped(&font, &k_renderer, "A", none, UI_TEXT_LEFT, white, keep_tail) ==
              MOTECH_ERR_INVALID);
    }
}

static void check_prompt_marks(void) {
    const PromptMarkSet hollow[] = {{"cart", nullptr, 5}, {nullptr, nullptr, 0}};
    PromptMark mark = {.glyph = 77};
    CHECK(!prompt_mark_find(nullptr, "cart", 0, 0, &mark) &&
          !prompt_mark_find(hollow, nullptr, 0, 0, &mark));
    CHECK(!prompt_mark_find(hollow, "cart", 0, 0, &mark) &&
          !prompt_mark_find(hollow, "", 0, 0, &mark));
    CHECK(!prompt_mark_find(&hollow[1], "cart", INT_MIN, INT_MAX, nullptr) && mark.glyph == 77);
    static char huge[HUGE_TEXT + 1];
    memset(huge, '\x01', HUGE_TEXT);
    CHECK(!prompt_mark_find(prompt_mark_sets, huge, 0, 0, &mark));

    for (const PromptMarkSet *set = prompt_mark_sets; set->cart; ++set) {
        CHECK(!prompt_mark_find(prompt_mark_sets, set->cart, INT_MAX, INT_MIN, &mark));
        for (size_t i = 0; i < set->count; i++) {
            const PromptMark *m = &set->marks[i];
            CHECK(prompt_mark_find(prompt_mark_sets, set->cart, m->language, m->string, &mark));
            CHECK(mark.from >= 0 && mark.to >= mark.from && mark.word_to >= mark.word_from);
        }
    }
}

static void load_pack(void) {
    MoTechVfs *vfs = motech_vfs_create();
    CHECK(vfs != nullptr);
    motech_vfs_set_fs(vfs, motech_fs_posix());
    CHECK(motech_vfs_add_layer(vfs, "ui", UI_ASSET_DIR) == MOTECH_OK);
    CHECK(SteelPack_Load(vfs) == MOTECH_OK);
    motech_vfs_destroy(vfs);
}

static void check_cap(const SteelCap *cap) {
    int w = 0, h = 0;
    steel_cap_size(cap, &w, &h);
    CHECK(w > 0 && h == STEEL_CAP_H);
    CHECK(memchr(cap->code, 0, sizeof cap->code) && memchr(cap->icon, 0, sizeof cap->icon));
}

static void check_steel_caps(void) {
    load_pack();
    static char huge[HUGE_TEXT + 1];
    memset(huge, 'w', HUGE_TEXT);
    SteelCap cap;
    steel_cap_blank(nullptr, &cap);
    CHECK(!strcmp(cap.code, "?"));
    steel_cap_blank("", &cap);
    CHECK(!strcmp(cap.code, "?"));
    steel_cap_blank("\x01\x02\x1b\x80\xff\x7f", &cap);
    CHECK(!strcmp(cap.code, "?????"));
    steel_cap_blank(huge, &cap);
    CHECK(!strcmp(cap.code, "WWWWW"));
    check_cap(&cap);
    steel_cap_blank("x", nullptr);

    static const int codes[] = {INT_MIN, -1, 0, 3, 116, 232, INT_MAX};
    for (size_t i = 0; i < COUNT(codes); i++) {
        CHECK(steel_cap_for_key(codes[i], &cap) == 0);
        check_cap(&cap);
        CHECK(steel_cap_for_mouse_button(codes[i], &cap) >= 0);
        check_cap(&cap);
        for (int family = -1; family <= INPUT_FAMILY_COUNT; family++) {
            CHECK(steel_cap_for_pad_button((InputFamily)hostile(family), codes[i], &cap) >= 0);
            check_cap(&cap);
            CHECK(steel_cap_for_pad_axis((InputFamily)hostile(family), codes[i], codes[i], &cap) >=
                  0);
            check_cap(&cap);
        }
    }
    CHECK(steel_cap_for_key(4, nullptr) == -1);
    CHECK(steel_cap_for_key_name(nullptr, &cap) == -1 && steel_cap_for_key_name("", &cap) == -1);
    CHECK(steel_cap_for_key_name(huge, &cap) == 0 && !strcmp(cap.code, "WWWWW"));
    CHECK(steel_cap_for_binding(nullptr, &cap) == -1 && steel_cap_for_binding("", &cap) == -1);
    CHECK(steel_cap_for_binding("pad0", &cap) == 1 && !strcmp(cap.icon, "xbox_a"));
    static const char *const odd[] = {"pad",   "pad-1",         "pad 1",
                                      "pad26", "pad4294967296", "pad18446744073709551616"};
    for (size_t i = 0; i < COUNT(odd); i++) {
        CHECK(steel_cap_for_binding(odd[i], &cap) == 0);
        check_cap(&cap);
    }

    static const char *const keys[] = {
        "", "cap", "cap/", "cap/=", "cap/=SIXSIX", "cap/no_such_icon", "Cap/kb_enter", "cap/\x01"};
    for (size_t i = 0; i < COUNT(keys); i++)
        CHECK(steel_cap_from_key(keys[i], &cap) == -1);
    char key[STEEL_CAP_KEY_MAX];
    const SteelCap bare = {0};
    CHECK(steel_cap_key(&bare, key) == -1 && steel_cap_key(nullptr, key) == -1);
    CHECK(!steel_icon_exists(nullptr) && !steel_icon_exists("") && !steel_icon_exists(huge));

    enum { STRIDE = STEEL_CAP_MAX_W, PIXELS = STRIDE * STEEL_CAP_H * 4 };
    static uint8_t picture[PIXELS];
    static const uint8_t untouched[PIXELS];
    steel_cap_blank("WWWWW", &cap);
    steel_cap_render(&cap, picture, STRIDE, 0);
    steel_cap_render(&cap, picture, STRIDE, INT_MIN);
    steel_cap_render(&cap, picture, STRIDE, INT_MAX);
    steel_cap_render(&cap, picture, 1, 1);
    steel_cap_render(&cap, picture, -STRIDE, 1);
    CHECK(!memcmp(picture, untouched, sizeof picture));
    steel_cap_render(&cap, picture, STRIDE, 1);
    CHECK(memcmp(picture, untouched, sizeof picture) != 0);

    const MoTechColor white = {255, 255, 255, 255};
    const MoTechRect refused[] = {{0, 0, 0, 0}, {0, 0, -1, 1}, {NAN, 0, 1, 1}, {0, 0, INFINITY, 1}};
    g_quads = 0;
    for (size_t i = 0; i < COUNT(refused); i++)
        CHECK(steel_cap_emit(&cap, &k_renderer, refused[i], white) == MOTECH_ERR_INVALID);
    CHECK(steel_cap_emit(&bare, &k_renderer, (MoTechRect){0, 0, 1, 1}, white) ==
              MOTECH_ERR_INVALID &&
          g_quads == 0);
    CHECK(steel_cap_emit(&cap, &k_renderer, (MoTechRect){0, 0, 1, 1}, white) == MOTECH_OK &&
          g_quads == 1);
    CHECK(g_last.dst.w <= 1.0f && g_last.dst.h <= 1.0f);
    SteelPack_Unload();
}

static const MwuiNode k_rows[] = {
    {.kind = MWUI_BUTTON, .id = 1, .text_key = "=A"},
    {.kind = MWUI_SLIDER, .id = 2, .text_key = "=B"},
    {.kind = MWUI_CHOICE, .id = 3, .text_key = "=C"},
    {.kind = MWUI_BUTTON, .id = 4, .text_key = "=D", .disabled = 1},
};
static const MwuiNode k_panel = {.kind = MWUI_PANEL, MWUI_CHILDREN(k_rows)};
static const MwuiNode k_root = {.kind = MWUI_VBOX, .children = &k_panel, .child_count = 1};

enum { BOXES = 8, NODES = 6 };

static void check_layout_view(const MwuiTheme *theme, float width, float height) {
    MwuiBox boxes[BOXES];
    const MwuiRect view = {0.0f, 0.0f, width, height};
    CHECK(mwui_layout(&k_root, theme, view, height / theme->design_h, boxes, BOXES) == NODES);
    for (int i = 0; i < NODES; i++) {
        const MwuiRect r = boxes[i].rect;
        CHECK(r.x0 >= -0.01f && r.y0 >= -0.01f && r.x1 <= width + 0.01f && r.y1 <= height + 0.01f);
        CHECK(r.x1 >= r.x0 - 0.01f && r.y1 >= r.y0 - 0.01f);
    }
    MwuiNav nav = {0};
    mwui_nav_init(&nav, boxes, NODES);
    CHECK(nav.focus == 1);
    CHECK(mwui_nav_input(&nav, boxes, NODES, MWUI_IN_UP, 0, 0).kind == MWUI_ACT_NONE &&
          nav.focus == 1);
    CHECK(mwui_nav_input(&nav, boxes, NODES, (MwuiInput)hostile(-1), 0, 0).kind == MWUI_ACT_NONE);
    CHECK(mwui_nav_input(&nav, boxes, NODES, (MwuiInput)hostile(INT_MAX), 0, 0).kind ==
          MWUI_ACT_NONE);
    CHECK(mwui_nav_input(&nav, boxes, NODES, MWUI_IN_POINTER_PRESS, NAN, NAN).kind ==
          MWUI_ACT_NONE);
    CHECK(mwui_nav_input(&nav, boxes, NODES, MWUI_IN_POINTER_PRESS, -1.0f, -1.0f).kind ==
          MWUI_ACT_NONE);
    nav.focus = INT_MAX; /* a row that left the tree */
    CHECK(mwui_nav_input(&nav, boxes, NODES, MWUI_IN_ACCEPT, 0, 0).id == 1);
    CHECK(mwui_focus_step(boxes, NODES, -7, MWUI_DIR_DOWN) == 1);
}

static void check_menu(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    for (size_t v = 0; v < COUNT(k_views); v++)
        check_layout_view(theme, k_views[v][0], k_views[v][1]);

    MwuiBox boxes[BOXES];
    const MwuiRect view = {0, 0, 426, 240};
    const MwuiRect refused[] = {{0, 0, 0, 0}, {10, 10, 0, 0}, {NAN, 0, 1, 1}, {0, 0, INFINITY, 1}};
    for (size_t i = 0; i < COUNT(refused); i++)
        CHECK(mwui_layout(&k_root, theme, refused[i], 1.0f, boxes, BOXES) == -1);
    static const float scales[] = {0.0f, -1.0f, NAN, INFINITY};
    float w = 0, h = 0;
    for (size_t i = 0; i < COUNT(scales); i++) {
        CHECK(mwui_layout(&k_root, theme, view, scales[i], boxes, BOXES) == -1);
        CHECK(!mwui_measure(&k_root, theme, scales[i], &w, &h));
    }
    CHECK(mwui_layout(&k_root, theme, view, 1.0f, boxes, NODES - 1) == -1);
    CHECK(mwui_layout(&k_root, theme, view, 1.0f, boxes, INT_MIN) == -1);

    static MwuiNode deep[40];
    for (size_t i = 0; i + 1 < COUNT(deep); i++)
        deep[i] = (MwuiNode){.kind = MWUI_VBOX, .children = &deep[i + 1], .child_count = 1};
    static MwuiBox many[MWUI_HIT_MAX_BOXES];
    CHECK(mwui_layout(deep, theme, view, 1.0f, many, MWUI_HIT_MAX_BOXES) == -1);
    static const MwuiNode wide[129];
    const MwuiNode crowded = {.kind = MWUI_VBOX, MWUI_CHILDREN(wide)};
    CHECK(mwui_layout(&crowded, theme, view, 1.0f, many, MWUI_HIT_MAX_BOXES) == -1);
    const MwuiNode no_columns = {.kind = MWUI_GRID, MWUI_CHILDREN(k_rows)};
    const MwuiNode stray_columns = {.kind = MWUI_VBOX, .columns = 2};
    CHECK(mwui_layout(&no_columns, theme, view, 1.0f, many, MWUI_HIT_MAX_BOXES) == -1);
    CHECK(mwui_layout(&stray_columns, theme, view, 1.0f, many, MWUI_HIT_MAX_BOXES) == -1);

    CHECK(mwui_nav_input(nullptr, boxes, 1, MWUI_IN_ACCEPT, 0, 0).kind == MWUI_ACT_NONE);
    MwuiNav nav = {0};
    CHECK(mwui_nav_input(&nav, boxes, 0, MWUI_IN_ACCEPT, 0, 0).kind == MWUI_ACT_NONE);
    CHECK(mwui_nav_input(&nav, boxes, -1, MWUI_IN_ACCEPT, 0, 0).kind == MWUI_ACT_NONE);
    MwuiAction action = {.kind = MWUI_ACT_BACK};
    MoTechPointerEvent event;
    memset(&event, 0, sizeof event);
    CHECK(mwui_nav_pointer(&nav, many, MWUI_POINTER_MAX_BOXES + 1, theme, 1.0f, &event, &action) ==
          MOTECH_ERR_INVALID);
    CHECK(action.kind == MWUI_ACT_NONE);
    CHECK(mwui_hit(nullptr, 0, 0, 0) == 0 && mwui_focus_first(nullptr, 5) == 0 &&
          mwui_nav_take_events(nullptr) == 0);
}

static void check_theme(void) {
    const MwuiTheme *theme = mwui_theme_shared();
    static const int ids[] = {INT_MIN, -1, MWUI_SKIN_NONE, MWUI_SKIN_COUNT, INT_MAX};
    for (size_t i = 0; i < COUNT(ids); i++)
        CHECK(mwui_theme_skin(theme, (MwuiSkin)hostile(ids[i])) == nullptr);
    CHECK(mwui_theme_skin(nullptr, MWUI_SKIN_PANEL) == nullptr &&
          mwui_node_skin(nullptr) == MWUI_SKIN_NONE);
    CHECK(mwui_theme_audit(theme, nullptr, 0) == 0);

    static const MwuiTheme blank;
    char report[16];
    memset(report, 'x', sizeof report);
    const int defects = mwui_theme_audit(&blank, report, 1);
    CHECK(defects > 10 && report[0] == '\0' && report[1] == 'x');
    CHECK(mwui_theme_audit(&blank, report, INT_MIN) == defects && report[1] == 'x');
    CHECK(mwui_theme_audit(&blank, report, (int)sizeof report) == defects);
    CHECK(strlen(report) == sizeof report - 1);
    CHECK(mwui_theme_audit(nullptr, report, (int)sizeof report) == 1);
}

static void check_grade_and_filter(void) {
    menu_grade_rgb(nullptr);
    menu_grade_image(nullptr, 100);
    menu_shadow_image(nullptr);
    uint8_t pixels[12] = {0, 0, 0, 7, 255, 255, 255, 0, 128, 128, 128, 255};
    menu_grade_image(pixels, 0);
    menu_grade_image(pixels, SIZE_MAX);
    CHECK(pixels[8] == 128);
    menu_grade_image(pixels, 3);
    CHECK(pixels[0] == 0 && pixels[2] == 0 && pixels[3] == 7 && pixels[4] == 255 &&
          pixels[6] == 255);
    CHECK(pixels[7] == 0 && pixels[8] == pixels[9] && pixels[9] == pixels[10] && pixels[11] == 255);

    const float least = 1.0f - (float)MENU_SHADOW_STRENGTH / 100.0f - 0.0001f;
    static const float sizes[][2] = {{0, 0}, {1, 1}, {1337, 777}, {419, 1999}};
    for (size_t i = 0; i < COUNT(sizes); i++) {
        const float w = sizes[i][0], h = sizes[i][1];
        const float at[] = {-1.0e30f, 0.0f, w * 0.5f, w, 1.0e30f};
        for (size_t x = 0; x < COUNT(at); x++) {
            const float light = menu_shadow_light(at[x], h * 0.5f, w, h);
            CHECK(light >= least && light <= 1.0f);
        }
        CHECK(fabsf(menu_shadow_light(0, 0, w, h) - menu_shadow_light(w, h, w, h)) < 0.001f);
    }
    CHECK(menu_shadow_light(NAN, 0, 10, 10) == 1.0f &&
          menu_shadow_light(0, 0, INFINITY, 10) == 1.0f);

    static const int modes[] = {INT_MIN, -1, 2, INT_MAX};
    for (size_t i = 0; i < COUNT(modes); i++) {
        UI_FilterSet(UI_FILTER_SHARP);
        CHECK(!UI_FilterLinear());
        UI_FilterSet(modes[i]);
        CHECK(UI_FilterGet() == UI_FILTER_SMOOTH && UI_FilterLinear());
    }
}

static void check_screens(void) {
    static const int owners[] = {INT_MIN, -1, 0, INT_MAX};
    for (size_t i = 0; i < COUNT(owners); i++) {
        CHECK(UI_ScreenOpen(owners[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(UI_ScreenClose(owners[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(UI_ScreenRefresh(owners[i]) == MOTECH_ERR_NOT_FOUND);
        CHECK(UI_ScreenCut(owners[i], UI_CUT_SETTLED) == MOTECH_ERR_NOT_FOUND);
    }
    static const int layers[] = {INT_MIN, -1, UI_LAYER_COUNT, INT_MAX};
    for (size_t i = 0; i < COUNT(layers); i++)
        CHECK(UI_ScreenTop(layers[i]) == -1);
    CHECK(UI_ScreenCut(1, (UI_CutHow)hostile(99)) == MOTECH_ERR_INVALID);
    CHECK(UI_ScreenRegister(nullptr) == MOTECH_ERR_INVALID);
    CHECK(UI_ScreenInput(MWUI_IN_ACCEPT, -1, 0, 0) == MOTECH_ERR_INVALID);
    CHECK(UI_ScreenInput(MWUI_IN_ACCEPT, 0, NAN, 0) == MOTECH_ERR_INVALID);
    CHECK(UI_ScreenInput(MWUI_IN_ACCEPT, INT_MAX, 0, 0) == MOTECH_ERR_NOT_FOUND);
    CHECK(UI_ScreenTick(nullptr) == MOTECH_ERR_INVALID);
    CHECK(UI_ScreenPointer(nullptr, 0, 0) == MOTECH_ERR_NOT_FOUND);
}

int main(void) {
    check_fade();
    check_transition();
    check_name_entry();
    check_font_metrics();
    check_text();
    check_prompt_marks();
    check_steel_caps();
    check_menu();
    check_theme();
    check_grade_and_filter();
    check_screens();
    return 0;
}
