/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_console_and_cursor_edges.c
 * @brief Edges of the console view, the menu cursor, the console frame and the console page parts: long and control byte
 *        lines, a wrapped log, odd window sizes and frame rates, pointers that are negative or no number, and loadouts
 *        outside their tables.
 */
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_arsenal.h"
#include "test_check.h"
#include "test_matrix.h"
#include "ui/screens/console_frame.h"
#include "ui/weapon_icon.h"
#include "ui/screens/console_page.h"
#include "ui/tests/fake_cursors.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_console.h"
#include "ui/ui_cursor.h"
#include "../test_text.h"
#include "../source_tree.h"

enum { CELL_W = 9, CELL_H = 16, DESIGN_H = 240, TEXT_MAX = 16384, BOXES_MAX = 128 };

typedef struct Drawn {
    int slices, quads;
    size_t length;
    char text[TEXT_MAX]; /* every inked letter in draw order */
    MoTechQuad last;
} Drawn;

static Drawn s_drawn;
static uint8_t s_font[(UI_FONT_COLUMNS * CELL_W) * (UI_FONT_ROWS * CELL_H) * 4];

static int record_quad(void *self, const MoTechQuad *quad)
{
    Drawn *drawn = self;
    ++drawn->quads;
    drawn->last = *quad;
    enum { PITCH_W = CELL_W + 2 * UI_FONT_GUTTER, PITCH_H = CELL_H + 2 * UI_FONT_GUTTER };
    /* The assets draw from a copy of the font with a gutter around each cell. */
    const bool font = quad->image && quad->image->width == UI_FONT_COLUMNS * PITCH_W &&
                      quad->image->height == UI_FONT_ROWS * PITCH_H;
    if (font && drawn->length + 1 < TEXT_MAX) {
        const unsigned column = (unsigned)quad->src.x / PITCH_W, row = (unsigned)quad->src.y / PITCH_H;
        const char letter = (char)(UI_FONT_FIRST + row * UI_FONT_COLUMNS + column);
        if (letter != ' ')
            drawn->text[drawn->length++] = letter;
    }
    return MOTECH_OK;
}

static int record_slice(void *self, const MoTech9Slice *slice)
{
    (void)slice;
    ++((Drawn *)self)->slices;
    return MOTECH_OK;
}

static int ok_begin(void *self, uint32_t width, uint32_t height)
{
    (void)self, (void)width, (void)height;
    return MOTECH_OK;
}

static int ok_clear(void *self, MoTechColor color)
{
    (void)self, (void)color;
    return MOTECH_OK;
}

static int ok_view(void *self, MoTechViewport viewport)
{
    (void)self, (void)viewport;
    return MOTECH_OK;
}

static int ok_camera(void *self, const MoTechCamera *camera)
{
    (void)self, (void)camera;
    return MOTECH_OK;
}

static int ok_mesh(void *self, const MoTechMesh *mesh)
{
    (void)self, (void)mesh;
    return MOTECH_OK;
}

static int ok_end(void *self)
{
    (void)self;
    return MOTECH_OK;
}

static int ok_read(void *self, uint8_t *out, size_t capacity, uint32_t *width, uint32_t *height)
{
    (void)self, (void)out, (void)capacity, (void)width, (void)height;
    return MOTECH_OK;
}

static const MoTechRendererApi k_api = {&s_drawn, ok_begin, ok_clear, ok_view, ok_camera, record_quad,
                                        record_slice, ok_mesh, ok_end, ok_read, ok_end};

/* ---- the console view -------------------------------------------------------------------------------------------- */

/** Draws the console into a cleared record. */
static void show(const UI_Assets *assets, const MoTechConsole *console, float width, float height, const char *what)
{
    s_drawn = (Drawn){0};
    Test_Check(UI_ConsoleEmit(assets, &k_api, console, width, height, DESIGN_H) == MOTECH_OK, what);
}

/** Tells whether the console ended with its caret: the flat rectangle drawn over the prompt row. */
static bool caret_drawn_last(void)
{
    return s_drawn.quads > 0 && s_drawn.last.image == nullptr;
}

/** Tells whether the inked letters end with the given ones. */
static bool text_ends(const char *end)
{
    const size_t length = strlen(s_drawn.text), tail = strlen(end);
    return length >= tail && strcmp(s_drawn.text + length - tail, end) == 0;
}

