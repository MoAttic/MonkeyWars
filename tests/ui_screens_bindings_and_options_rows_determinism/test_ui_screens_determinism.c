/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The options row tables, the binding pages and the pause notices and confirmations, then a
 * matrix of runs, each a process of its own, over poisoned memory, odd surface sizes and odd rates
 * whose digests must match per input and differ between inputs.
 */
#include <SDL3/SDL_scancode.h>
#include <malloc.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../test_menu_steps.h"
#include "../test_fresh.h"
#include "../test_text.h"
#include "PORT/MENU_SEAM.H"
#include "in_actions.h"
#include "in_control_labels.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_script.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_tune.h"
#include "motech/audio.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_public.h"
#include "test_audio_table.h"
#include "test_matrix.h"
#include "ui/binding_menu.h"
#include "ui/mwui_theme.h"
#include "ui/screens/options_rows.h"
#include "../test_no_mods.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/players_state.h"
#include "ui/tests/ui_test_pack.h"
#include "ui/ui_screen.h"

enum { DEFS_MAX = 64, BOXES = 384, LOG_MAX = 1024, CREDIT_LINES = 100, SETTLE_TICKS = 400 };
enum { PAGE_OPTIONS = 20001, PAGE_VIDEO = 20002, PAGE_CHEATS = 20032, PAGE_SOUND = 20028 };

static UI_ScreenDef s_defs[DEFS_MAX];
static int s_def_count;
static PauseView s_view;
static int s_cheats[4];
static int s_locked_cheats;
static OptOutputs s_machine;

/** Every action the screens routed and every screen the registry opened or closed, in order. */
static struct {
    char what;
    int owner;
    int id;
} s_log[LOG_MAX];
static int s_logged;
static int s_opened, s_closed;

/* The two ends of the linker wrap of UI_ScreenRegister: the registry itself and the capture in
 * front of it. */
int registry_register(const UI_ScreenDef *def) __asm__("__real_UI_ScreenRegister");
int capture_register(const UI_ScreenDef *def) __asm__("__wrap_UI_ScreenRegister");

int capture_register(const UI_ScreenDef *def) {
    TEST_CHECK(s_def_count < DEFS_MAX);
    s_defs[s_def_count++] = *def;
    return registry_register(def);
}

static void note(char what, int owner, int id) {
    if (s_logged < LOG_MAX) {
        s_log[s_logged].what = what;
        s_log[s_logged].owner = owner;
        s_log[s_logged].id = id;
        ++s_logged;
    }
}

int G_MenuAction(int owner, const MwuiAction *action) {
    note('a', owner, action->id);
    return MOTECH_OK;
}

void G_MenuOpened(int owner) {
    ++s_opened;
    note('o', owner, 0);
}

void G_MenuClosed(int owner) {
    ++s_closed;
    note('c', owner, 0);
}

void G_PauseSnapshot(PauseView *view) {
    *view = s_view;
}

static int cheat_is_on(int index) {
    return s_cheats[index];
}
static void cheat_set(int index, int on) {
    s_cheats[index] = on;
}
static int cheat_is_locked(int index) {
    return index < s_locked_cheats;
}
static void outputs(OptOutputs *out) {
    *out = s_machine;
}

static const char *credits_line(int index) {
    static char lines[CREDIT_LINES][16];
    if (index < 0 || index >= CREDIT_LINES)
        return nullptr;
    Test_Text(lines[index], sizeof lines[index], "  LINE %d", index);
    return lines[index];
}

static MoTechCvarRegistry *cvars(void) {
    return motech_engine_cvars(InTest_Engine());
}

static const char *cvar_text(const char *name) {
    const MoTechCvar *var = motech_cvar_find(cvars(), name);
    TEST_CHECK(var != nullptr);
    return var->string;
}

static void cvar_put(const char *name, const char *value) {
    TEST_CHECK(motech_cvar_set(cvars(), name, value) == MOTECH_OK);
}

static void bind_rows(void) {
    static OptBinding binding;
    binding = (OptBinding){.cvars = cvars(),
                           .config = IN_Config(),
                           .cheat_is_on = cheat_is_on,
                           .cheat_set = cheat_set,
                           .cheat_is_locked = cheat_is_locked,
                           .mods = TEST_NO_MODS,
                           .outputs = outputs,
                           .credits_line = credits_line,
                           .audio = test_audio_table,
                                .controls_reset = UI_ControlsReset};
    TEST_CHECK(Options_Bind(&binding) == MOTECH_OK);
}

/** Brings up the cvar table, the Input plugin, the row binding and every screen of the three
 * slices. */
static void setup(void) {
    TEST_CHECK(InTest_Engine() != nullptr);
    TEST_CHECK(Sys_CvarsRegister(cvars()) == MOTECH_OK);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK);
    (void)InTest_Frame();
    ui_test_pack_load();
    s_test_devices[0] = "Speakers";
    s_test_devices[1] = "Headset";
    s_test_device_count = 2;
    TEST_CHECK(test_audio_table_open(cvars()) == MOTECH_OK);
    bind_rows();
    s_machine = (OptOutputs){.monitor_count = 2, .display_w = 2560, .display_h = 1440};
    Test_Text(s_machine.monitor[0], sizeof s_machine.monitor[0], "Panel One");
    Test_Text(s_machine.monitor[1], sizeof s_machine.monitor[1], "Panel Two");
    UI_ScreensOptions();
    UI_ScreensPause();
    UI_ScreensPlayers();
}

static void teardown(void) {
    UI_ScreenReset();
    test_audio_table_close();
    IN_Shutdown();
    InTest_Destroy();
}

static const UI_ScreenDef *def_of(int owner) {
    for (int i = 0; i < s_def_count; ++i)
        if (s_defs[i].owner == owner)
            return &s_defs[i];
    TEST_CHECK(!"screen is registered");
    return nullptr;
}

static const MwuiNode *find(const MwuiNode *node, int id) {
    if (node->id == id)
        return node;
    for (int i = 0; i < node->child_count; ++i) {
        const MwuiNode *hit = find(&node->children[i], id);
        if (hit)
            return hit;
    }
    return nullptr;
}

