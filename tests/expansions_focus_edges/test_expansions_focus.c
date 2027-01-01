/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Content Packs tab of Content Options rebuilds with the rows of the packs that were added. TUROK RAGE WARS comes first, locked
 * ON: it opens and never turns. No caption has a colon. The cursor stays on it though the list under it grows, and on a pack that is turned. It passes a greyed
 * pack. ADD CONTENT follows the packs, opens also while a match holds them, and never turns. A focus of 0 or of a row the page does
 * not have starts on the selector of the tabs. */
#include <stdio.h>
#include <string.h>

#include "../../code/game/include/PORT/MENU_SEAM.H"
#include "motech/pointer.h"
#include "motech/viewport.h"
#include "test_check.h"
#include "test_matrix.h"
#include "ui/mwui_theme.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/expansions_screen.h"
#include "ui/ui_screen.h"

/* The row ids of the page. */
enum {
    ROW_RAGE_WARS = EXPANSIONS_ROW_RAGE_WARS,
    ROW_ADD = EXPANSIONS_ROW_ADD,
    ROW_BACK = CONTENT_ROW_BACK,
    ROW_TAB = CONTENT_ROW_TAB,
    ROW_PACK = EXPANSIONS_ROW_PACK
};

/** The fake pack list, which every visit to Rage Wars grows by one. */
static int g_packs;
static int g_visits; /* to Rage Wars */
static int g_opens;
static int g_adds;
static unsigned g_off;   /* one bit for each pack that is off */
static bool g_fixed;     /* a match plays */
static uint64_t g_serial;

/**
 * Routes the action to the screen as the router of the game does.
 * @param owner the screen owner
 * @param action the solved action
 * @return the answer of the screen
 */
int G_MenuAction(int owner, const MwuiAction *action) {
    Test_Check(owner == CONTENT_SCREEN_OWNER, "only Content Options takes input");
    return Content_Action(action);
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

static const char *g_title = "Pack";
static const char *g_id = "custom";

static bool entry(void *ctx, size_t index, ExpansionsEntry *out) {
    (void)ctx;
    *out = (ExpansionsEntry){.id = g_id, .title = g_title, .on = (g_off >> index & 1u) == 0, .fixed = g_fixed};
    return index < (size_t)g_packs;
}

static void turn(void *ctx, size_t index, bool on) {
    (void)ctx;
    Test_Check(on == ((g_off >> index & 1u) != 0), "a row turns to the other state");
    g_off ^= 1u << index;
}

static bool open_pack(void *ctx, size_t index) {
    (void)ctx;
    (void)index;
    ++g_opens;
    return true;
}

static bool open_rage_wars(void *ctx) {
    (void)ctx;
    ++g_visits;
    ++g_packs;
    return true;
}

static bool add(void *ctx) {
    (void)ctx;
    ++g_adds;
    return true;
}

static const ExpansionsHooks k_hooks = {
    .entry = entry, .open = open_pack, .open_rage_wars = open_rage_wars, .turn = turn, .add = add};

static int focus(void) {
    return UI_SceneFocus(UI_LAYER_MENU);
}

static void press(MwuiInput input) {
    Test_Check(UI_ScreenInput(input, 0, 0.0f, 0.0f) == MOTECH_OK, "the pad input is taken");
}

static void open_page(int packs) {
    UI_ScreenReset();
    g_packs = packs;
    g_visits = 0;
    Test_Check(UI_ScreenOpen(CONTENT_SCREEN_OWNER) == MOTECH_OK, "the page opens");
    Test_Check(focus() == ROW_TAB, "an opening starts on the selector");
}

static void check_rage_wars_keeps_focus(void) {
    open_page(0);
    press(MWUI_IN_DOWN);
    for (int i = 1; i <= 12; ++i) {
        press(MWUI_IN_ACCEPT);
        Test_Check(UI_ScreenRefresh(CONTENT_SCREEN_OWNER) == MOTECH_OK, "the page builds again");
        Test_Check(focus() == ROW_RAGE_WARS && g_visits == i && g_packs == i,
                   "RAGE WARS opens and keeps focus while the list grows");
    }
    press(MWUI_IN_UP);
    Test_Check(focus() == ROW_TAB, "RAGE WARS stays the first row");
    open_page(0);
    press(MWUI_IN_DOWN);
    press(MWUI_IN_DOWN);
    Test_Check(focus() == ROW_ADD, "with no pack ADD CONTENT follows it");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == ROW_BACK, "and then BACK");
    Test_Check(UI_ScreenRefresh(CONTENT_SCREEN_OWNER) == MOTECH_OK && focus() == ROW_BACK,
               "a rebuild keeps BACK");
}

static const char *caption(const char *key) {
    return key[0] == MWUI_LITERAL_PREFIX ? key + 1 : Expansions_Words(key);
}

