/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_options_determinism.c
 * @brief Every options page over the real rows, cvar table and config on a memory file system: the
 * defaults, each row turned past both ends, the slider levels, the page layout at the window size,
 * the credits roll at the tick rate and a save of config.cfg that loads back to the same bytes. The
 * cheats, the outputs and the credits text are stand ins.
 */
#include "../test_menu_steps.h"
#include "../test_text.h"
#include "PORT/MENU_SEAM.H"
#include "det.h"
#include "in_life.h"
#include "in_plugin.h"
#include "in_test_support.h"
#include "motech/config.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "test_audio_table.h"
#include "ui/screens/options_rows.h"
#include "../test_no_mods.h"
#include "ui/ui_screen.h"

enum {
    BOXES = 256,
    TURNS = 64,
    CHEATS = 64,
    CREDIT_LINES = 100,
    CREDIT_SECONDS = 2,
    FILE_BYTES = 16384
};

static int s_cheats[CHEATS];
static unsigned s_width, s_height;

static int cheat_is_on(int index) {
    return index >= 0 && index < CHEATS ? s_cheats[index] : 0;
}

static void cheat_set(int index, int on) {
    Test_Check(index >= 0 && index < CHEATS, "a cheat row names a cheat");
    s_cheats[index] = on;
}

static int cheat_is_locked(int index) {
    (void)index;
    return 0;
}

static void outputs(OptOutputs *out) {
    out->monitor_count = 2;
    Test_Text(out->monitor[0], sizeof out->monitor[0], "Panel");
    Test_Text(out->monitor[1], sizeof out->monitor[1], "Projector");
    out->display_w = s_width;
    out->display_h = s_height;
}

static const char *credits_line(int index) {
    static char line[16];
    if (index < 0 || index >= CREDIT_LINES) {
        return nullptr;
    }
    Test_Text(line, sizeof line, "NAME %d", index);
    return line;
}

/** Stands in for the reset of the binds and the input tuning. */
static bool controls_reset(void) { return true; }

/** Tells whether a row holds a setting it can turn. */
static bool turns(const OptRow *row) {
    return row->kind != OPT_ROW_LABEL && row->kind != OPT_ROW_CREDIT && row->kind != OPT_ROW_LINK &&
           row->kind != OPT_ROW_PRESET && row->kind != OPT_ROW_BACK;
}

/** Adds the value text of every row of every page. */
static void record_values(Det *det) {
    for (int p = 0; p < Options_PageCount(); p++) {
        const OptPage *page = Options_PageAt(p);
        for (int r = 0; r < page->count; r++) {
            if (!turns(&page->rows[r])) {
                continue;
            }
            char value[OPT_VALUE_BYTES] = {0};
            const int status = Options_RowValue(&page->rows[r], value, sizeof value);
            det_int(det, status);
            det_text(det, status == MOTECH_OK ? value : "");
            det_int(det, Options_RowIndex(&page->rows[r]));
            const float level = Options_RowLevel(&page->rows[r]);
            Test_Check(level >= 0.0f && level <= 1.0f, "a slider level stays on its track");
            det_bytes(det, &level, sizeof level);
        }
    }
}

/** Lays every page out at the window size and adds the boxes. */
static void record_layout(Det *det, const DetInput *input) {
    static MwuiBox boxes[BOXES];
    for (int p = 0; p < Options_PageCount(); p++) {
        int focus = 0;
        det_poison_stack(input->fill);
        const MwuiNode *root = Options_PageBuild(Options_PageAt(p), &focus);
        Test_Check(root != nullptr, "every page builds");
        memset(boxes, input->fill, sizeof boxes);
        const int count = mwui_layout(root, mwui_theme_shared(),
                                      (MwuiRect){0, 0, (float)input->width, (float)input->height},
                                      (float)input->height / 360.0f, boxes, BOXES);
        Test_Check(count > 0, "every page lays out");
        det_int(det, focus);
        for (int i = 0; i < count; i++) {
            det_int(det, boxes[i].node->id);
            det_int(det, boxes[i].focusable);
            det_bytes(det, &boxes[i].rect, sizeof boxes[i].rect);
        }
    }
}

/** Turns every row past one end and back part of the way, by the seed, and sets the slider levels.
 */
static void turn_rows(Det *det, int seed) {
    const int first = seed == 0 ? 1 : -1;
    for (int p = 0; p < Options_PageCount(); p++) {
        const OptPage *page = Options_PageAt(p);
        for (int r = 0; r < page->count; r++) {
            const OptRow *row = &page->rows[r];
            if (!turns(row)) {
                continue;
            }
            int status = MOTECH_OK;
            for (int i = 0; i < TURNS; i++) {
                status = Options_RowAdjust(row, first);
                det_int(det, status);
            }
            if (status == MOTECH_OK &&
                (row->kind == OPT_ROW_RANGE || row->kind == OPT_ROW_AUDIO_LEVEL)) {
                Test_Check(Options_RowLevel(row) == (first > 0 ? 1.0f : 0.0f),
                           "a slider turned past an end stays on it");
            }
            for (int i = 0; i <= seed + r % 3; i++) {
                det_int(det, Options_RowAdjust(row, -first));
            }
            det_int(det, Options_RowSetLevel(row, -0.5f));
            det_int(det, Options_RowSetLevel(row, 1.5f));
            det_int(det, Options_RowSetLevel(row, seed == 0 ? 0.25f : 0.75f));
        }
    }
}

