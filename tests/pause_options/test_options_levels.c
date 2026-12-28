/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options rows over the real cvar table: every slider takes a direct level, every stepper and tab turns back by one,
 * every option row is backed by a registered cvar, and no desktop options page holds a touch row. */
#include <math.h>
#include <string.h>
#include <strings.h>

#include "motech/audio.h"
#include "motech/cvar.h"
#include "sys/sys_cvars.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"
#include "ui/screens/options_rows.h"
#include "../test_no_mods.h"
#include "ui/ui_scene.h"
#include "../split_combos.h"
#include "../test_audio_table.h"
#include "../test_check.h"

static int s_cheats[4];
static int cheat_is_on(int index) { return s_cheats[index]; }
static void cheat_set(int index, int on) { s_cheats[index] = on; }
static int cheat_is_locked(int index) { (void)index; return 0; }
static void outputs(OptOutputs *out) { out->monitor_count = 1; }
static const char *credits_line(int index) { return index < 40 ? "LINE" : nullptr; }

/** Stands in for the reset of the binds and the input tuning. */
static bool controls_reset(void) { return true; }

/**
 * Finds a row by cvar name on one page.
 * @param owner Page owner id.
 * @param cvar Cvar name.
 * @return The row, or nullptr.
 */
static const OptRow *row_of(int owner, const char *cvar) {
    const OptPage *page = Options_PageFind(owner);
    for (int i = 0; page && i < page->count; ++i)
        if (page->rows[i].cvar && !strcmp(page->rows[i].cvar, cvar))
            return &page->rows[i];
    return nullptr;
}

/**
 * The cursor style row starts on the plasma sight and steps through its three choices in order, and the cvar takes no other
 * value.
 * @param cvars The registered cvar table.
 */
static void check_cursor_row(MoTechCvarRegistry *cvars) {
    static const char *const labels[] = {"PLASMA SIGHT CHEVRON", "TEK BOW BROADHEAD", "OFF"};
    static const char *const values[] = {"0", "1", "2"};
    const OptRow *cursor = row_of(20002, "ui_cursorStyle");
    const MoTechCvar *var = motech_cvar_find(cvars, "ui_cursorStyle");
    char text[OPT_VALUE_BYTES];
    Test_Check(cursor && var && !strcmp(var->string, "0"), "the plasma sight is the default");
    for (int i = 0; i < 4; ++i) {
        Test_Check(!strcmp(var->string, values[i % 3]) &&
                       Options_RowValue(cursor, text, sizeof text) == MOTECH_OK && !strcmp(text, labels[i % 3]),
                   labels[i % 3]);
        Test_Check(Options_RowAdjust(cursor, 1) == MOTECH_OK, "the cursor style steps on");
    }
    Test_Check(motech_cvar_set(cvars, "ui_cursorStyle", "3") != MOTECH_OK &&
                   motech_cvar_set(cvars, "ui_cursorStyle", "-1") != MOTECH_OK,
               "a value that is no style is refused");
    Test_Check(motech_cvar_set(cvars, "ui_cursorStyle", "0") == MOTECH_OK, "back to the default");
}

/**
 * Tells whether a caption names a touch control.
 * @param caption Row caption.
 * @return True when the word touch appears in any case.
 */
static bool says_touch(const char *caption) {
    for (const char *at = caption; *at; ++at)
        if (!strncasecmp(at, "touch", 5))
            return true;
    return false;
}

/**
 * Every tab of every options page stands in the middle of the whole frame and over the middle of the panels of a match split
 * in each of the six combos, on 16:9 and on 4:3. A page is laid as the scene lays it, at its own size.
 */