static const OptRow *row_on(int owner, const char *cvar, int *id) {
    const OptPage *page = Options_PageFind(owner);
    TEST_CHECK(page != nullptr);
    for (int i = 0; i < page->count; ++i)
        if (page->rows[i].cvar && !strcmp(page->rows[i].cvar, cvar)) {
            if (id)
                *id = i + 1;
            return &page->rows[i];
        }
    TEST_CHECK(!"page has the row");
    return nullptr;
}

static int label_count(const OptRow *row) {
    int count = 0;
    while (row->labels[count])
        ++count;
    return count;
}

/* Options rows. */

static void rows_tables(void) {
    bool kinds[OPT_ROW_BACK + 1] = {false};
    TEST_CHECK(Options_PageAt(-1) == nullptr && Options_PageAt(Options_PageCount()) == nullptr);
    TEST_CHECK(Options_PageFind(0) == nullptr && Options_PageBuild(nullptr, nullptr) == nullptr);
    for (int p = 0; p < Options_PageCount(); ++p) {
        const OptPage *page = Options_PageAt(p);
        TEST_CHECK(page && Options_PageFind(page->owner) == page && page->name &&
                   page->min_w > 0.0f);
        TEST_CHECK(page->count > 0 && page->count <= OPT_MAX_ROWS &&
                   (page->tab_count > 0) == (page->tabs != nullptr));
        TEST_CHECK(page->rows[page->count - 1].kind == OPT_ROW_BACK &&
                   def_of(page->owner) != nullptr);
        for (int i = 0; i < page->count; ++i) {
            const OptRow *row = &page->rows[i];
            TEST_CHECK(row->kind >= OPT_ROW_LABEL && row->kind <= OPT_ROW_BACK);
            kinds[row->kind] = true;
            TEST_CHECK(row->section >= -1 &&
                       row->section < (page->tab_count > 0 ? page->tab_count : 1));
            TEST_CHECK(row->kind == OPT_ROW_CREDIT || Options_RowCaption(row) != nullptr);
            if (row->cvar)
                TEST_CHECK(motech_cvar_find(cvars(), row->cvar) != nullptr);
            if (row->kind == OPT_ROW_RANGE)
                TEST_CHECK(row->min < row->max && row->step > 0);
            if (row->kind == OPT_ROW_LINK)
                TEST_CHECK(row->target == PLAYERS_SCREEN_HUB || Options_PageFind(row->target) ||
                           row->target == 20035);
            char text[OPT_VALUE_BYTES];
            const bool of_mod = row->kind == OPT_ROW_MOD_UNLOCK; /* no mod is bound to read */
            TEST_CHECK(Options_RowValue(row, text, sizeof text) == (of_mod ? MOTECH_ERR_NOT_FOUND : MOTECH_OK));
        }
    }
    for (int kind = OPT_ROW_LABEL; kind <= OPT_ROW_BACK; ++kind)
        TEST_CHECK(kinds[kind]);
    TEST_CHECK(Options_RowCaption(&(OptRow){.caption = {"A", 1}}) == nullptr);
    TEST_CHECK(Options_RowCaption(&(OptRow){0}) == nullptr &&
               Options_RowCaption(nullptr) == nullptr);
    TEST_CHECK(Options_RowCaption(&(OptRow){.caption = {nullptr, -12345}}) == nullptr);
    char one[1] = {'x'};
    TEST_CHECK(Options_RowValue(nullptr, one, 1) == MOTECH_ERR_INVALID);
    TEST_CHECK(Options_RowValue(Options_PageAt(0)->rows, one, 0) == MOTECH_ERR_INVALID &&
               one[0] == 'x');
}

/** Tells whether a row's cvar holds exactly a whole number. */
static bool holds(const OptRow *row, int number) {
    char want[32];
    Test_Text(want, sizeof want, "%d", number);
    return !strcmp(cvar_text(row->cvar), want);
}

static void clamp_range(const OptRow *row) {
    char text[32];
    Test_Text(text, sizeof text, "%d", row->min);
    cvar_put(row->cvar, text);
    TEST_CHECK(Options_RowAdjust(row, -1) == MOTECH_OK && holds(row, row->min));
    TEST_CHECK(Options_RowLevel(row) == 0.0f);
    for (int now = row->min; now < row->max;) {
        const int want = now + row->step > row->max ? row->max : now + row->step;
        TEST_CHECK(Options_RowAdjust(row, 1) == MOTECH_OK && holds(row, want));
        const float level = Options_RowLevel(row);
        TEST_CHECK(level > 0.0f && level <= 1.0f);
        now = want;
    }
    TEST_CHECK(Options_RowAdjust(row, 1) == MOTECH_OK && holds(row, row->max));
    TEST_CHECK(Options_RowSetLevel(row, 0.0f) == MOTECH_OK && holds(row, row->min));
    TEST_CHECK(Options_RowSetLevel(row, 1.0f) == MOTECH_OK && holds(row, row->max));
}

static void clamp_level(const OptRow *row) {
    enum { STEPS = 20 };
    TEST_CHECK(Options_RowSetLevel(row, 0.0f) == MOTECH_OK && !strcmp(cvar_text(row->cvar), "0"));
    TEST_CHECK(Options_RowAdjust(row, -1) == MOTECH_OK && !strcmp(cvar_text(row->cvar), "0"));
    for (int step = 1; step <= STEPS; ++step) {
        TEST_CHECK(Options_RowAdjust(row, 1) == MOTECH_OK);
        TEST_CHECK(fabsf(Options_RowLevel(row) - (float)step / (float)STEPS) < 1e-5f);
    }
    TEST_CHECK(Options_RowAdjust(row, 1) == MOTECH_OK && !strcmp(cvar_text(row->cvar), "1"));
}

/** An audio toggle or choice wraps past its first entry and comes back to it. */
static void wrap_audio(const OptRow *row) {
    char first[OPT_VALUE_BYTES], last[OPT_VALUE_BYTES], again[OPT_VALUE_BYTES];
    TEST_CHECK(Options_RowSetLevel(row, 0.0f) == MOTECH_OK &&
               Options_RowValue(row, first, sizeof first) == MOTECH_OK);
    TEST_CHECK(Options_RowAdjust(row, -1) == MOTECH_OK &&
               Options_RowValue(row, last, sizeof last) == MOTECH_OK && strcmp(first, last) != 0);
    TEST_CHECK(Options_RowAdjust(row, 1) == MOTECH_OK &&
               Options_RowValue(row, again, sizeof again) == MOTECH_OK && !strcmp(first, again));
    TEST_CHECK(Options_RowSetLevel(row, 1.0f) == MOTECH_OK &&
               Options_RowValue(row, again, sizeof again) == MOTECH_OK && !strcmp(last, again));
    TEST_CHECK(Options_RowIndex(row) == -1);
}