static UI_Assets *fixture_assets(void)
{
    static uint8_t pixel[4] = {200, 200, 200, 200};
    static uint8_t *skin_px[MWUI_SKIN_COUNT];
    static MoTechImage skins[MWUI_SKIN_COUNT];
    static const MoTechImage atlas = {UI_FONT_COLUMNS * CELL_W, UI_FONT_ROWS * CELL_H, s_font};
    memset(s_font, 255, sizeof s_font);
    for (int i = MWUI_SKIN_NONE + 1; i < MWUI_SKIN_COUNT; i++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(mwui_theme_shared(), (MwuiSkin)i);
        skin_px[i] = calloc((size_t)spec->width * (size_t)spec->height, 4);
        Test_Check(skin_px[i] != nullptr, "skin pixels");
        skins[i] = (MoTechImage){(uint32_t)spec->width, (uint32_t)spec->height, skin_px[i]};
    }
    UI_FontMetrics metrics;
    ui_test_metrics_fill(&metrics, CELL_W, CELL_H);
    const MoTechImage *const banks[UI_TEST_FONT_BANKS] = {&atlas, &atlas, &atlas};
    const MoTechImage art[UI_ART_COUNT] = {{1, 1, pixel}, {1, 1, pixel}};
    UI_Assets *assets = nullptr;
    Test_Check(UI_AssetsBorrow(skins, banks, &metrics, art, &assets) == MOTECH_OK, "assets wrap the fixture");
    return assets;
}

static void check_console_refusals(const UI_Assets *assets, const MoTechConsole *console)
{
    s_drawn = (Drawn){0};
    Test_Check(UI_ConsoleEmit(nullptr, &k_api, console, 640, 480, DESIGN_H) == MOTECH_ERR_INVALID &&
                   UI_ConsoleEmit(assets, nullptr, console, 640, 480, DESIGN_H) == MOTECH_ERR_INVALID &&
                   UI_ConsoleEmit(assets, &k_api, nullptr, 640, 480, DESIGN_H) == MOTECH_ERR_INVALID,
               "a missing argument is refused");
    MoTechRendererApi partial = k_api;
    partial.draw_9slice = nullptr;
    Test_Check(UI_ConsoleEmit(assets, &partial, console, 640, 480, DESIGN_H) == MOTECH_ERR_INVALID,
               "a renderer with a hole is refused");
    Test_Check(UI_ConsoleEmit(assets, &k_api, console, -0.0f, 480, DESIGN_H) == MOTECH_ERR_INVALID &&
                   UI_ConsoleEmit(assets, &k_api, console, 640, 480, -0.0f) == MOTECH_ERR_INVALID,
               "negative zero is no size, even while closed");
    Test_Check(s_drawn.quads == 0 && s_drawn.slices == 0, "a refusal draws nothing");
}

static void check_command_lines(const UI_Assets *assets, MoTechConsole *console)
{
    show(assets, console, 1920, 1080, "an empty console draws");
    Test_Check(s_drawn.slices == 1 && strcmp(s_drawn.text, ">") == 0 && caret_drawn_last(),
               "an empty line is the prompt and the caret");

    motech_console_input_text(console, nullptr);
    motech_console_input_text(console, "");
    motech_console_input_backspace(console);
    show(assets, console, 1920, 1080, "nothing typed draws");
    Test_Check(strcmp(s_drawn.text, ">") == 0 && caret_drawn_last(), "nothing typed leaves the prompt alone");

    motech_console_input_text(console, "a\x01\t\n\x1b\x7f\x80\xff");
    motech_console_input_text(console, "z");
    show(assets, console, 1920, 1080, "control bytes draw");
    Test_Check(strlen(s_drawn.text) > 3 && strchr(s_drawn.text, '?') != nullptr && text_ends("Z") &&
                   strncmp(s_drawn.text, ">A", 2) == 0 && caret_drawn_last(),
               "a byte with no glyph shows as a question mark between its neighbours");
    for (int i = 0; i < 16; i++)
        motech_console_input_backspace(console);

    static char longest[1000];
    memset(longest, 'W', sizeof longest - 1);
    motech_console_input_text(console, longest);
    motech_console_input_text(console, "TAIL");
    Test_Check(strlen(motech_console_input_line(console)) == MOTECH_CONSOLE_LINE_MAX - 1, "the line stops at its limit");
    for (int i = 0; i < 4; i++)
        motech_console_input_backspace(console);
    motech_console_input_text(console, "TAIL");
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        const TestMatrixSize *size = &test_matrix_sizes[s];
        show(assets, console, (float)size->width, (float)size->height, size->label);
        Test_Check(s_drawn.slices == 1, size->label);
        Test_Check(text_ends("TAIL") && caret_drawn_last(), "a cut line keeps its caret");
    }
    show(assets, console, 1920, 1080, "the longest line draws");
    Test_Check(strncmp(s_drawn.text, ">W", 2) == 0 && text_ends("WTAIL") &&
                   strlen(s_drawn.text) < MOTECH_CONSOLE_LINE_MAX - 1,
               "a line wider than the drawer keeps its end");
    for (size_t i = 0; i < MOTECH_CONSOLE_LINE_MAX; i++)
        motech_console_input_backspace(console);
    Test_Check(motech_console_input_line(console)[0] == '\0', "backspace empties the line and stops there");
}