/* Builds the tab alone over one pack of a title and gives the caption of its row. */
static const char *pack_caption(const char *title) {
    static MwuiNode out[3];
    int lines = 0;
    g_title = title;
    g_packs = 1;
    Test_Check(Expansions_Rows(out, &lines) == 3, "the tab has Rage Wars, the list and ADD CONTENT");
    g_title = "Pack";
    for (int i = 0; i < 3; ++i) {
        const MwuiNode *node = out[i].child_count ? out[i].children : &out[i];
        Test_Check(strchr(caption(node->text_key), ':') == nullptr, "no caption has a colon");
    }
    return caption(out[1].children[0].text_key);
}

static void check_captions(void) {
    Test_Check(strcmp(pack_caption("Turok: Dinosaur Hunter"), "TUROK DINOSAUR HUNTER") == 0, "a colon of a title goes");
    Test_Check(strcmp(pack_caption("One : Two::"), "ONE TWO") == 0, "and leaves no doubled space");
    Test_Check(strcmp(pack_caption("Turok 2"), "TUROK 2") == 0, "a title with none stays");
    static const char *const games[][3] = {{"turok1", "Turok: Dinosaur Hunter", "TUROK 1"},
                                           {"turok2", "Turok 2: Seeds of Evil", "TUROK 2"},
                                           {"turok3", "Turok 3: Shadow of Oblivion", "TUROK 3"}};
    for (size_t i = 0; i < sizeof games / sizeof games[0]; ++i) {
        g_id = games[i][0];
        Test_Check(strcmp(pack_caption(games[i][1]), games[i][2]) == 0, "a game takes the title of its row of the table");
    }
    g_id = "custom";

    MwuiNode out[3];
    int lines = 0;
    (void)Expansions_Rows(out, &lines);
    Test_Check(out[0].id == ROW_RAGE_WARS && out[0].kind == MWUI_CHOICE && out[0].leads == 1 && !out[0].disabled,
               "Rage Wars is a live choice that a press accepts");
    Test_Check(strcmp(caption(out[0].text_key), "TUROK RAGE WARS") == 0 && strcmp(caption(out[0].value_key), "ON") == 0 &&
                   out[0].value_disabled == 1,
               "it reads ON, greyed");
    g_visits = 0;
    g_off = 0;
    const MwuiAction turned = {.kind = MWUI_ACT_ADJUST, .id = ROW_RAGE_WARS, .delta = 1};
    Test_Check(!Expansions_Act(&turned) && g_off == 0u && g_visits == 0, "a turn of it does nothing");
    const MwuiAction pressed = {.kind = MWUI_ACT_ACTIVATE, .id = ROW_RAGE_WARS};
    (void)Expansions_Act(&pressed);
    Test_Check(g_visits == 1, "a press opens it");
}

static void check_pack_rows_turn(void) {
    open_page(3);
    press(MWUI_IN_DOWN);
    Test_Check(focus() == ROW_RAGE_WARS, "down reaches RAGE WARS");
    press(MWUI_IN_RIGHT);
    press(MWUI_IN_LEFT);
    Test_Check(focus() == ROW_RAGE_WARS && g_off == 0u && g_visits == 0, "which never turns");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == ROW_PACK, "and then the first pack");
    press(MWUI_IN_DOWN);
    press(MWUI_IN_ACCEPT);
    Test_Check(focus() == ROW_PACK + 1 && g_off == 0u && g_opens == 1, "accept opens the second pack and switches nothing");
    press(MWUI_IN_RIGHT);
    Test_Check(focus() == ROW_PACK + 1 && g_off == 2u, "a turn to the side turns it off and stays on it");
    press(MWUI_IN_LEFT);
    Test_Check(g_off == 0u, "and one to the other side on again");
    press(MWUI_IN_LEFT);
    Test_Check(g_off == 2u && g_opens == 1, "a turn opens nothing");
    press(MWUI_IN_ACCEPT);
    Test_Check(g_off == 2u && g_opens == 2, "a pack that is off opens too");
    press(MWUI_IN_DOWN);
    press(MWUI_IN_DOWN);
    Test_Check(focus() == ROW_ADD && g_visits == 0, "ADD CONTENT follows the last pack");
    press(MWUI_IN_RIGHT);
    Test_Check(g_adds == 0, "a turn does not open it");
    press(MWUI_IN_ACCEPT);
    Test_Check(g_adds == 1 && focus() == ROW_ADD, "a press does, and the cursor stays");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == ROW_BACK, "BACK is last");
    g_off = 0;
}

static void check_fixed_rows_take_no_focus(void) {
    open_page(3);
    press(MWUI_IN_DOWN);
    press(MWUI_IN_DOWN);
    g_fixed = true;
    g_opens = 0;
    press(MWUI_IN_ACCEPT);
    press(MWUI_IN_RIGHT);
    Test_Check(g_off == 0u && g_opens == 0, "a pack that is fixed since the page was built neither turns nor opens");
    Test_Check(UI_ScreenRefresh(CONTENT_SCREEN_OWNER) == MOTECH_OK && focus() == ROW_TAB, "the cursor leaves a greyed pack");
    press(MWUI_IN_DOWN);
    press(MWUI_IN_ACCEPT);
    Test_Check(focus() == ROW_RAGE_WARS && g_visits == 1, "RAGE WARS is never greyed");
    press(MWUI_IN_DOWN);
    Test_Check(focus() == ROW_ADD, "down passes every greyed pack");
    g_adds = 0;
    press(MWUI_IN_ACCEPT);
    Test_Check(g_adds == 1, "a match that holds the packs leaves ADD CONTENT open");
    press(MWUI_IN_UP);
    Test_Check(focus() == ROW_RAGE_WARS, "and so does up");
    g_fixed = false;
}