static void clamp_choice(const OptRow *row) {
    const int count = label_count(row);
    TEST_CHECK(count > 1);
    TEST_CHECK(Options_RowSetLevel(row, 0.0f) == MOTECH_OK && Options_RowIndex(row) == 0);
    /* A list goes around its ends. */
    TEST_CHECK(Options_RowAdjust(row, -1) == MOTECH_OK && Options_RowIndex(row) == count - 1);
    TEST_CHECK(Options_RowAdjust(row, 1) == MOTECH_OK && Options_RowIndex(row) == 0);
    for (int i = 1; i <= count; ++i) {
        char text[OPT_VALUE_BYTES];
        const int want = i % count;
        TEST_CHECK(Options_RowAdjust(row, 1) == MOTECH_OK && Options_RowIndex(row) == want);
        TEST_CHECK(Options_RowValue(row, text, sizeof text) == MOTECH_OK && !strcmp(text, row->labels[want]));
    }
    TEST_CHECK(Options_RowSetLevel(row, 1.0f) == MOTECH_OK && Options_RowIndex(row) == count - 1);
}

static void rows_clamping(void) {
    int ranges = 0, levels = 0, outputs_seen = 0, choices = 0, cheats = 0;
    for (int p = 0; p < Options_PageCount(); ++p) {
        const OptPage *page = Options_PageAt(p);
        for (int i = 0; i < page->count; ++i) {
            const OptRow *row = &page->rows[i];
            TEST_CHECK(Options_RowAdjust(row, 0) == MOTECH_ERR_INVALID &&
                       Options_RowAdjust(row, 2) == MOTECH_ERR_INVALID);
            const float bad[] = {-0.001f, 1.001f, NAN, INFINITY, -INFINITY};
            for (size_t b = 0; b < sizeof bad / sizeof bad[0]; ++b)
                TEST_CHECK(Options_RowSetLevel(row, bad[b]) == MOTECH_ERR_INVALID);
            if (row->kind == OPT_ROW_PRESET)
                continue;
            /* A row that hangs on another setting turns while that one is on. */
            if (row->needs == OPT_NEEDS_LIGHTING)
                cvar_put("r_levelDynamicLighting", "1");
            if (row->needs == OPT_NEEDS_SAMPLES) {
                cvar_put("r_aaMethod", "msaa");
                cvar_put("r_msaa", "2");
            }
            if (row->kind == OPT_ROW_RANGE) {
                clamp_range(row);
                ++ranges;
            } else if (row->kind == OPT_ROW_AUDIO_LEVEL) {
                clamp_level(row);
                ++levels;
            } else if (row->kind == OPT_ROW_AUDIO) {
                wrap_audio(row);
                ++outputs_seen;
            } else if (row->kind == OPT_ROW_TOGGLE || row->kind == OPT_ROW_CHOICE) {
                clamp_choice(row);
                ++choices;
            } else if (row->kind == OPT_ROW_CHEAT) {
                TEST_CHECK(Options_RowSetLevel(row, 0.49f) == MOTECH_OK && !s_cheats[row->target]);
                TEST_CHECK(Options_RowSetLevel(row, 0.5f) == MOTECH_OK && s_cheats[row->target]);
                TEST_CHECK(Options_RowAdjust(row, -1) == MOTECH_OK && !s_cheats[row->target]);
                ++cheats;
            } else if (row->kind == OPT_ROW_LABEL || row->kind == OPT_ROW_BACK ||
                       row->kind == OPT_ROW_LINK) {
                TEST_CHECK(Options_RowSetLevel(row, 0.5f) == MOTECH_ERR_INVALID &&
                           Options_RowIndex(row) == -1);
            }
        }
    }
    TEST_CHECK(ranges >= 2 && levels == 4 && outputs_seen == 5 && choices >= 20 && cheats == 4);
}

static void rows_visibility(void) {
    for (int p = 0; p < Options_PageCount(); ++p) {
        const OptPage *page = Options_PageAt(p);
        if (!page->tab_count) {
            TEST_CHECK(Options_TabSet(page, 0) == MOTECH_ERR_INVALID &&
                       Options_TabAdjust(page, 1) == MOTECH_ERR_INVALID);
            continue;
        }
        TEST_CHECK(Options_TabSet(page, -1) == MOTECH_ERR_INVALID &&
                   Options_TabSet(page, page->tab_count) == MOTECH_ERR_INVALID);
        TEST_CHECK(Options_TabAdjust(page, 0) == MOTECH_ERR_INVALID &&
                   Options_TabAdjust(page, 2) == MOTECH_ERR_INVALID);
        for (int tab = 0; tab < page->tab_count; ++tab) {
            TEST_CHECK(Options_TabSet(page, tab) == MOTECH_OK);
            int focus = OPT_TAB_ID;
            const MwuiNode *root = Options_PageBuild(page, &focus);
            TEST_CHECK(root && focus == OPT_TAB_ID &&
                       !strcmp(root->children[0].text_key, page->tabs[tab]));
            int shown = page->back_gap > 0.0f ? 3 : 2; /* the tabs, the room under them, and that above BACK where a page has it */
            for (int i = 0; i < page->count; ++i)
                shown += page->rows[i].section < 0 || page->rows[i].section == tab;
            TEST_CHECK(root->child_count == shown);
        }
        TEST_CHECK(Options_TabSet(page, 0) == MOTECH_OK &&
                   Options_TabAdjust(page, -1) == MOTECH_OK);
        int focus = 0;
        TEST_CHECK(!strcmp(Options_PageBuild(page, &focus)->children[0].text_key,
                           page->tabs[page->tab_count - 1]));
        TEST_CHECK(Options_TabAdjust(page, 1) == MOTECH_OK);
        TEST_CHECK(!strcmp(Options_PageBuild(page, &focus)->children[0].text_key, page->tabs[0]));
        TEST_CHECK(Options_TabSet(page, 1) == MOTECH_OK);
        Options_TabReset(page);
        TEST_CHECK(!strcmp(Options_PageBuild(page, &focus)->children[0].text_key, page->tabs[0]));
    }

    const OptPage *video = Options_PageFind(PAGE_VIDEO);
    int size_id = 0, monitor_id = 0;
    (void)row_on(PAGE_VIDEO, SYS_CVAR_WINDOW_WIDTH, &size_id);
    (void)row_on(PAGE_VIDEO, SYS_CVAR_DISPLAY, &monitor_id);
    static const struct {
        const char *mode, *lines;
        int monitors;
        bool size_off, monitor_off;
    } states[] = {{"0", "0", 2, false, true},
                  {"1", "0", 2, true, false},
                  {"2", "480", 2, true, false},
                  {"2", "0", 1, true, true},
                  {"0", "240", 0, false, true}};
    for (size_t i = 0; i < sizeof states / sizeof states[0]; ++i) {
        cvar_put(SYS_CVAR_FULLSCREEN, states[i].mode);
        cvar_put("r_renderLines", states[i].lines);
        s_machine.monitor_count = states[i].monitors;
        int focus = monitor_id;
        const MwuiNode *root = Options_PageBuild(video, &focus);
        TEST_CHECK(find(root, size_id)->disabled == states[i].size_off);
        TEST_CHECK(find(root, monitor_id)->disabled == states[i].monitor_off);
        /* A kept cursor on a row that greys moves to a row that takes it. */
        TEST_CHECK((focus == monitor_id) == !states[i].monitor_off && find(root, focus) &&
                   !find(root, focus)->disabled);
    }

    const OptPage *cheats = Options_PageFind(PAGE_CHEATS);
    for (s_locked_cheats = 0; s_locked_cheats <= 4; ++s_locked_cheats) {
        int focus = 0;
        const MwuiNode *root = Options_PageBuild(cheats, &focus);
        TEST_CHECK(focus == cheats->count); /* opens on BACK */
        for (int i = 0; i < 4; ++i)
            TEST_CHECK(find(root, i + 1)->disabled == (i < s_locked_cheats));
    }
}