static void check_split_combos(void) {
    static MwuiBox boxes[UI_SCENE_MAX_BOXES];
    const MwuiTheme *theme = mwui_theme_shared();
    const SplitGrid *grid = &split_grids[0];
    for (size_t f = 0; f < SPLIT_FRAME_COUNT; ++f) {
        const float w = split_frames[f].width, h = split_frames[f].height;
        const float scale = fminf(w / theme->design_w, h / theme->design_h);
        for (size_t c = 0; c < SPLIT_COMBO_COUNT; ++c) {
            Com_ViewRect views[SPLIT_COMBO_MAX_VIEWS];
            Split_ComboRects(&split_combos[c], grid, views);
            float left = grid->width, right = 0.0f;
            for (int v = 0; v < split_combos[c].views; ++v) {
                left = fminf(left, views[v].left);
                right = fmaxf(right, views[v].left + views[v].width);
            }
            const float middle = (left + right) * 0.5f / grid->width * w;
            for (int p = 0; p < Options_PageCount(); ++p) {
                const OptPage *page = Options_PageAt(p);
                const int tabs = page->tab_count > 0 ? page->tab_count : 1;
                for (int t = 0; t < tabs; ++t) {
                    int focus = 0;
                    float page_w = 0.0f, page_h = 0.0f;
                    Test_Check(page->tab_count <= 0 || Options_TabSet(page, t) == MOTECH_OK, "the tab sets");
                    const MwuiNode *root = Options_PageBuild(page, &focus);
                    Test_Check(root && root->kind == MWUI_PANEL && mwui_measure(root, theme, scale, &page_w, &page_h),
                               "the options page is a panel and measures");
                    page_w = mwui_panel_cross(root, theme, scale, page_w, w);
                    page_h = fminf(page_h, h);
                    const MwuiRect at = {(w - page_w) * 0.5f, (h - page_h) * 0.5f, (w + page_w) * 0.5f, (h + page_h) * 0.5f};
                    const int count = mwui_layout(root, theme, at, scale, boxes, UI_SCENE_MAX_BOXES);
                    Test_Check(count > 1, "the options page solves");
                    for (int i = 0; i < count; ++i) {
                        const MwuiRect *box = &boxes[i].rect;
                        Test_Check(box->x0 >= 0.0f && box->y0 >= 0.0f && box->x1 <= w + 0.05f && box->y1 <= h + 0.05f,
                                   "an options row stays in the frame");
                        Test_Check(boxes[i].depth > 1 || fabsf((box->x0 + box->x1) * 0.5f - middle) <= 0.1f,
                                   "an options row stands over the middle of the panels");
                    }
                }
                Options_TabReset(page);
            }
        }
    }
}