static void check_scrollback(const UI_Assets *assets, MoTechConsole *console)
{
    motech_console_log_clear(console);
    motech_console_print(console, "OLDEST");
    for (size_t i = 1; i < MOTECH_CONSOLE_LOG_LINES; i++)
        motech_console_print(console, "MID");
    Test_Check(motech_console_log_count(console) == MOTECH_CONSOLE_LOG_LINES &&
                   strcmp(motech_console_log_line(console, 0), "OLDEST") == 0,
               "a full log still holds its first line");
    motech_console_print(console, "NEWEST");
    Test_Check(motech_console_log_count(console) == MOTECH_CONSOLE_LOG_LINES &&
                   strcmp(motech_console_log_line(console, 0), "MID") == 0,
               "one line more drops the oldest");
    show(assets, console, 1920, 1080, "a wrapped log draws");
    Test_Check(strncmp(s_drawn.text, "NEWESTMID", 9) == 0 && text_ends("MID>"),
               "the newest line stands nearest the prompt");
    Test_Check(strstr(s_drawn.text, "OLDEST") == nullptr && s_drawn.length < 240,
               "only the rows of the drawer are drawn");
    for (int i = 0; i < 1000; i++)
        motech_console_print(console, "");
    show(assets, console, 1920, 1080, "empty lines draw");
    Test_Check(strcmp(s_drawn.text, ">") == 0 && caret_drawn_last(), "empty lines ink nothing");

    static char filler[3900], wide[4000];
    memset(filler, 'Q', sizeof filler - 1);
    Test_Text(wide, sizeof wide, "HEAD%sFOOT", filler);
    motech_console_log_clear(console);
    motech_console_print(console, wide);
    show(assets, console, 1337, 777, "an overlong log line draws");
    Test_Check(strstr(s_drawn.text, "QFOOT") != nullptr && strstr(s_drawn.text, "HEAD") == nullptr,
               "an overlong log line wraps and its end stays in view");
    motech_console_log_clear(console);
}

static void check_console(const UI_Assets *assets)
{
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(console != nullptr, "a console");
    check_console_refusals(assets, console);
    motech_console_set_open(console, true);
    check_command_lines(assets, console);
    check_scrollback(assets, console);
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
}

/* ---- the cursor -------------------------------------------------------------------------------------------------- */

static void check_cursor_unloaded(MoTechVfs *empty)
{
    UI_CursorUnload();
    UI_CursorUnload();
    bool reloaded = true;
    Test_Check(UI_CursorSync(&reloaded) == MOTECH_ERR_CONTRACT && !reloaded && UI_CursorImages(UI_CURSOR_PLASMA) == nullptr,
               "nothing is loaded");
    Test_Check(UI_CursorLoad(nullptr) == MOTECH_ERR_INVALID, "no VFS is refused");
    Test_Check(UI_CursorLoad(empty) == MOTECH_ERR_NOT_FOUND && UI_CursorImages(UI_CURSOR_PLASMA) == nullptr,
               "an empty pack has no cursor and there is no default");
    UI_CursorPointerSet(NAN, NAN, false, false);
    Test_Check(UI_CursorApply(NAN, true) == MOTECH_OK, "an absent pointer is checked before anything");
    UI_CursorPointerSet(1.0f, 1.0f, true, false);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_CONTRACT, "a pointer needs a bound registry");
}

