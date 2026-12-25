/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The screen stack refuses an empty close and a ninth screen, a definition without a name is
 * refused, a menu tree solves in any window, and the dynamic menu label stays inside its buffer.
 * The real game library runs. SYSTEM holds only data. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHARED_DEBUGFIELD.H"
#include "MENU/MENU_BUILD_STATE.H"
#include "test_check.h"
#include "ui/ui_screen.h"

#include <math.h>
#include <string.h>

extern char *Menu_GetDynamicItemText(MenuBuildEntry *widget);

enum {
    FIRST_OWNER = 31000,
    LAYER_DEPTH = 8,
    SCREENS = LAYER_DEPTH + 1,
    ROWS = 3,
    BOXES = 16,
    LABEL_BYTES = 64
};

static const MwuiNode k_rows[ROWS] = {
    {.kind = MWUI_BUTTON, .id = 1, .text_key = "one"},
    {.kind = MWUI_BUTTON, .id = 2, .text_key = ""},
    {.kind = MWUI_BUTTON, .id = 3},
};
static const MwuiNode k_root = {.kind = MWUI_PANEL, .children = k_rows, .child_count = ROWS};

static const MwuiNode *build(void *state, int *focus_id) {
    (void)state;
    *focus_id = 1;
    return &k_root;
}

static const char *text(void *state, const char *key) {
    (void)state;
    return key;
}

static UI_ScreenDef screen(int owner, const char *name) {
    return (UI_ScreenDef){.owner = owner,
                          .backdrop = UI_BACKDROP_CLEAR,
                          .layer = UI_LAYER_MENU,
                          .name = name,
                          .build = build,
                          .text = text,
                          .type = &UI_SCREEN_MENU};
}

static void test_definitions(void) {
    char why[8];
    UI_ScreenDef def = screen(FIRST_OWNER + SCREENS, nullptr);

    Test_Check(UI_ScreenRegister(nullptr) == MOTECH_ERR_INVALID, "no definition is refused");
    Test_Check(UI_ScreenRegister(&def) == MOTECH_ERR_INVALID, "a null name is refused");
    def.name = "";
    Test_Check(UI_ScreenRegister(&def) == MOTECH_ERR_INVALID, "an empty name is refused");
    memset(why, 'x', sizeof why);
    Test_Check(UI_ScreenCheck(&def, why, sizeof why) == MOTECH_ERR_INVALID &&
                   strlen(why) == sizeof why - 1,
               "a long reason is cut to the buffer");
    why[0] = 'x';
    Test_Check(UI_ScreenCheck(&def, why, 0) == MOTECH_ERR_INVALID && why[0] == 'x',
               "no room writes no reason");
    def.name = "edge";
    def.layer = UI_LAYER_COUNT;
    Test_Check(UI_ScreenRegister(&def) == MOTECH_ERR_INVALID, "a layer past the last is refused");
    def.layer = -1;
    Test_Check(UI_ScreenRegister(&def) == MOTECH_ERR_INVALID, "a negative layer is refused");
}

static void test_stack(void) {
    static char long_name[4096];
    memset(long_name, 'n', sizeof long_name - 1);

    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == -1, "an empty layer has no top");
    Test_Check(UI_ScreenTop(-1) == -1 && UI_ScreenTop(UI_LAYER_COUNT) == -1,
               "a layer outside has no top");
    Test_Check(UI_ScreenClose(FIRST_OWNER) == MOTECH_ERR_NOT_FOUND,
               "closing on an empty stack is refused");
    Test_Check(UI_ScreenOpen(FIRST_OWNER) == MOTECH_ERR_NOT_FOUND,
               "an unregistered screen does not open");

    for (int i = 0; i < SCREENS; ++i) {
        const UI_ScreenDef def = screen(FIRST_OWNER + i, i == 0 ? long_name : "edge");
        Test_Check(UI_ScreenRegister(&def) == MOTECH_OK,
                   "the screen registers, however long its name");
        Test_Check(UI_ScreenRegister(&def) == MOTECH_ERR_EXISTS, "one owner registers once");
    }
    for (int i = 0; i < LAYER_DEPTH; ++i) {
        Test_Check(UI_ScreenOpen(FIRST_OWNER + i) == MOTECH_OK, "the layer takes eight screens");
    }
    Test_Check(UI_ScreenOpen(FIRST_OWNER + LAYER_DEPTH) == MOTECH_ERR_NOMEM,
               "a ninth screen is refused");
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == FIRST_OWNER + LAYER_DEPTH - 1,
               "a refused open leaves the top");
    Test_Check(UI_ScreenOpen(FIRST_OWNER) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == FIRST_OWNER,
               "a full layer still raises a screen it holds");
    Test_Check(UI_ScreenClose(FIRST_OWNER) == MOTECH_OK, "the raised screen closes");
    for (int i = LAYER_DEPTH - 1; i >= 1; --i) {
        Test_Check(UI_ScreenTop(UI_LAYER_MENU) == FIRST_OWNER + i, "screens leave in order");
        Test_Check(UI_ScreenClose(FIRST_OWNER + i) == MOTECH_OK, "each closes once");
        Test_Check(UI_ScreenClose(FIRST_OWNER + i) == MOTECH_ERR_NOT_FOUND, "and not twice");
    }
    Test_Check(UI_ScreenTop(UI_LAYER_MENU) == -1, "the layer ends empty");
}

