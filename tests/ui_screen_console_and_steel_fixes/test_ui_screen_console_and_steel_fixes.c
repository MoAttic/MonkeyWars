/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the screen registry, console, cursor, fade, input, transition, steel cap and name
 * entry units: the steel cap pictures after a pack reload, a console whose geometry is no finite
 * number, UTF-8 on a blank cap, and the refusals and odd sizes and rates around them. */
#include "../test_menu_steps.h"
#include "game/include/PORT/MENU_SEAM.H"
#include "input/in_actions.h"
#include "motech/fs.h"
#include "motech/pack.h"
#include "test_check.h"
#include "test_matrix.h"
#include "ui/mwui_input.h"
#include "ui/menu_transition.h"
#include "ui/name_entry.h"
#include "ui/steel_caps.h"
#include "ui/steel_pack.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_assets.h"
#include "ui/ui_console.h"
#include "ui/ui_cursor.h"
#include "ui/ui_fade.h"
#include "ui/ui_screen.h"
#include "../source_tree.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int g_failures;

static void check(bool cond, const char *what) {
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++g_failures;
    }
}

int G_MenuAction(int owner, const MwuiAction *action) {
    (void)owner;
    (void)action;
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    (void)owner;
}

void G_MenuClosed(int owner) {
    (void)owner;
}

/* What the recording renderer saw. */
typedef struct {
    int draws;
    bool finite;
    float src_w;
} Seen;

static bool finite_rect(MoTechRect r) {
    return isfinite(r.x) && isfinite(r.y) && isfinite(r.w) && isfinite(r.h);
}

static int see_quad(void *self, const MoTechQuad *q) {
    Seen *s = self;
    ++s->draws;
    s->finite = s->finite && finite_rect(q->dst);
    s->src_w = q->src.w;
    return MOTECH_OK;
}

static int see_slice(void *self, const MoTech9Slice *q) {
    Seen *s = self;
    ++s->draws;
    s->finite = s->finite && finite_rect(q->dst) && isfinite(q->dst_border.left) &&
                isfinite(q->dst_border.top) && isfinite(q->dst_border.right) &&
                isfinite(q->dst_border.bottom);
    return MOTECH_OK;
}

static int ok_begin(void *s, uint32_t w, uint32_t h) {
    (void)s;
    (void)w;
    (void)h;
    return MOTECH_OK;
}
static int ok_clear(void *s, MoTechColor c) {
    (void)s;
    (void)c;
    return MOTECH_OK;
}
static int ok_view(void *s, MoTechViewport v) {
    (void)s;
    (void)v;
    return MOTECH_OK;
}
static int ok_cam(void *s, const MoTechCamera *c) {
    (void)s;
    (void)c;
    return MOTECH_OK;
}
static int ok_mesh(void *s, const MoTechMesh *m) {
    (void)s;
    (void)m;
    return MOTECH_OK;
}
static int ok_end(void *s) {
    (void)s;
    return MOTECH_OK;
}
static int ok_read(void *s, uint8_t *o, size_t c, uint32_t *w, uint32_t *h) {
    (void)s;
    (void)o;
    (void)c;
    (void)w;
    (void)h;
    return MOTECH_OK;
}
static int ok_reload(void *s) {
    (void)s;
    return MOTECH_OK;
}

static MoTechRendererApi renderer_of(Seen *seen) {
    return (MoTechRendererApi){seen,      ok_begin, ok_clear, ok_view, ok_cam,   see_quad,
                               see_slice, ok_mesh,  ok_end,   ok_read, ok_reload};
}

/* The text atlas.json reads as, or NULL for the committed file. */
static const char *g_atlas;

static int lent_read(void *self, const char *path, size_t max, void **data, size_t *size) {
    (void)self;
    static const char name[] = "data/ui/buttons/atlas.json";
    const size_t length = strlen(path);
    if (g_atlas && length >= sizeof name - 1 &&
        strcmp(path + length - (sizeof name - 1), name) == 0) {
        char *copy = strdup(g_atlas);
        if (!copy)
            return MOTECH_ERR_NOMEM;
        *data = copy;
        *size = strlen(copy);
        return MOTECH_OK;
    }
    const MoTechFs *real = motech_fs_host();
    return real->read(real->self, path, max, data, size);
}