/** Saves config.cfg through the rows and copies the file. */
static size_t saved(char *out, size_t capacity) {
    TEST_CHECK(Options_Save() == MOTECH_OK);
    size_t size = 0;
    const uint8_t *file = InTest_File(SYS_CONFIG_FILE, &size);
    TEST_CHECK(file && size > 0 && size < capacity);
    memcpy(out, file, size);
    out[size] = '\0';
    return size;
}

static void rows_apply_revert(void) {
    static char first[65536], second[65536], third[65536];
    const OptRow *gamma = row_on(PAGE_VIDEO, "r_brightness", nullptr);
    const size_t a = saved(first, sizeof first);
    TEST_CHECK(Options_RowAdjust(gamma, 1) == MOTECH_OK &&
               !strcmp(cvar_text("r_brightness"), "55"));
    (void)saved(second, sizeof second);
    TEST_CHECK(strcmp(first, second) != 0 && strstr(second, "r_brightness"));
    TEST_CHECK(Options_RowAdjust(gamma, -1) == MOTECH_OK);
    TEST_CHECK(saved(third, sizeof third) == a && !memcmp(first, third, a));

    const OptPage *reset = Options_PageFind(OPT_PAGE_N64_RESET);
    const OptRow *preset = nullptr;
    for (int i = 0; i < reset->count; ++i)
        if (reset->rows[i].kind == OPT_ROW_PRESET)
            preset = &reset->rows[i];
    TEST_CHECK(preset && Options_RowSetLevel(preset, 0.0f) == MOTECH_ERR_INVALID);
    TEST_CHECK(Options_RowAdjust(preset, 1) == MOTECH_OK);
    for (const OptPresetValue *at = preset->preset; at->cvar; ++at)
        TEST_CHECK(!strcmp(cvar_text(at->cvar), at->value));

    /* A registry that misses one setting of the preset takes none of them. */
    const MoTechEngineConfig config = {
        .table = {(uint32_t)sizeof(MoTechEngineConfig),
                  ((uint32_t)MOTECH_ABI_MAJOR << 16u) | (uint32_t)MOTECH_ABI_MINOR},
        .tick_rate = SYS_ENGINE_TICK_RATE};
    MoTechEngine *other = motech_engine_create(&config);
    TEST_CHECK(other != nullptr);
    MoTechCvarRegistry *partial = motech_engine_cvars(other);
    TEST_CHECK(motech_cvar_register(partial, "r_renderLines", "0", MOTECH_CVAR_ARCHIVE) != nullptr);
    const OptBinding binding = {.cvars = partial,
                                .config = IN_Config(),
                                .cheat_is_on = cheat_is_on,
                                .cheat_set = cheat_set,
                                .cheat_is_locked = cheat_is_locked,
                                .mods = TEST_NO_MODS,
                                .outputs = outputs,
                                .credits_line = credits_line,
                                .audio = test_audio_table,
                                .controls_reset = UI_ControlsReset};
    TEST_CHECK(Options_Bind(&binding) == MOTECH_OK);
    TEST_CHECK(Options_RowAdjust(preset, 1) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(!strcmp(motech_cvar_find(partial, "r_renderLines")->string, "0"));
    TEST_CHECK(Options_RowAdjust(gamma, 1) == MOTECH_ERR_NOT_FOUND &&
               Options_RowSetLevel(gamma, 0.5f) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(Options_Bind(nullptr) == MOTECH_ERR_INVALID &&
               Options_Bind(&(OptBinding){0}) == MOTECH_ERR_INVALID);
    bind_rows();
    motech_engine_destroy(other);
}

static void rows_unreadable(void) {
    const OptRow *sound = row_on(PAGE_SOUND, MOTECH_CVAR_S_VOLUME, nullptr);
    static const char *const junk[] = {"", "loud", "0.5x", "nan", "5", "-5"};
    cvar_put(MOTECH_CVAR_S_VOLUME, "0.5");
    for (size_t i = 0; i < sizeof junk / sizeof junk[0]; ++i) {
        /* The audio options table puts the last good volume back in place of junk. */
        char text[OPT_VALUE_BYTES];
        cvar_put(MOTECH_CVAR_S_VOLUME, junk[i]);
        TEST_CHECK(!strcmp(cvar_text(MOTECH_CVAR_S_VOLUME), "0.5"));
        TEST_CHECK(Options_RowValue(sound, text, sizeof text) == MOTECH_OK &&
                   !strcmp(text, "50%"));
    }
    /* With no audio open the row turns the saved volume by the same steps. */
    MoTechAudioOptions *table = s_test_table;
    s_test_table = nullptr;
    TEST_CHECK(Options_RowAdjust(sound, 1) == MOTECH_OK && !strcmp(cvar_text(MOTECH_CVAR_S_VOLUME), "0.55") &&
               Options_RowSetLevel(sound, 1.0f) == MOTECH_OK && Options_RowLevel(sound) == 1.0f &&
               Options_RowAdjust(sound, 1) == MOTECH_OK && !strcmp(cvar_text(MOTECH_CVAR_S_VOLUME), "1") &&
               Options_RowSetLevel(sound, 0.5f) == MOTECH_OK);
    s_test_table = table;
    TEST_CHECK(!strcmp(cvar_text(MOTECH_CVAR_S_VOLUME), "0.5"));
    /* The whole number cvars refuse junk before a row can read it. */
    const OptRow *gamma = row_on(PAGE_VIDEO, "r_brightness", nullptr);
    static const char *const refused[] = {"", "101", "-1", "050", "9223372036854775807", "5.5"};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        TEST_CHECK(motech_cvar_set(cvars(), gamma->cvar, refused[i]) != MOTECH_OK);
}

/* Bindings. */

static bool bound_to(int player, int target, const char *key) {
    const char *keys[16];
    const size_t count = UI_BindingKeys(player, target, keys, 16);
    for (size_t i = 0; i < count; ++i)
        if (!strcmp(keys[i], key))
            return true;
    return false;
}

static void tap(int scancode, bool down) {
    InTest_Key(scancode, down);
    (void)InTest_Frame();
}

static void pad_event(int seat, int button, float value) {
    const MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON,
                                    .device = MOTECH_DEVICE_GAMEPAD,
                                    .code = IN_CODE_PAD(seat, button),
                                    .value = value};
    TEST_CHECK(IN_SdlPush(&event) == MOTECH_OK);
    (void)InTest_Frame();
}

static size_t config_bytes(char *out, size_t capacity) {
    size_t size = 0;
    const uint8_t *file = InTest_File("config.cfg", &size);
    TEST_CHECK(file && size < capacity);
    memcpy(out, file, size);
    return size;
}

static void bind_seats(void) {
    static const int scancodes[IN_PLAYERS] = {SDL_SCANCODE_F1, SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4,
                                              SDL_SCANCODE_F5, SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_F8};
    static const char *const names[IN_PLAYERS] = {"f1", "f2", "f3", "f4", "f5", "f6", "f7", "f8"};
    TEST_CHECK(UI_BindingReset());
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        TEST_CHECK(UI_BindingCapture(seat, IN_ACT_Z, nullptr) && UI_BindingPoll() == 0);
        tap(scancodes[seat], true);
        TEST_CHECK(UI_BindingPoll() == 1);
        tap(scancodes[seat], false);
        for (int other = 0; other < IN_PLAYERS; ++other)
            TEST_CHECK(bound_to(other, IN_ACT_Z, names[seat]) == (other == seat));
    }
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        char key[8];
        Test_Text(key, sizeof key, "pad%d", 2 + seat);
        TEST_CHECK(UI_BindingCapture(seat, IN_ACT_L, nullptr));
        /* A press that stands for the menu of a seat is swallowed and ends nothing. */
        pad_event(IN_PAD_MENU_SEAT + seat, 2 + seat, 1.0f);
        TEST_CHECK(UI_BindingPoll() == 0);
        pad_event(IN_PAD_MENU_SEAT + seat, 2 + seat, 0.0f);
        pad_event(seat, 2 + seat, 1.0f);
        TEST_CHECK(UI_BindingPoll() == 1);
        pad_event(seat, 2 + seat, 0.0f);
        for (int other = 0; other < IN_PLAYERS; ++other)
            TEST_CHECK(bound_to(other, IN_ACT_L, key));
    }
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        TEST_CHECK(UI_BindingTuneSet(seat, IN_TUNE_LOOK_SENSITIVITY, 3 + seat));
        TEST_CHECK(!UI_BindingTuneSet(seat, IN_TUNE_LOOK_SENSITIVITY, 100000) &&
                   UI_BindingError()[0] != '\0');
    }
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        TEST_CHECK(UI_BindingTuneGet(seat, IN_TUNE_LOOK_SENSITIVITY) == 3 + seat);
}