/** Saves config.cfg, turns the rows elsewhere, loads the file back and saves again, which gives the
 * same bytes. */
static void save_and_restore(Det *det, int seed) {
    static char saved[FILE_BYTES];
    size_t size = 0;
    Test_Check(Options_Save() == MOTECH_OK, "the options save");
    const uint8_t *file = InTest_File(SYS_CONFIG_FILE, &size);
    if (file == nullptr || size == 0 || size >= sizeof saved) {
        abort(); /* config.cfg was not written, or outgrew the test */
    }
    memcpy(saved, file, size);
    saved[size] = '\0';
    det_bytes(det, saved, size);

    Det unused = {.value = 0};
    turn_rows(&unused, 1 - seed);
    size_t again = 0;
    Test_Check(Options_Save() == MOTECH_OK, "the turned options save");
    file = InTest_File(SYS_CONFIG_FILE, &again);
    Test_Check(file != nullptr && (again != size || memcmp(file, saved, size) != 0),
               "turned rows give another file");

    MoTechConfig *config = motech_engine_config(InTest_Engine());
    Test_Check(motech_config_load_text(config, saved) == MOTECH_OK, "config.cfg loads");
    Test_Check(Options_Save() == MOTECH_OK, "the restored options save");
    file = InTest_File(SYS_CONFIG_FILE, &again);
    Test_Check(file != nullptr && again == size && memcmp(file, saved, size) == 0,
               "a load of the saved file restores it byte for byte");
}

static void scenario(const DetInput *input, Det *det) {
    s_width = (unsigned)input->width;
    s_height = (unsigned)input->height;
    MoTechEngine *engine = InTest_Engine();
    const OptBinding binding = {.cvars = motech_engine_cvars(engine),
                                .config = motech_engine_config(engine),
                                .cheat_is_on = cheat_is_on,
                                .cheat_set = cheat_set,
                                .cheat_is_locked = cheat_is_locked,
                                .mods = TEST_NO_MODS,
                                .outputs = outputs,
                                .credits_line = credits_line,
                                .audio = test_audio_table,
                                .controls_reset = controls_reset};
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the rows bind");

    record_values(det);
    turn_rows(det, input->seed);
    record_values(det);
    record_layout(det, input);
    save_and_restore(det, input->seed);

    /* The roll moves by game frames, so two seconds reach another line at each tick rate. */
    Options_CreditsReset();
    for (int tick = 0; tick < CREDIT_SECONDS * input->hz; tick++) {
        Options_CreditsStep(MENU_STEP);
    }
    int focus = 0;
    const MwuiNode *credits = Options_PageBuild(Options_PageFind(OPT_PAGE_CREDITS), &focus);
    Test_Check(credits != nullptr, "the credits page builds");
    static MwuiBox boxes[BOXES];
    const int count =
        mwui_layout(credits, mwui_theme_shared(), (MwuiRect){0, 0, 640, 480}, 1.0f, boxes, BOXES);
    for (int i = 0; i < count; i++) {
        const char *key = boxes[i].node->text_key;
        det_text(det, key ? key : "");
    }
    const OptPage *page = Options_PageFind(OPT_PAGE_CREDITS);
    for (int r = 0; r < page->count; r++) {
        char value[OPT_VALUE_BYTES] = {0};
        if (page->rows[r].kind == OPT_ROW_CREDIT &&
            Options_RowValue(&page->rows[r], value, sizeof value) == MOTECH_OK) {
            det_text(det, value);
        }
    }
}

/**
 * Runs the options checks over the determinism matrix.
 * @return 0 when every check passed
 */
int main(int argc, char **argv) {
    MoTechEngine *engine = InTest_Engine();
    Test_Check(engine != nullptr && Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK,
               "the cvar table registers");
    s_test_devices[0] = "Speakers";
    s_test_device_count = 1;
    Test_Check(test_audio_table_open(motech_engine_cvars(engine)) == MOTECH_OK,
               "the audio options table opens");
    const MoTechPluginInfo info = IN_Plugin();
    Test_Check(motech_engine_register_plugin(engine, &info) == MOTECH_OK,
               "the input plugin registers");
    UI_ScreensOptions();
    det_matrix(argc, argv, "options", scenario, (DetReads){.size = true, .rate = true});
    test_audio_table_close();
    IN_Shutdown();
    InTest_Destroy();
    return 0;
}