static int load_pack(const char *atlas) {
    MoTechFs lent = *motech_fs_host();
    lent.read = lent_read;
    MoTechVfs *vfs = motech_vfs_create();
    motech_vfs_set_fs(vfs, &lent);
    g_atlas = atlas;
    int status = vfs ? motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) : MOTECH_ERR_NOMEM;
    if (status == MOTECH_OK)
        status = SteelPack_Load(vfs);
    motech_vfs_destroy(vfs);
    g_atlas = nullptr;
    return status;
}

/* A reloaded pack, as a mod switch loads one, must reach the caps the emitter already composed. */
static void emit_follows_a_reload(void) {
    const MoTechFs *fs = motech_fs_host();
    void *data = nullptr;
    size_t size = 0;
    Test_Check(fs->read(fs->self, Test_SourcePath("code/assets/ui/data/ui/buttons/atlas.json"), 1u << 20u, &data,
                        &size) == MOTECH_OK,
               "atlas.json reads");
    static const char to[] = "\"w\": 11";
    char *narrow = strndup(data, size);
    char *at = narrow ? strstr(narrow, "\"ps_touchpad\"") : nullptr;
    at = at ? strstr(at, "\"w\": ") : nullptr;
    Test_Check(at != nullptr, "the ps_touchpad record has a width");
    memcpy(at, to, sizeof to - 1); /* two digits, as the committed width has */

    Seen seen = {.finite = true};
    const MoTechRendererApi api = renderer_of(&seen);
    const MoTechRect box = {0.0f, 0.0f, 200.0f, 100.0f};
    const MoTechColor white = {255, 255, 255, 255};
    SteelCap cap;
    Test_Check(load_pack(nullptr) == MOTECH_OK && steel_cap_for_pad_button(INPUT_FAMILY_PS4, 20, &cap) == 1,
               "the pack loads");
    int w = 0;
    steel_cap_size(&cap, &w, nullptr);
    const float whole = (float)(w * STEEL_CAP_SHEET_SCALE);
    check(w > 11 && steel_cap_emit(&cap, &api, box, white) == MOTECH_OK && seen.src_w == whole, "the committed touchpad cap");
    check(load_pack(narrow) == MOTECH_OK, "the narrower pack loads");
    check(steel_cap_emit(&cap, &api, box, white) == MOTECH_OK && seen.src_w == 11.0f * STEEL_CAP_SHEET_SCALE,
          "a reloaded pack is what the emitter draws");
    check(load_pack(nullptr) == MOTECH_OK, "the committed pack loads again");
    check(steel_cap_emit(&cap, &api, box, white) == MOTECH_OK && seen.src_w == whole,
          "and the emitter follows it back");
    free(narrow);
    free(data);
}

/* One character the font lacks is one question mark, however many bytes it takes. */
static void blank_caps_count_characters(void) {
    SteelCap cap;
    steel_cap_blank("\xC3\xA6x", &cap);
    check(strcmp(cap.code, "?X") == 0, "a two byte letter is one character");
    steel_cap_blank("\xE2\x82\xAC\xF0\x9F\x8E\xAE"
                    "abcdefgh",
                    &cap);
    check(strcmp(cap.code, "??ABCDEFG") == 0, "nine characters are kept, not nine bytes");
    steel_cap_blank("\x80\x80", &cap);
    check(strcmp(cap.code, "??") == 0, "stray continuation bytes still show");
    steel_cap_blank("\x01\x7F", &cap);
    check(strcmp(cap.code, "??") == 0, "control characters are question marks");
    steel_cap_blank("", &cap);
    check(strcmp(cap.code, "?") == 0, "no text is one question mark");

    check(steel_cap_for_mouse_button(-2147483647 - 1, &cap) == 0,
          "an absurd mouse button is a blank cap");
    check(steel_cap_for_key(2147483647, &cap) == 0, "an absurd scancode is a blank cap");
    check(steel_cap_for_pad_axis(INPUT_FAMILY_COUNT, -2147483647 - 1, 0, &cap) == 0,
          "an absurd axis is a blank cap");
    check(steel_cap_for_binding("pad4294967296", &cap) == 0, "a pad number does not wrap");
    check(steel_cap_for_binding("", &cap) == -1, "no binding is no cap");
}