static void bind_conflicts(void) {
    static char factory[65536], again[65536];
    TEST_CHECK(UI_BindingReset());
    const size_t size = config_bytes(factory, sizeof factory);

    /* A key in use moves to the new target. The old target loses it and gets nothing back, the menu
     * use stays. */
    TEST_CHECK(bound_to(0, IN_ACT_STICK_UP, "w"));
    TEST_CHECK(UI_BindingCapture(1, IN_ACT_A, nullptr));
    tap(SDL_SCANCODE_W, true);
    TEST_CHECK(UI_BindingPoll() == 1);
    tap(SDL_SCANCODE_W, false);
    TEST_CHECK(bound_to(1, IN_ACT_A, "w") && !bound_to(0, IN_ACT_STICK_UP, "w"));
    const char *keys[8];
    TEST_CHECK(UI_BindingMenuKeys(IN_MENU_UP, keys, 8) > 0 &&
               strstr(motech_config_binding(IN_Config(), "w"), "+menu_up"));
    TEST_CHECK(UI_BindingKeys(1, IN_ACT_A, keys, 0) == 0);

    /* Cancel and Escape bind nothing and free the capture for the next one. */
    char before[65536];
    const size_t held = config_bytes(before, sizeof before);
    TEST_CHECK(UI_BindingCapture(0, IN_ACT_A, "w"));
    UI_BindingCancel();
    UI_BindingCancel();
    TEST_CHECK(UI_BindingPoll() == -1 && UI_BindingPoll() == -1);
    TEST_CHECK(UI_BindingCaptureMenu(IN_MENU_CONFIRM, nullptr));
    tap(SDL_SCANCODE_ESCAPE, true);
    TEST_CHECK(UI_BindingPoll() == -1);
    tap(SDL_SCANCODE_ESCAPE, false);
    TEST_CHECK(config_bytes(again, sizeof again) == held && !memcmp(before, again, held));

    TEST_CHECK(UI_BindingUnbind("w") && !bound_to(1, IN_ACT_A, "w") &&
               motech_config_binding(IN_Config(), "w") == nullptr);
    TEST_CHECK(!UI_BindingUnbind("not a key") && UI_BindingError()[0] != '\0');
    TEST_CHECK(UI_BindingReset() && UI_BindingError()[0] == '\0');
    TEST_CHECK(config_bytes(again, sizeof again) == size && !memcmp(factory, again, size));
}