static void check_cursor_positions(void)
{
    static const float points[] = {-1.0e9f, -640.0f, -0.6f, 0.0f, 0.5f, 1.0e9f};
    UI_CursorPictureSet(480.0f);
    for (size_t i = 0; i < sizeof points / sizeof points[0]; i++) {
        UI_CursorPointerSet(points[i], points[i], true, false);
        float x = 0.0f, y = 0.0f;
        Test_Check(UI_CursorPointerGet(&x, &y) && x == points[i] && y == points[i], "the pointer reads back");
        Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursor_shown()->side == 32,
                   "the system places a hardware cursor wherever the pointer is");
    }
    UI_CursorPointerSet(10.0f, 10.0f, true, false);
    static const float bad[] = {0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        UI_CursorPictureSet(bad[i]);
        Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_INVALID, "a picture height with no scale is refused");
        UI_CursorPictureSet(480.0f);
        Test_Check(UI_CursorApply(bad[i], false) == MOTECH_ERR_INVALID, "a design height with no scale is refused");
    }
    UI_CursorPictureSet(1.0e9f);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_INVALID, "a scale past the limit is refused");
}

/** Holds one second of hover changes at every rate: the cursors are made once and only swapped. */
static void check_cursor_rates(void)
{
    UI_CursorPictureSet(720.0f);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK, "the cursors are made");
    const int made = fake_cursors.created;
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; r++) {
        const unsigned hz = test_matrix_rates[r].hz;
        for (unsigned frame = 0; frame <= hz; frame++) {
            UI_CursorPointerSet((float)frame, (float)frame, true, false);
            bool reloaded = true;
            Test_Check(UI_CursorSync(&reloaded) == MOTECH_OK && !reloaded &&
                           UI_CursorApply(DESIGN_H, frame % 2u != 0) == MOTECH_OK && fake_cursor_shown()->side == 48,
                       test_matrix_rates[r].label);
        }
    }
    Test_Check(fake_cursors.created == made, "no frame makes a cursor again");
}

static void check_cursor(void)
{
    MoTechVfs *empty = motech_vfs_create();
    MoTechVfs *vfs = motech_vfs_create();
    Test_Check(empty && vfs, "two VFS");
    motech_vfs_set_fs(vfs, motech_fs_host());
    Test_Check(motech_vfs_add_layer(vfs, "ui", Test_SourcePath("code/assets/ui")) == MOTECH_OK, "the asset directory mounts");
    check_cursor_unloaded(empty);

    MoTechCvarRegistry *bare = motech_cvar_registry_create();
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(bare && cvars && motech_cvar_register(cvars, UI_CURSOR_CVAR, "0", 0), "the registries");
    Test_Check(UI_CursorLoad(vfs) == MOTECH_OK, "the shipped images load");
    Test_Check(UI_CursorLoad(empty) == MOTECH_ERR_NOT_FOUND && UI_CursorImages(UI_CURSOR_PLASMA) != nullptr &&
                   UI_CursorSync(nullptr) == MOTECH_OK,
               "a refused load keeps the images and their pack");
    UI_CursorBind(bare);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_ERR_CONTRACT, "a registry without the cvar is refused");
    UI_CursorBind(cvars);
    UI_CursorPictureSet(480.0f);
    Test_Check(UI_CursorApply(DESIGN_H, false) == MOTECH_OK && fake_cursor_shown() != nullptr,
               "bound and loaded is the custom cursor");

    float x = -3.0f, y = -3.0f;
    UI_CursorPointerSet(10.0f, 10.0f, true, true);
    Test_Check(!UI_CursorPointerGet(&x, &y) && x == -3.0f && y == -3.0f, "a captured pointer is not read");
    check_cursor_positions();
    check_cursor_rates();

    UI_CursorUnload();
    Test_Check(fake_cursor_shown() == nullptr && fake_cursors.destroyed == fake_cursors.created,
               "unload frees every cursor and leaves the system one");
    Test_Check(!UI_CursorPointerGet(&x, &y) && UI_CursorApply(DESIGN_H, false) == MOTECH_OK,
               "unload forgets the pointer");
    motech_cvar_registry_destroy(cvars);
    motech_cvar_registry_destroy(bare);
    motech_vfs_destroy(vfs);
    motech_vfs_destroy(empty);
}