static void test_viewports(void) {
    static const float windows[][2] = {{1.0f, 1.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}};
    static const float flat[][2] = {
        {0.0f, 1.0f}, {1.0f, 0.0f}, {-1.0f, 1.0f}, {NAN, 1.0f}, {1.0f, INFINITY}};
    const MwuiTheme *theme = mwui_theme_shared();
    MwuiBox boxes[BOXES];

    for (size_t w = 0; w < sizeof windows / sizeof windows[0]; ++w) {
        const MwuiRect view = {0.0f, 0.0f, windows[w][0], windows[w][1]};
        const int count = mwui_layout(&k_root, theme, view, 1.0f, boxes, BOXES);
        Test_Check(count == ROWS + 1, "every node gets a box");
        for (int b = 0; b < count; ++b) {
            const MwuiRect r = boxes[b].rect;
            Test_Check(isfinite(r.x0) && isfinite(r.y0) && isfinite(r.x1) && isfinite(r.y1),
                       "boxes are finite");
        }
    }
    for (size_t w = 0; w < sizeof flat / sizeof flat[0]; ++w) {
        const MwuiRect view = {0.0f, 0.0f, flat[w][0], flat[w][1]};
        Test_Check(mwui_layout(&k_root, theme, view, 1.0f, boxes, BOXES) == -1,
                   "a window with no area is refused");
    }
    const MwuiRect view = {0.0f, 0.0f, 1337.0f, 777.0f};
    Test_Check(mwui_layout(&k_root, theme, view, 0.0f, boxes, BOXES) == -1,
               "a zero scale is refused");
    Test_Check(mwui_layout(&k_root, theme, view, NAN, boxes, BOXES) == -1,
               "a scale that is no number is refused");
    Test_Check(mwui_layout(&k_root, theme, view, 1.0f, boxes, ROWS) == -1,
               "a short box list is refused");
}

static s32 g_number = -2147483647;

static void *number(void) {
    return &g_number;
}

static void *no_number(void) {
    return nullptr;
}

static void test_dynamic_label(void) {
    static char long_name[512];
    Shared_DebugField field = {.name = long_name, .type = 2, .scale = 1.0f, .get = number};
    MenuBuildEntry widget = {0};
    memset(long_name, 'L', sizeof long_name - 1);

    Test_Check(Menu_GetDynamicItemText(nullptr)[0] == '\0', "no widget has no label");
    Test_Check(Menu_GetDynamicItemText(&widget)[0] == '\0', "no field has no label");
    widget.resource = (intptr_t)&field;
    Test_Check(strlen(Menu_GetDynamicItemText(&widget)) == LABEL_BYTES - 1,
               "an overlong name is cut to the label");
    field.name = "";
    Test_Check(strlen(Menu_GetDynamicItemText(&widget)) < LABEL_BYTES,
               "an empty name still formats");
    field.name = nullptr;
    field.scale = 0.0f;
    Test_Check(strlen(Menu_GetDynamicItemText(&widget)) < LABEL_BYTES,
               "a zero scale stays inside the label");
    field.scale = 1.0e-30f;
    Test_Check(strlen(Menu_GetDynamicItemText(&widget)) < LABEL_BYTES,
               "a huge value stays inside the label");
    field.get = no_number;
    Test_Check(Menu_GetDynamicItemText(&widget)[0] == '\0', "no value has no label");
    field.get = nullptr;
    Test_Check(Menu_GetDynamicItemText(&widget)[0] == '\0', "no reader has no label");
}

int main(void) {
    test_definitions();
    test_stack();
    test_viewports();
    test_dynamic_label();
    puts("menu_and_system_edges: ok");
    return 0;
}