static void bind_pages(void) {
    TEST_CHECK(UI_BindingReset());
    Players_PageEnter(false);
    TEST_CHECK(Players_Player() == 0 && Players_Category() == IN_BIND_MOVEMENT &&
               !Players_Capturing());
    TEST_CHECK(Players_CaptureCell(0, 0) && Players_Capturing() && !Players_CaptureCell(1, 0));
    tap(SDL_SCANCODE_K, true);
    Players_CapturePoll();
    tap(SDL_SCANCODE_K, false);
    TEST_CHECK(!Players_Capturing() && !strcmp(Players_CellKey(0, 0), "k") &&
               !bound_to(0, IN_ACT_STICK_UP, "w"));
    TEST_CHECK(Players_CaptureCell(0, 0));
    Players_CaptureCancel();
    Players_CapturePoll();
    TEST_CHECK(!Players_Capturing() && !strcmp(Players_CellKey(0, 0), "k"));

    /* Every seat in turn on the pages that offer all four, both ways round. */
    for (int i = 1; i <= IN_PLAYERS; ++i) {
        Players_PlayerTurn(PLAYERS_SCREEN_GAMEPAD, 1);
        TEST_CHECK(Players_Player() == i % IN_PLAYERS);
    }
    for (int i = IN_PLAYERS - 1; i >= 0; --i) {
        Players_PlayerTurn(PLAYERS_SCREEN_GAMEPAD, -1);
        TEST_CHECK(Players_Player() == i);
    }
    Players_PlayerTurn(PLAYERS_SCREEN_BINDINGS, 1);
    TEST_CHECK(Players_Player() == 0);
    for (int seat = 1; seat < IN_PLAYERS; ++seat)
        TEST_CHECK(IN_ScriptPad(seat, 0, 0, 0) == MOTECH_OK);
    for (int i = 1; i <= IN_PLAYERS; ++i) {
        Players_PlayerTurn(PLAYERS_SCREEN_BINDINGS, 1);
        TEST_CHECK(Players_Player() == i % IN_PLAYERS);
    }
}

/* Notices and confirmations. */

static int play(uint32_t cue) {
    (void)cue;
    return MOTECH_OK;
}

static void settle(int layer) {
    for (int i = 0; i < SETTLE_TICKS && !UI_SceneSettled(layer); ++i)
        TEST_CHECK(UI_ScreenStep(MENU_STEP, play) == MOTECH_OK);
    TEST_CHECK(UI_SceneSettled(layer));
}

static void press(MwuiInput input, int seat) {
    TEST_CHECK(UI_ScreenInput(input, seat, 0.0f, 0.0f) == MOTECH_OK);
}

static void answered(int owner, int id) {
    TEST_CHECK(s_logged > 0 && s_log[s_logged - 1].what == 'a' &&
               s_log[s_logged - 1].owner == owner && s_log[s_logged - 1].id == id);
}

static void open_settled(int owner) {
    TEST_CHECK(UI_ScreenOpen(owner) == MOTECH_OK);
    settle(def_of(owner)->layer);
}

static void dialog_order(void) {
    open_settled(PAUSE_SCREEN_ROOT);
    static const int dialogs[] = {PAUSE_SCREEN_QUIT, PAUSE_SCREEN_SKIP};
    for (int i = 0; i < 2; ++i) {
        open_settled(dialogs[i]);
        TEST_CHECK(UI_SceneFocus(UI_LAYER_MENU) == PAUSE_ROW_NO);
        press(MWUI_IN_ACCEPT, i);
        answered(dialogs[i], PAUSE_ROW_NO);
        press(MWUI_IN_DOWN, i);
        press(MWUI_IN_ACCEPT, i);
        answered(dialogs[i], PAUSE_ROW_YES);
        TEST_CHECK(UI_ScreenClose(dialogs[i]) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT);
        settle(UI_LAYER_MENU);
    }

    /* The notice lies over the menu and takes the input until it is gone. */
    open_settled(PAUSE_SCREEN_QUIT);
    open_settled(PAUSE_SCREEN_START);
    press(MWUI_IN_ACCEPT, 0);
    answered(PAUSE_SCREEN_START, PAUSE_ROW_NOTICE_START);
    TEST_CHECK(UI_ScreenClose(PAUSE_SCREEN_START) == MOTECH_OK &&
               UI_ScreenTop(UI_LAYER_NOTICE) == -1);
    for (int i = 0; i < SETTLE_TICKS; ++i)
        TEST_CHECK(UI_ScreenStep(MENU_STEP, play) == MOTECH_OK);
    press(MWUI_IN_ACCEPT, 0);
    answered(PAUSE_SCREEN_QUIT, PAUSE_ROW_NO);

    /* A screen under the top leaves without moving the top. A reset closes the notice layer first,
     * newest first. */
    TEST_CHECK(UI_ScreenClose(PAUSE_SCREEN_ROOT) == MOTECH_OK &&
               UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_QUIT);
    TEST_CHECK(UI_ScreenClose(PAUSE_SCREEN_ROOT) == MOTECH_ERR_NOT_FOUND);
    TEST_CHECK(UI_ScreenOpen(PAUSE_SCREEN_SKIP) == MOTECH_OK &&
               UI_ScreenOpen(PAUSE_SCREEN_START) == MOTECH_OK);
    const int from = s_logged;
    UI_ScreenReset();
    static const int order[] = {PAUSE_SCREEN_START, PAUSE_SCREEN_SKIP, PAUSE_SCREEN_QUIT};
    TEST_CHECK(s_logged - from == 3);
    for (int i = 0; i < 3; ++i)
        TEST_CHECK(s_log[from + i].what == 'c' && s_log[from + i].owner == order[i]);
    TEST_CHECK(s_opened == s_closed);
    TEST_CHECK(UI_ScreenInput(MWUI_IN_ACCEPT, 0, 0.0f, 0.0f) == MOTECH_ERR_NOT_FOUND);
}