/* ---- the console frame and page parts ---------------------------------------------------------------------------- */

/** True when a box of cells lies on the menu grid. */
static bool on_grid(MwuiCells cells)
{
    return cells.x >= 0.0f && cells.y >= 0.0f && cells.w > 0.0f && cells.h > 0.0f &&
           cells.x + cells.w <= (float)MWUI_PAGE_COLUMNS && cells.y + cells.h <= (float)MWUI_PAGE_ROWS;
}

static void check_page_parts(void)
{
    static const MwuiNode parts[] = {PAGE_SETUP_GLASS, PAGE_SETUP_LEFT("strap"), PAGE_CONSOLE_BAR, SIDE_WINDOW_ARENA(7),
                                     SIDE_WINDOW_SHUTTER(0)};
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++) {
        /* The narrow bar is the one part the cartridge hangs past the right edge. */
        const bool bar = parts[i].text_key != nullptr && strcmp(parts[i].text_key, UI_ART_CONSOLE_BAR) == 0;
        Test_Check(on_grid(parts[i].cells) != bar, "every part but the bar lies on the grid");
        for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
            const float w = (float)test_matrix_sizes[s].width, h = (float)test_matrix_sizes[s].height;
            const MwuiRect box = mwui_page_box((MwuiRect){0.0f, 0.0f, w, h}, parts[i].cells);
            Test_Check(box.x0 >= 0.0f && box.x0 < w && box.y0 >= 0.0f && box.y1 <= h && (box.x1 > w) == bar &&
                           box.x1 > box.x0 && box.y1 > box.y0,
                       test_matrix_sizes[s].label);
        }
    }
}

/* The nodes of a tile with no shape: its plate and its border. A slot with no item has its one steel plate. */
enum { BLANK_TILE = STEEL_PLATE_NODES + STEEL_BORDER_NODES };

static void check_rack(void)
{
    static const int badge[CONSOLE_FRAME_BADGES] = {0, 255, 256, -1, INT_MAX, 7};
    static const int counts[] = {INT_MIN, -1, 0, 1, CONSOLE_FRAME_BADGES, 99, INT_MAX};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        MwuiNode out[CONSOLE_RACK_NODES + 2] = {0};
        out[CONSOLE_RACK_NODES + 1].id = 42;
        const int items = counts[c] < 0 ? 0 : counts[c] > CONSOLE_FRAME_BADGES ? CONSOLE_FRAME_BADGES : counts[c];
        const int end = ConsoleFrame_Rack(out, 1, badge, counts[c]);
        Test_Check(end == 2 + items * BLANK_TILE + CONSOLE_FRAME_BADGES - items, "a tile for each item and a plate over every other slot");
        Test_Check(out[CONSOLE_RACK_NODES + 1].id == 42, "and writes no further");
        for (int i = 1; i < end; i++)
            Test_Check(on_grid(out[i].cells) && out[i].grow.x == 1.0f, "every part lies on the grid and moves with the bay");
    }
    static const int weapons[] = {169, WEAPON_ICON_WARHAMMER};
    MwuiNode out[CONSOLE_RACK_NODES] = {0};
    const int end = ConsoleFrame_Rack(out, 0, weapons, 2);
    int rifle = 0, hammer = 0;
    for (int i = 0; i < end; i++) {
        rifle += out[i].text_key && strcmp(out[i].text_key, "ink/ui/weapons/assault_rifle") == 0;
        hammer += out[i].text_key && strcmp(out[i].text_key, "ink/ui/weapons/base-warhammer") == 0;
    }
    Test_Check(rifle == 1 && hammer == 1, "a gun and the war hammer have their engraved shapes");
}

