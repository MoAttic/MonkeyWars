/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The EXPANSIONS page rebuilds after every action. The rebuild keeps the row the cursor stands on,
 * so Left and Right turn the active mod press after press. A focus of 0 or of a row the page does
 * not have starts on ADD ROM. */
#include <stdio.h>
#include <string.h>

#include "../../code/game/include/PORT/MENU_SEAM.H"
#include "../test_text.h"
#include "motech/pointer.h"
#include "motech/viewport.h"
#include "test_check.h"
#include "test_matrix.h"
#include "ui/mwui_theme.h"
#include "ui/screens/expansions_screen.h"
#include "ui/ui_screen.h"

/* The row ids of the page. */
enum { ROW_MOD = 1, ROW_ADD_ROM = 2, ROW_REFRESH = 3, ROW_BACK = 4 };

/** The fake mod list: index 0 is vanilla, and a count of 0 has no mod to turn to. */
typedef struct Mods {
    int count;
    int at;
    int turns;
    bool notice;
} Mods;

static Mods g_mods;
static uint64_t g_serial;

/**
 * Routes the action to the screen as the router of the game does.
 * @param owner the screen owner
 * @param action the solved action
 * @return the answer of the screen
 */
int G_MenuAction(int owner, const MwuiAction *action) {
    Test_Check(owner == EXPANSIONS_SCREEN_OWNER, "only the expansions page takes input");
    return Expansions_Action(action);
}

/**
 * Ignores a screen opening.
 * @param owner the screen owner
 */
void G_MenuOpened(int owner) {
    (void)owner;
}

/**
 * Ignores a screen closing.
 * @param owner the screen owner
 */
void G_MenuClosed(int owner) {
    (void)owner;
}

static void query(void *ctx, ExpansionsStatus *out) {
    const Mods *mods = ctx;
    if (mods->at > 0)
        Test_Text(out->active_mod_label, sizeof out->active_mod_label, "MOD %d", mods->at);
    if (mods->notice)
        Test_Text(out->notice, sizeof out->notice, "MOD LOADED");
}

/* Each turn also flips the notice line, so the rebuilt page gains or loses a node above the rows.
 */
static int cycle_mod(void *ctx, int delta) {
    Mods *mods = ctx;
    ++mods->turns;
    mods->notice = !mods->notice;
    if (mods->count == 0)
        return MOTECH_ERR_NOT_FOUND;
    mods->at = (mods->at + delta + mods->count) % mods->count;
    return MOTECH_OK;
}

static int focus(void) {
    return UI_SceneFocus(UI_LAYER_MENU);
}

static void press(MwuiInput input) {
    Test_Check(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK, "the pad input is taken");
}

static void open_page(int mod_count) {
    UI_ScreenReset();
    g_mods = (Mods){.count = mod_count};
    Test_Check(UI_ScreenOpen(EXPANSIONS_SCREEN_OWNER) == MOTECH_OK, "the page opens");
    Test_Check(focus() == ROW_ADD_ROM, "an opening starts on ADD ROM");
}

static void check_pad_cycling(void) {
    open_page(4);
    press(MWUI_IN_UP);
    Test_Check(focus() == ROW_MOD, "up reaches the mod row");
    for (int i = 1; i <= 6; ++i) {
        press(MWUI_IN_RIGHT);
        Test_Check(focus() == ROW_MOD, "the mod row keeps focus after Right");
        Test_Check(g_mods.turns == i && g_mods.at == i % 4, "every Right turns the mod forward");
    }
    for (int i = 1; i <= 6; ++i) {
        press(MWUI_IN_LEFT);
        Test_Check(focus() == ROW_MOD, "the mod row keeps focus after Left");
        Test_Check(g_mods.turns == 6 + i && g_mods.at == (6 - i + 4) % 4,
                   "every Left turns the mod back");
    }
    press(MWUI_IN_ACCEPT);
    press(MWUI_IN_ACCEPT);
    Test_Check(focus() == ROW_MOD && g_mods.turns == 14, "Accept turns the mod and keeps focus");
}

static void check_other_rows(void) {
    open_page(2);
    press(MWUI_IN_ACCEPT);
    Test_Check(focus() == ROW_ADD_ROM, "ADD ROM keeps focus");
    press(MWUI_IN_DOWN);
    press(MWUI_IN_ACCEPT);
    Test_Check(focus() == ROW_REFRESH, "REFRESH keeps focus");
    Test_Check(UI_ScreenRefresh(EXPANSIONS_SCREEN_OWNER) == MOTECH_OK && focus() == ROW_REFRESH,
               "a rebuild keeps focus");
    press(MWUI_IN_DOWN);
    Test_Check(UI_ScreenRefresh(EXPANSIONS_SCREEN_OWNER) == MOTECH_OK && focus() == ROW_BACK,
               "a rebuild keeps BACK");
}