int main(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    char text[OPT_VALUE_BYTES];
    static int config_stand_in;
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_VOLUME, "0.5") == MOTECH_OK &&
                   motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.5") == MOTECH_OK,
               "the table holds the volume cvars with no audio open");
    OptBinding binding = {.cvars = cvars, .config = (MoTechConfig *)&config_stand_in, .cheat_is_on = cheat_is_on,
                          .cheat_set = cheat_set, .cheat_is_locked = cheat_is_locked, .mods = TEST_NO_MODS, .outputs = outputs,
                          .credits_line = credits_line, .audio = test_audio_table,
                          .controls_reset = controls_reset};
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the rows bind");
    Test_Check(test_audio_table_open(cvars) == MOTECH_OK, "the audio options table opens on the registry");

    /* Every option row has a registered cvar and no row of any page is a touch row. */
    for (int p = 0; p < Options_PageCount(); ++p) {
        const OptPage *page = Options_PageAt(p);
        for (int r = 0; r < page->count; ++r) {
            const OptRow *row = &page->rows[r];
            const bool valued = row->kind == OPT_ROW_TOGGLE || row->kind == OPT_ROW_RANGE || row->kind == OPT_ROW_CHOICE ||
                                row->kind == OPT_ROW_AUDIO_LEVEL || row->kind == OPT_ROW_AUDIO;
            Test_Check(!valued || row->preset || (row->cvar && motech_cvar_find(cvars, row->cvar)),
                       "every option row but a preset has a cvar");
            for (const OptPresetValue *at = row->preset; at && at->cvar; ++at)
                Test_Check(motech_cvar_find(cvars, at->cvar) != nullptr, "every preset setting has a cvar");
            /* A credits line takes its words from the roll and is the one row with no caption. */
            const char *caption = Options_RowCaption(row);
            Test_Check((caption == nullptr) == (row->kind == OPT_ROW_CREDIT), "every row but a credits line has a caption");
            Test_Check(!caption || !says_touch(caption), "no desktop options page holds a touch row");
            Test_Check(!row->cvar || !says_touch(row->cvar), "no row binds a touch cvar");
        }
        for (int t = 0; t < page->tab_count; ++t)
            Test_Check(!says_touch(page->tabs[t]), "no options tab is a touch tab");
    }

    /* A range slider lands on the nearest step of a level. */
    const OptRow *scale = row_of(20002, "r_brightness");
    Test_Check(scale != nullptr, "the brightness row exists");
    Test_Check(Options_RowSetLevel(scale, 1.0f) == MOTECH_OK && Options_RowLevel(scale) == 1.0f, "level one is the top");
    Test_Check(Options_RowSetLevel(scale, 0.0f) == MOTECH_OK && Options_RowLevel(scale) == 0.0f, "level zero is the bottom");
    Test_Check(Options_RowSetLevel(scale, 0.5f) == MOTECH_OK && Options_RowLevel(scale) > 0.47f &&
                   Options_RowLevel(scale) < 0.53f,
               "the middle lands near the middle");
    const OptRow *bright = row_of(20002, "r_brightness");
    Test_Check(bright && Options_RowSetLevel(bright, 0.5f) == MOTECH_OK && Options_RowValue(bright, text, sizeof text) == MOTECH_OK &&
                   !strcmp(text, "50%"),
               "half brightness is fifty percent");

    /* A volume slider lands on a step of the audio options table. */
    const OptRow *music = row_of(20028, MOTECH_CVAR_S_MUSICVOLUME);
    Test_Check(music && Options_RowSetLevel(music, 0.73f) == MOTECH_OK && Options_RowValue(music, text, sizeof text) == MOTECH_OK &&
                   !strcmp(text, "75%"),
               "a volume lands on the nearest step");

    /* A choice row lands on the nearest label, and a cheat is on from one half. */
    const OptRow *fog = row_of(20002, "r_fog");
    Test_Check(fog && Options_RowSetLevel(fog, 1.0f) == MOTECH_OK && Options_RowValue(fog, text, sizeof text) == MOTECH_OK &&
                   !strcmp(text, "VOLUMETRIC"),
               "the top level is the last label");
    Test_Check(fog && Options_RowIndex(fog) == 2, "the row index reads the label");
    const OptRow *cheat = &Options_PageFind(20032)->rows[0];
    Test_Check(Options_RowSetLevel(cheat, 1.0f) == MOTECH_OK && s_cheats[0] == 1, "a full level turns a cheat on");
    Test_Check(Options_RowSetLevel(cheat, 0.0f) == MOTECH_OK && s_cheats[0] == 0, "an empty level turns it off");

    /* A bad level or a row with no level is refused, never clamped. */
    Test_Check(Options_RowSetLevel(scale, -0.1f) == MOTECH_ERR_INVALID, "a level below zero is refused");
    Test_Check(Options_RowSetLevel(scale, 1.1f) == MOTECH_ERR_INVALID, "a level above one is refused");
    Test_Check(Options_RowSetLevel(scale, (float)NAN) == MOTECH_ERR_INVALID, "a level that is not a number is refused");
    Test_Check(Options_RowSetLevel(&Options_PageFind(20001)->rows[0], 0.5f) == MOTECH_ERR_INVALID, "a link has no level");

    /* A stepper turns back by one and wraps, a slider steps down and stops at its floor. */
    Test_Check(Options_RowSetLevel(fog, 0.0f) == MOTECH_OK && Options_RowAdjust(fog, -1) == MOTECH_OK &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "VOLUMETRIC"),
               "a choice turns back past its first label");
    const OptRow *fps = row_of(20002, "r_showFps");
    Test_Check(fps && Options_RowSetLevel(fps, 1.0f) == MOTECH_OK && Options_RowAdjust(fps, -1) == MOTECH_OK &&
                   Options_RowValue(fps, text, sizeof text) == MOTECH_OK && !strcmp(text, "OFF"),
               "a toggle turns back");
    check_cursor_row(cvars);
    Test_Check(Options_RowSetLevel(scale, 0.0f) == MOTECH_OK && Options_RowAdjust(scale, -1) == MOTECH_OK &&
                   Options_RowLevel(scale) == 0.0f,
               "a slider stops at its floor on a reverse turn");
    const OptRow *fov = row_of(20002, "r_fov");
    Test_Check(fov && Options_RowSetLevel(fov, 1.0f) == MOTECH_OK && Options_RowAdjust(fov, 1) == MOTECH_OK &&
                   Options_RowLevel(fov) == 1.0f && Options_RowSetLevel(fov, 0.0f) == MOTECH_OK &&
                   Options_RowAdjust(fov, -1) == MOTECH_OK && Options_RowLevel(fov) == 0.0f,
               "the field of view stops at both ends");
    Test_Check(Options_RowAdjust(fog, 2) == MOTECH_ERR_INVALID, "a turn of two is refused");

    /* Tabs turn back by one, wrap, and set directly. */
    const OptPage *video = Options_PageFind(20002);
    Options_TabReset(video);
    Test_Check(Options_TabAdjust(video, -1) == MOTECH_OK, "a tab turns back from the first");
    int focus = 0;
    const MwuiNode *tree = Options_PageBuild(video, &focus);
    Test_Check(tree && !strcmp(tree->children[0].text_key, "HUD"), "the first tab wraps to the last");
    Test_Check(Options_TabSet(video, 1) == MOTECH_OK, "a tab sets directly");
    tree = Options_PageBuild(video, &focus);
    Test_Check(tree && !strcmp(tree->children[0].text_key, "GRAPHICS"), "the set tab shows");
    Test_Check(Options_TabSet(video, 3) == MOTECH_ERR_INVALID && Options_TabSet(video, -1) == MOTECH_ERR_INVALID,
               "a tab past either end is refused");
    Test_Check(Options_TabSet(Options_PageFind(20001), 0) == MOTECH_ERR_INVALID, "a page with no tabs refuses a tab");
    Options_TabReset(video);

    check_split_combos();
    test_audio_table_close();
    return 0;
}