/** Lays a wrapped page out at every size and returns how many nodes its bays hold. */
static int check_wrapped(const MwuiNode *root)
{
    Test_Check(root && root->kind == MWUI_PAGE && root->child_count == 5, "a wrapped page is four layers and its strap");
    const MwuiNode *strap = &root->children[4];
    Test_Check(strap->child_count == 1 && strcmp(strap->children[0].text_key, UI_ART_CONSOLE_PLAIN_LEFT) == 0, "which is off, so it is plain steel");
    for (size_t s = 0; s < TEST_MATRIX_SIZE_COUNT; s++) {
        static MwuiBox boxes[BOXES_MAX];
        const MwuiRect view = {0.0f, 0.0f, (float)test_matrix_sizes[s].width, (float)test_matrix_sizes[s].height};
        Test_Check(mwui_layout(root, mwui_theme_shared(), view, view.y1 / (float)DESIGN_H, boxes, BOXES_MAX) > 0,
                   test_matrix_sizes[s].label);
    }
    return root->children[2].child_count;
}

static void check_frame(void)
{
    static const MwuiNode row[] = {{.kind = MWUI_BUTTON, .id = 1, .text_key = "row"}};
    static const MwuiNode panel = {.kind = MWUI_PANEL, MWUI_CHILDREN(row)};
    static const MwuiNode empty = {.kind = MWUI_PANEL};

    ConsoleFrame_Set(nullptr);
    Test_Check(!ConsoleFrame_Get()->up && ConsoleFrame_Get()->fighters == 0, "no frame is all clear");
    Test_Check(ConsoleFrame_Wrap(&panel) == &panel && ConsoleFrame_Wrap(nullptr) == nullptr,
               "without a console a page is itself");

    ConsoleFrame frame = {.up = true, .fighters = 1, .loadout = {.badges = -3}};
    ConsoleFrame_Set(&frame);
    frame.up = false;
    Test_Check(ConsoleFrame_Get()->up, "the frame is copied");
    Test_Check(ConsoleFrame_Wrap(nullptr) == nullptr, "no page stays no page");
    /* the window on the fighter, the rack beside it and the window on the arena */
    enum { BAYS = 2 + 1 + CONSOLE_FRAME_BADGES, FULL = 2 + 1 + CONSOLE_FRAME_BADGES * BLANK_TILE };
    Test_Check(check_wrapped(ConsoleFrame_Wrap(&panel)) == BAYS, "a frame with no badge keeps its plates");
    Test_Check(check_wrapped(ConsoleFrame_Wrap(&empty)) == BAYS, "a panel with no rows wraps");

    frame = (ConsoleFrame){.up = true, .fighters = 1, .loadout = {.badges = INT_MAX, .badge = {1, 2, 3, 4, 5}}};
    ConsoleFrame_Set(&frame);
    Test_Check(check_wrapped(ConsoleFrame_Wrap(&panel)) == FULL, "badges past the bay are not shown");

    frame.fighters = 2;
    ConsoleFrame_Set(&frame);
    Test_Check(check_wrapped(ConsoleFrame_Wrap(&panel)) == CONSOLE_PAIR_NODES + 1, "two fighters have a window and a number each, over the arena");
    static const int wrong[] = {INT_MIN, 0, CONSOLE_FRAME_FIGHTERS + 1};
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        frame.fighters = wrong[i];
        ConsoleFrame_Set(&frame);
        Test_Check(ConsoleFrame_Wrap(&panel) == nullptr, "a count of fighters with no bays is refused");
    }
    frame.fighters = 1;
    ConsoleFrame_Set(&frame);

    /* The console keeps 32 pages: the two above and thirty more. */
    static MwuiNode pages[31];
    const MwuiNode *first = ConsoleFrame_Wrap(&panel);
    for (size_t i = 0; i < 30; i++) {
        pages[i] = panel;
        Test_Check(ConsoleFrame_Wrap(&pages[i]) != nullptr, "a page within the limit wraps");
    }
    pages[30] = panel;
    Test_Check(ConsoleFrame_Wrap(&pages[30]) == nullptr, "a page past the limit is refused");
    Test_Check(ConsoleFrame_Wrap(&panel) == first && ConsoleFrame_Wrap(&pages[29]) != nullptr,
               "a page already kept wraps again");
    ConsoleFrame_Set(nullptr);
    Test_Check(ConsoleFrame_Wrap(&pages[30]) == &pages[30], "without a console the limit does not apply");
}

int main(void)
{
    UI_Assets *assets = fixture_assets();
    check_console(assets);
    check_cursor();
    check_page_parts();
    check_rack();
    check_frame();
    UI_AssetsFree(assets);
    return 0;
}