static void console_keeps_geometry_finite(void) {
    enum { CELL_W = 4, CELL_H = 8 };
    static uint8_t font_px[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, font_px};
    const MwuiTheme *theme = mwui_theme_shared();
    static uint8_t *px[MWUI_SKIN_COUNT];
    MoTechImage skins[MWUI_SKIN_COUNT] = {0};
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)i);
        px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        if (!px[i])
            abort();
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, px[i]};
    }
    static uint8_t rock_px[4], inset_px[4];
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, rock_px}, {1, 1, inset_px}};
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets");
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(console != nullptr, "a console");
    motech_console_set_open(console, true);
    motech_console_print(console, "A\tB \xC3\x89\x01");

    Seen seen = {.finite = true};
    const MoTechRendererApi api = renderer_of(&seen);
    check(UI_ConsoleEmit(assets, &api, console, 640, 480, FLT_TRUE_MIN) == MOTECH_ERR_INVALID &&
              seen.draws == 0,
          "a design height that scales past a float is refused");
    check(UI_ConsoleEmit(assets, &api, console, 640, FLT_MAX, 1.0f) == MOTECH_ERR_INVALID &&
              seen.draws == 0,
          "so is a target height that does");
    check(seen.finite, "no draw holds a number that is not finite");
    static const float sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i)
        check(UI_ConsoleEmit(assets, &api, console, sizes[i][0], sizes[i][1], 240) == MOTECH_OK &&
                  seen.finite,
              "odd sizes draw finite geometry");

    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
    UI_AssetsFree(assets);
    for (int i = 0; i < MWUI_SKIN_COUNT; i++)
        free(px[i]);
}

static void fade_transition_and_cursor(void) {
    static const unsigned rates[] = {1, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        MenuRun now;
        menu_run_init(&now, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT);
        Test_Check(menu_run_open(&now, MENU_SOUND_OPEN), "a run starts");
        for (int tick = 0; tick < STEPS_IN; ++tick) {
            (void)menu_run_step(&now, MENU_STEP);
            for (unsigned frame = 0; frame <= rates[r]; frame += rates[r] > 37 ? 41 : 1) {
                const double phase = (double)frame / (double)rates[r];
                const MenuScale rows = menu_run_view(&now, (1.0 - phase) * MENU_STEP).pose.rows;
                check(isfinite(rows.x) && isfinite(rows.y), "a moving panel is finite");
                check(UI_FadeAlphaAt(10, 200, phase) >= 10 && UI_FadeAlphaAt(10, 200, phase) <= 200,
                      "a blended veil stays between its ends");
            }
        }
        check(now.phase == MENU_PHASE_OPEN, "the opening ends");
    }
    check(UI_FadeAlphaAt(10, 200, NAN) == 10 && UI_FadeAlphaAt(10, 200, INFINITY) == 200,
          "a broken phase is clamped");

    float x = 0.0f, y = 0.0f;
    UI_CursorPointerSet(INFINITY, 1.0f, true, false);
    check(!UI_CursorPointerGet(&x, &y), "a point at infinity is no pointer");
    UI_CursorPointerSet(1.0f, 2.0f, true, false);
    check(!UI_CursorPointerGet(&x, nullptr) && UI_CursorPointerGet(&x, &y) && x == 1.0f &&
              y == 2.0f,
          "a pointer reads back");
    UI_CursorUnload();
    check(!UI_CursorPointerGet(&x, &y), "unload forgets the pointer");
}