static void check_no_hooks(void) {
    open_page(3);
    Expansions_Bind(nullptr);
    Test_Check(UI_ScreenRefresh(CONTENT_SCREEN_OWNER) == MOTECH_OK, "a page with no hooks builds");
    press(MWUI_IN_DOWN);
    press(MWUI_IN_DOWN);
    Test_Check(focus() == ROW_BACK, "and greys ADD CONTENT");
    Expansions_Bind(&k_hooks);
}

static const char *no_words(void *user, const char *key) {
    (void)user;
    (void)key;
    return "";
}

/* The layer is given a cursor on a row the page does not have, then the page rebuilds over it. */
static void check_fallback(void) {
    static const int missing[] = {0, -1, ROW_TAB + 1, 1000};
    static const MwuiNode blank = {.kind = MWUI_PANEL};
    open_page(2);
    for (size_t i = 0; i < sizeof missing / sizeof missing[0]; ++i) {
        const UI_Scene scene = {.root = &blank,
                                .theme = mwui_theme_shared(), .type = &UI_SCREEN_MENU,
                                .design_w = mwui_theme_shared()->design_w,
                                .design_h = mwui_theme_shared()->design_h,
                                .focus_id = missing[i],
                                .backdrop = UI_BACKDROP_LIVE,
                                .text = no_words};
        Test_Check(UI_SceneUpdate(UI_LAYER_MENU, &scene) && focus() == missing[i],
                   "the cursor stands off the page");
        Test_Check(UI_ScreenRefresh(CONTENT_SCREEN_OWNER) == MOTECH_OK && focus() == ROW_TAB,
                   "a missing row falls back to the selector");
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
    for (int i = 1; i <= 6; ++i) {
        /* The row is read again each time, since each new pack builds the page again. */
        Test_Check(UI_ScreenRefresh(CONTENT_SCREEN_OWNER) == MOTECH_OK, "the page builds again");
        UI_SceneRow rows[16];
        const int count = UI_SceneRows(UI_LAYER_MENU, rows, 16);
        int at = 0;
        while (at < count && rows[at].id != ROW_RAGE_WARS)
            ++at;
        Test_Check(at < count, "RAGE WARS is on the page");
        const float fx = 0.5f * (rows[at].x0 + rows[at].x1);
        const float fy = 0.5f * (rows[at].y0 + rows[at].y1);
        pointer(&fit, MOTECH_POINTER_PRESS, fx, fy, w, h);
        pointer(&fit, MOTECH_POINTER_RELEASE, fx, fy, w, h);
        Test_Check(focus() == ROW_RAGE_WARS && g_visits == i, "every click opens and keeps its row");
    }
}

/* A click on the name of a pack opens it, and one on its ON or OFF switches it. */
static void check_row_clicks(void) {
    const float w = 1280.0f, h = 720.0f;
    MoTechViewportRect fit;
    const float aspect = mwui_theme_shared()->design_w / mwui_theme_shared()->design_h;
    Test_Check(motech_viewport_fit(w, h, aspect, &fit) == MOTECH_OK, "the picture fits the window");
    open_page(2);
    g_opens = 0;
    g_off = 0;
    UI_SceneRow rows[16];
    const int count = UI_SceneRows(UI_LAYER_MENU, rows, 16);
    int at = 0;
    while (at < count && rows[at].id != ROW_PACK)
        ++at;
    Test_Check(at < count, "the pack row is on the page");
    const float wide = rows[at].x1 - rows[at].x0, fy = 0.5f * (rows[at].y0 + rows[at].y1);
    pointer(&fit, MOTECH_POINTER_PRESS, rows[at].x0 + 0.1f * wide, fy, w, h);
    pointer(&fit, MOTECH_POINTER_RELEASE, rows[at].x0 + 0.1f * wide, fy, w, h);
    Test_Check(g_opens == 1 && g_off == 0u, "a click on the name opens");
    pointer(&fit, MOTECH_POINTER_PRESS, rows[at].x1 - 0.03f * wide, fy, w, h);
    pointer(&fit, MOTECH_POINTER_RELEASE, rows[at].x1 - 0.03f * wide, fy, w, h);
    Test_Check(g_opens == 1 && g_off == 1u, "a click on the value switches");
    g_off = 0;
}

int main(void) {
    Expansions_Bind(&k_hooks);
    UI_ScreensContent();

    check_captions();
    check_rage_wars_keeps_focus();
    check_pack_rows_turn();
    check_fixed_rows_take_no_focus();
    check_no_hooks();
    check_row_clicks();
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