static void dialog_churn(void) {
    open_settled(PAUSE_SCREEN_ROOT);
    for (int i = 0; i < 200; ++i) {
        const int owner = i % 2 ? PAUSE_SCREEN_SKIP : PAUSE_SCREEN_QUIT;
        TEST_CHECK(UI_ScreenOpen(owner) == MOTECH_OK && UI_ScreenOpen(owner) == MOTECH_OK);
        TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == owner && UI_ScreenRefresh(owner) == MOTECH_OK);
        if (i % 3 == 0)
            TEST_CHECK(UI_ScreenStep(MENU_STEP, play) == MOTECH_OK);
        TEST_CHECK(UI_ScreenClose(owner) == MOTECH_OK &&
                   UI_ScreenRefresh(owner) == MOTECH_ERR_NOT_FOUND);
    }
    settle(UI_LAYER_MENU);
    TEST_CHECK(UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT && s_opened == s_closed + 1);
    press(MWUI_IN_ACCEPT, 0);
    answered(PAUSE_SCREEN_ROOT, PAUSE_ROW_RESUME);

    static const int stack[] = {
        PAUSE_SCREEN_MATCH, PAUSE_SCREEN_RULES, PAUSE_SCREEN_QUIT, PAUSE_SCREEN_SKIP,
        PAGE_OPTIONS,       PAGE_SOUND,         PAGE_VIDEO};
    for (size_t i = 0; i < sizeof stack / sizeof stack[0]; ++i)
        TEST_CHECK(UI_ScreenOpen(stack[i]) == MOTECH_OK);
    TEST_CHECK(UI_ScreenOpen(PAGE_CHEATS) == MOTECH_ERR_NOMEM &&
               UI_ScreenTop(UI_LAYER_MENU) == PAGE_VIDEO);
    TEST_CHECK(UI_ScreenOpen(PAUSE_SCREEN_MATCH) == MOTECH_OK &&
               UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_MATCH);
    TEST_CHECK(UI_ScreenOpen(-7) == MOTECH_ERR_NOT_FOUND);
    UI_ScreenReset();
    TEST_CHECK(s_opened == s_closed && UI_ScreenTop(UI_LAYER_MENU) == -1);
}

static void notice_variants(void) {
    open_settled(PAUSE_SCREEN_ROOT);
    s_view.fighters = 1;
    for (int kind = PAUSE_NOTICE_BOX; kind <= PAUSE_NOTICE_TRIAL; ++kind) {
        s_view.notice = kind;
        const UI_ScreenDef *def = def_of(PAUSE_SCREEN_START);
        int focus = 0;
        const MwuiNode *root = def->build(def->state, &focus);
        TEST_CHECK(root && focus == PAUSE_ROW_NOTICE_START && find(root, focus));
        open_settled(PAUSE_SCREEN_START);
        press(MWUI_IN_ACCEPT, 0);
        answered(PAUSE_SCREEN_START, PAUSE_ROW_NOTICE_START);
        TEST_CHECK(UI_ScreenClose(PAUSE_SCREEN_START) == MOTECH_OK);
        for (int i = 0; i < SETTLE_TICKS; ++i)
            TEST_CHECK(UI_ScreenStep(MENU_STEP, play) == MOTECH_OK);
    }
    /* A snapshot no tree can show is refused and leaves the stack alone. */
    s_view.notice = PAUSE_NOTICE_TRIAL + 1;
    TEST_CHECK(UI_ScreenOpen(PAUSE_SCREEN_START) == MOTECH_ERR_CONTRACT &&
               UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT);
    TEST_CHECK(UI_ScreenOpen(PAUSE_SCREEN_QUIT) == MOTECH_ERR_CONTRACT &&
               UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_ROOT);
    s_view.notice = PAUSE_NOTICE_BOX;
}

/* Determinism. */

static uint64_t s_digest;

static void mix(const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i)
        s_digest = (s_digest ^ at[i]) * 1099511628211ULL;
}

static void mix_int(int value) {
    mix(&value, sizeof value);
}

static void mix_text(const char *text) {
    if (text)
        mix(text, strlen(text) + 1);
    else
        mix_int(-1);
}

/* Called through a volatile pointer, so the compiler keeps the fill of a dead buffer. */
static void *(*volatile fill_bytes)(void *, int, size_t) = memset;

__attribute__((noinline)) static void paint_stack(int fill) {
    unsigned char room[16384];
    fill_bytes(room, fill, sizeof room);
}

/** Hashes the solved boxes, words and levels of one screen at a surface size. */
static void mix_screen(const UI_ScreenDef *def, const TestMatrixSize *size, int fill) {
    static MwuiBox boxes[BOXES];
    const MwuiTheme *theme = mwui_theme_shared();
    int focus = 0;
    paint_stack(fill);
    const MwuiNode *root = def->build(def->state, &focus);
    TEST_CHECK(root != nullptr);
    const float across = (float)size->width / theme->design_w;
    const float down = (float)size->height / theme->design_h;
    memset(boxes, fill, sizeof boxes);
    const int count =
        mwui_layout(root, theme, (MwuiRect){0.0f, 0.0f, (float)size->width, (float)size->height},
                    across < down ? across : down, boxes, BOXES);
    TEST_CHECK(count > 0);
    mix_int(def->owner);
    mix_int(focus);
    for (int i = 0; i < count; ++i) {
        const MwuiNode *node = boxes[i].node;
        mix(&boxes[i].rect, sizeof boxes[i].rect);
        mix_int(node->kind);
        mix_int(node->id);
        mix_int(node->disabled);
        if (node->text_key)
            mix_text(def->text(def->state, node->text_key));
        if (node->value_key)
            mix_text(def->text(def->state, node->value_key));
        if (node->id && def->level) {
            const float level = def->level(def->state, node->id);
            mix(&level, sizeof level);
        }
    }
}