static void input_and_name_entry(void) {
    MwuiNav nav = {0};
    check(mwui_nav_input(&nav, nullptr, 0, MWUI_IN_ACCEPT, 0, 0).kind == MWUI_ACT_NONE,
          "no tree takes no input");
    MoTechPointerEvent event = {.kind = MOTECH_POINTER_MOVE};
    check(mwui_nav_pointer(&nav, nullptr, 0, mwui_theme_shared(), 1.0f, &event, nullptr) ==
              MOTECH_ERR_INVALID,
          "a pointer with no answer is refused");

    name_entry_reset();
    name_entry_set_active(~0u);
    name_entry_tick(NAME_ENTRY_PLAYERS);
    check(!name_entry_screen_up() && !name_entry_offer(NAME_KEY_CHAR, 'a'),
          "no such keyboard player");
    name_entry_tick(3);
    check(!name_entry_offer(NAME_KEY_CHAR, 0xD9) && !name_entry_offer(NAME_KEY_CHAR, '\t') &&
              !name_entry_offer(99, 'a'),
          "only letters of a pak, digits and space type");
    int taken = 0;
    while (name_entry_offer(NAME_KEY_CHAR, 'a'))
        ++taken;
    NameKey key;
    check(!name_entry_take(NAME_ENTRY_PLAYERS, &key) && !name_entry_take(3, nullptr),
          "a bad take keeps the keys");
    int got = 0;
    while (name_entry_take(3, &key))
        ++got;
    check(taken > 0 && got == taken && key.ch == 'A', "every key taken comes out once");
    name_entry_reset();
}

static const MwuiNode k_rows[] = {{.kind = MWUI_BUTTON, .id = 1, .text_key = "a"}};
static const MwuiNode k_root = {.kind = MWUI_PANEL, .id = 2, MWUI_CHILDREN(k_rows)};

static const MwuiNode *build(void *state, int *focus) {
    (void)state;
    (void)focus;
    return &k_root;
}

static const char *echo(void *state, const char *key) {
    (void)state;
    return key;
}

static int ok_cue(uint32_t cue) {
    (void)cue;
    return MOTECH_OK;
}

static void screen_refusals(void) {
    UI_ScreenDef def = {
        .owner = 901, .layer = UI_LAYER_MENU, .name = "edge", .build = build, .text = echo,
        .type = &UI_SCREEN_MENU};
    char why[4] = "xyz";
    check(UI_ScreenCheck(nullptr, why, 0) == MOTECH_ERR_INVALID && strcmp(why, "xyz") == 0,
          "a zero capacity buffer is left alone");
    check(UI_ScreenRegister(&def) == MOTECH_OK && UI_ScreenRegister(&def) == MOTECH_ERR_EXISTS,
          "one owner once");
    check(UI_ScreenTop(-1) == -1 && UI_ScreenTop(UI_LAYER_COUNT) == -1, "no such layer is empty");
    check(UI_ScreenOpen(901) == MOTECH_OK && UI_ScreenOpen(901) == MOTECH_OK,
          "a screen opens twice");
    check(UI_ScreenInput(MWUI_IN_DOWN, -1, 0.0f, 0.0f) == MOTECH_ERR_INVALID &&
              UI_ScreenInput(MWUI_IN_DOWN, 0, NAN, 0.0f) == MOTECH_ERR_INVALID,
          "a broken input is refused");
    check(UI_ScreenClose(901) == MOTECH_OK && UI_ScreenClose(901) == MOTECH_ERR_NOT_FOUND,
          "and pops once");
    check(UI_ScreenStep(MENU_STEP, nullptr) == MOTECH_ERR_INVALID && UI_ScreenStep(MENU_STEP, ok_cue) == MOTECH_OK,
          "a tick needs its seam");
    UI_ScreenReset();
    check(UI_ScreenTop(UI_LAYER_MENU) == -1, "a reset leaves no screen");
}

int main(void) {
    ui_test_pack_load();
    emit_follows_a_reload();
    blank_caps_count_characters();
    console_keeps_geometry_finite();
    fade_transition_and_cursor();
    input_and_name_entry();
    screen_refusals();
    SteelPack_Unload();
    return g_failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