static void check_empty_mod_list(void) {
    open_page(0);
    press(MWUI_IN_UP);
    for (int i = 0; i < 3; ++i) {
        press(MWUI_IN_RIGHT);
        press(MWUI_IN_LEFT);
    }
    Test_Check(focus() == ROW_MOD && g_mods.turns == 6 && g_mods.at == 0,
               "an empty mod list keeps the row");
    Expansions_Bind(nullptr);
    press(MWUI_IN_RIGHT);
    Test_Check(focus() == ROW_MOD, "a page with no hooks keeps the row");
    Expansions_Bind(&(ExpansionsHooks){.query = query, .cycle_mod = cycle_mod, .ctx = &g_mods});
}

static const char *no_words(void *user, const char *key) {
    (void)user;
    (void)key;
    return "";
}

/* The layer is given a cursor on a row the page does not have, then the page rebuilds over it. */
static void check_fallback(void) {
    static const int missing[] = {0, -1, ROW_BACK + 1, 1000};
    static const MwuiNode blank = {.kind = MWUI_PANEL};
    open_page(2);
    for (size_t i = 0; i < sizeof missing / sizeof missing[0]; ++i) {
        const UI_Scene scene = {.root = &blank,
                                .theme = mwui_theme_shared(),
                                .design_w = mwui_theme_shared()->design_w,
                                .design_h = mwui_theme_shared()->design_h,
                                .focus_id = missing[i],
                                .backdrop = UI_BACKDROP_LIVE,
                                .text = no_words};
        Test_Check(UI_SceneUpdate(UI_LAYER_MENU, &scene) && focus() == missing[i],
                   "the cursor stands off the page");
        Test_Check(UI_ScreenRefresh(EXPANSIONS_SCREEN_OWNER) == MOTECH_OK && focus() == ROW_ADD_ROM,
                   "a missing row falls back to ADD ROM");
    }
}

static void pointer(const MoTechViewportRect *fit, MoTechPointerEventKind kind, float fx, float fy,
                    float w, float h) {
    const MoTechPointerEvent event = {.serial = ++g_serial,
                                      .kind = kind,
                                      .button = MOTECH_POINTER_PRIMARY,
                                      .point = {fit->x + fx * fit->w, fit->y + fy * fit->h}};
    Test_Check(UI_ScreenPointer(&event, w, h) == MOTECH_OK, "the pointer event is taken");
}

static void check_clicks(const TestMatrixSize *size) {
    const float w = (float)size->width, h = (float)size->height;
    MoTechViewportRect fit;
    const float aspect = mwui_theme_shared()->design_w / mwui_theme_shared()->design_h;
    Test_Check(motech_viewport_fit(w, h, aspect, &fit) == MOTECH_OK, "the picture fits the window");
    open_page(5);
    for (int i = 1; i <= 4; ++i) {
        /* The row is read again each time: the notice line moves it. */
        UI_SceneRow rows[8];
        const int count = UI_SceneRows(UI_LAYER_MENU, rows, 8);
        int mod = 0;
        while (mod < count && rows[mod].id != ROW_MOD)
            ++mod;
        Test_Check(mod < count, "the mod row is on the page");
        const float fx = rows[mod].x0 + 0.75f * (rows[mod].x1 - rows[mod].x0);
        const float fy = 0.5f * (rows[mod].y0 + rows[mod].y1);
        pointer(&fit, MOTECH_POINTER_PRESS, fx, fy, w, h);
        pointer(&fit, MOTECH_POINTER_RELEASE, fx, fy, w, h);
        Test_Check(focus() == ROW_MOD && g_mods.at == i,
                   "every click turns the mod and keeps its row");
    }
    press(MWUI_IN_LEFT);
    Test_Check(focus() == ROW_MOD && g_mods.at == 3, "the pad goes on from the clicked row");
}

int main(void) {
    Expansions_Bind(&(ExpansionsHooks){.query = query, .cycle_mod = cycle_mod, .ctx = &g_mods});
    UI_ScreensExpansions();

    check_pad_cycling();
    check_other_rows();
    check_empty_mod_list();
    check_fallback();
    int weird = 0;
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const TestMatrixSize *size = &test_matrix_sizes[i];
        if (strcmp(size->label, "1337x777") != 0 && strcmp(size->label, "419x1999") != 0)
            continue;
        check_clicks(size);
        ++weird;
    }
    Test_Check(weird == 2, "both odd window sizes ran");
    return 0;
}