/** One fresh run: two seconds of frames at a rate, one capture, then every screen at a size. */
static uint64_t run(const TestMatrixSize *size, unsigned hz, int fill) {
    s_digest = 14695981039346656037ULL;
    (void)mallopt(M_PERTURB, fill);
    paint_stack(fill);
    OptOutputs *const machine = &s_machine;
    machine->display_w = size->width;
    machine->display_h = size->height;

    TEST_CHECK(UI_ScreenOpen(OPT_PAGE_CREDITS) == MOTECH_OK);
    Options_CreditsReset();
    for (unsigned frame = 0; frame < hz * 2; ++frame) {
        Options_CreditsStep(MENU_STEP);
        TEST_CHECK(UI_ScreenStep(MENU_STEP, play) == MOTECH_OK);
    }
    mix_screen(def_of(OPT_PAGE_CREDITS), size, fill);

    TEST_CHECK(UI_BindingCapture(0, IN_ACT_Z, nullptr));
    tap(SDL_SCANCODE_J, true);
    TEST_CHECK(UI_BindingPoll() == 1);
    tap(SDL_SCANCODE_J, false);
    static char file[65536];
    memset(file, fill, sizeof file);
    mix(file, config_bytes(file, sizeof file));

    for (int i = 0; i < s_def_count; ++i) {
        const OptPage *page = Options_PageFind(s_defs[i].owner);
        const int tabs = page && page->tab_count ? page->tab_count : 1;
        for (int tab = 0; tab < tabs; ++tab) {
            if (page && page->tab_count)
                TEST_CHECK(Options_TabSet(page, tab) == MOTECH_OK);
            mix_screen(&s_defs[i], size, fill);
        }
    }
    return s_digest;
}

/* The folder the runs of a matrix case wrote their digests into. */
static const char *s_runs;

static void run_path(char *path, size_t size, const char *folder, const char *label, unsigned hz,
                     int fill) {
    Test_Text(path, size, "%s/%s.%u.%d", folder, label, hz, fill);
}

/** The digest of one input, from the process that ran it on the pristine setup. */
static uint64_t recorded(const TestMatrixSize *size, unsigned hz, int fill) {
    char path[1024];
    run_path(path, sizeof path, s_runs, size->label, hz, fill);
    uint64_t digest = 0;
    Test_FreshRead(path, &digest, sizeof digest);
    return digest;
}

static const TestMatrixSize matrix_sizes[] = {{20000, 10984, "20000x10984"},
                                              {1337, 777, "1337x777"},
                                              {419, 1999, "419x1999"},
                                              {640, 480, "640x480"}};
static const unsigned matrix_rates[] = {37, 60, 144, 984};
enum { MATRIX_SIZES = 4, MATRIX_RATES = 4 };

/** Every rate at one size: both poisons give one digest, and each rate gives its own. */
static void matrix_row(const TestMatrixSize *size) {
    uint64_t digests[MATRIX_RATES];
    for (int r = 0; r < MATRIX_RATES; ++r) {
        digests[r] = recorded(size, matrix_rates[r], 0xA5);
        const uint64_t second = recorded(size, matrix_rates[r], 0x5A);
        if (digests[r] != second)
            (void)fprintf(stderr, "%s at %u Hz: %016llx then %016llx\n", size->label,
                          matrix_rates[r], (unsigned long long)digests[r],
                          (unsigned long long)second);
        TEST_CHECK(digests[r] == second);
        for (int i = 0; i < r; ++i)
            TEST_CHECK(digests[i] != digests[r]);
    }
}

static void matrix_20000x10984(void) {
    matrix_row(&matrix_sizes[0]);
}

static void matrix_1337x777(void) {
    matrix_row(&matrix_sizes[1]);
}

static void matrix_419x1999(void) {
    matrix_row(&matrix_sizes[2]);
}

static void matrix_640x480(void) {
    matrix_row(&matrix_sizes[3]);
}

/** At one rate each size gives its own digest. */
static void matrix_across_sizes(void) {
    uint64_t digests[MATRIX_SIZES];
    for (int s = 0; s < MATRIX_SIZES; ++s) {
        digests[s] = recorded(&matrix_sizes[s], matrix_rates[0], 0xA5);
        for (int i = 0; i < s; ++i)
            TEST_CHECK(digests[i] != digests[s]);
    }
}

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        void (*run)(void);
    } cases[] = {
        {"rows_tables", rows_tables},         {"rows_clamping", rows_clamping},
        {"rows_visibility", rows_visibility}, {"rows_apply_revert", rows_apply_revert},
        {"rows_unreadable", rows_unreadable}, {"bind_seats", bind_seats},
        {"bind_conflicts", bind_conflicts},   {"bind_pages", bind_pages},
        {"dialog_order", dialog_order},       {"dialog_churn", dialog_churn},
        {"notice_variants", notice_variants}, {"matrix_20000x10984", matrix_20000x10984},
        {"matrix_1337x777", matrix_1337x777}, {"matrix_419x1999", matrix_419x1999},
        {"matrix_640x480", matrix_640x480},   {"matrix_across_sizes", matrix_across_sizes},
    };
    /* "run <size> <hz> <fill> <folder>" writes the digest of one input of the matrix. A case name
     * runs that case, and a matrix case takes the folder of its runs. */
    if (argc == 6 && !strcmp(argv[1], "run")) {
        const unsigned long size = strtoul(argv[2], nullptr, 10);
        const unsigned hz = (unsigned)strtoul(argv[3], nullptr, 10);
        const int fill = (int)strtol(argv[4], nullptr, 10);
        TEST_CHECK(size < MATRIX_SIZES && hz > 0);
        setup();
        const uint64_t digest = run(&matrix_sizes[size], hz, fill);
        char path[1024];
        run_path(path, sizeof path, argv[5], matrix_sizes[size].label, hz, fill);
        Test_FreshWrite(path, &digest, sizeof digest);
        /* The run leaves what it opened to the process end. */
        TEST_CHECK(fflush(nullptr) == 0);
        _Exit(0);
    }
    TEST_CHECK(argc == 2 || argc == 3);
    s_runs = argc == 3 ? argv[2] : nullptr;
    setup();
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i)
        if (!strcmp(argv[1], cases[i].name)) {
            TEST_CHECK((argc == 3) == !strncmp(cases[i].name, "matrix_", 7));
            cases[i].run();
            teardown();
            return 0;
        }
    (void)fprintf(stderr, "unknown case %s\n", argv[1]);
    return 1;
}
