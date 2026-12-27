/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options row tables over the real cvar table: every page registers and builds, tabbed pages switch sections cleanly,
 * frame interpolation is absent from Video Options, the original preset and the picture settings, percentages show %, and r_smp
 * stays an Experimental toggle that defaults to 0 under Enhanced Options. Every check runs with r_smp 0 and again with 1. */
#include "motech/audio.h"
#include "motech/cvar.h"
#include "qcommon/com_threads.h"
#include "sys/sys_cvars.h"
#include "test_audio_table.h"
#include "test_check.h"
#include "test_matrix.h"

#include <string.h>

#include "audio/s_events.h"
#include "game/include/PORT/MENU_SEAM.H"
#include "ui/screens/options_rows.h"
#include "ui/ui_screen.h"

static int s_registered, s_opened, s_closed, s_refreshed, s_cues, s_fades, s_tracks;
static UI_ScreenDef s_defs[16];
static int s_cheats[4];
/* The longest window side the window size cvars take. */
enum { WINDOW_SIDE_MAX = 100000 };

/* Writes a monitor or device name into an output slot, whole or as a failed check. */
static void set_name(char slot[OPT_OUTPUT_NAME], const char *name) {
    const int length = snprintf(slot, OPT_OUTPUT_NAME, "%s", name);
    Test_Check(length >= 0 && length < OPT_OUTPUT_NAME, "the output name fits its slot");
}

int UI_ScreenRegister(const UI_ScreenDef *def) {
    s_defs[s_registered++] = *def;
    return MOTECH_OK;
}
/** The screen an owner registered, or nullptr. */
static const UI_ScreenDef *screen_of(int owner) {
    for (int i = 0; i < s_registered; ++i)
        if (s_defs[i].owner == owner)
            return &s_defs[i];
    return nullptr;
}
int UI_ScreenOpen(int owner) { s_opened = owner; return MOTECH_OK; }
int UI_ScreenClose(int owner) { s_closed = owner; return MOTECH_OK; }
int UI_ScreenRefresh(int owner) { (void)owner; ++s_refreshed; return MOTECH_OK; }
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)source; (void)voice;
    s_cues += cue == OPT_CUE_TICK;
    return MOTECH_OK;
}
int S_MusicFade(float gain, uint32_t milliseconds) { (void)gain; (void)milliseconds; ++s_fades; return MOTECH_OK; }
int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)gain; (void)loop;
    s_tracks += track == OPT_TRACK_MENU;
    return MOTECH_OK;
}
static bool s_paused;
static const OptRow *s_mirrored;
bool G_MatchPaused(void) { return s_paused; }
int G_OptionRowMirror(const OptRow *row) { s_mirrored = row; return MOTECH_OK; }
static int cheat_is_on(int index) { return s_cheats[index]; }
static void cheat_set(int index, int on) { s_cheats[index] = on; }
static int s_locked;
static int cheat_is_locked(int index) { return index < s_locked; }
static OptOutputs s_machine;
static void outputs(OptOutputs *out) { *out = s_machine; }
/* Twelve lines, so a roll of ten moves up twice. */
static const char *credits_line(int index) {
    static const char *const lines[] = {"        TEAM", "", "TWO", "THREE", "FOUR", "FIVE", "SIX",
                                        "SEVEN",        "EIGHT", "NINE", "TEN", "ELEVEN", nullptr};
    Test_Check(index >= 0 && index <= 12, "the roll never reads past the end of the credits");
    return lines[index];
}

static const OptRow *row_named(int owner, const char *caption, int *id) {
    const OptPage *page = Options_PageFind(owner);
    for (int i = 0; page && i < page->count; ++i)
        if (Options_RowCaption(&page->rows[i]) && !strcmp(Options_RowCaption(&page->rows[i]), caption)) {
            *id = i + 1;
            return &page->rows[i];
        }
    return nullptr;
}

/**
 * Finds the node of a row in the tree a page builds now.
 * @param owner Page owner id.
 * @param id Row id.
 * @param focus Holds the kept cursor and receives the cursor of the page.
 * @return The node, or nullptr when the active tab does not show the row.
 */
static const MwuiNode *node_of(int owner, int id, int *focus) {
    const MwuiNode *root = Options_PageBuild(Options_PageFind(owner), focus);
    for (int i = 0; root && i < root->child_count; ++i)
        if (root->children[i].id == id)
            return &root->children[i];
    return nullptr;
}

/**
 * Checks the text a row shows.
 * @param row Row table entry.
 * @param want The text.
 */
static void reads(const OptRow *row, const char *want) {
    char text[OPT_VALUE_BYTES] = "";
    const int status = Options_RowValue(row, text, sizeof text);
    if (status != MOTECH_OK || strcmp(text, want) != 0)
        (void)fprintf(stderr, "row reads '%s' (status %d), wanted '%s'\n", text, status, want);
    Test_Check(status == MOTECH_OK && !strcmp(text, want), "the row reads its setting");
}

/**
 * Checks the text of a cvar.
 * @param cvars Registry.
 * @param name Cvar name.
 * @param want The text.
 */
static void holds(MoTechCvarRegistry *cvars, const char *name, const char *want) {
    const char *text = motech_cvar_find(cvars, name)->string;
    if (strcmp(text, want) != 0)
        (void)fprintf(stderr, "%s holds '%s', wanted '%s'\n", name, text, want);
    Test_Check(!strcmp(text, want), "the cvar holds the setting");
}

/**
 * Changes a setting through the options action.
 * @param owner Page owner id.
 * @param id Row id.
 * @param delta Minus one or one.
 * @return The status of the action.
 */
static int turn(int owner, int id, int delta) {
    return G_MenuOptionsAction(owner, &(MwuiAction){MWUI_ACT_ADJUST, id, delta, 0, 0});
}

/**
 * RESOLUTION, FRAME LIMIT, SYNC and MONITOR on the Display tab.
 * @param cvars Registry.
 */
static void check_display(MoTechCvarRegistry *cvars) {
    char past[OPT_VALUE_BYTES];
    int size_id = 0, limit_id = 0, sync_id = 0, monitor_id = 0, focus = 0;
    const OptRow *size = row_named(20002, "RESOLUTION:", &size_id);
    const OptRow *limit = row_named(20002, "FRAME LIMIT:", &limit_id);
    const OptRow *sync = row_named(20002, "SYNC:", &sync_id);
    const OptRow *monitor = row_named(20002, "MONITOR:", &monitor_id);
    Test_Check(size && limit && sync && monitor && size->section == 0 && limit->section == 0 && sync->section == 0 &&
                   monitor->section == 0,
               "the Display tab shows the resolution, the frame limit, the sync and the monitor");
    Options_TabReset(Options_PageFind(20002));

    /* Outside a window the resolution is the display's own: shown, greyed and refused. */
    s_machine = (OptOutputs){.monitor_count = 2, .display_w = 2560, .display_h = 1440};
    set_name(s_machine.monitor[0], "DELL U2720Q");
    set_name(s_machine.monitor[1], "Samsung Odyssey G9 Ultra Wide");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_FULLSCREEN, "1") == MOTECH_OK, "borderless sets");
    Test_Check(node_of(20002, size_id, &focus)->disabled, "the resolution is greyed outside a window");
    reads(size, "AUTO 2560X1440");
    Test_Check(turn(20002, size_id, 1) == MOTECH_ERR_UNSUPPORTED &&
                   Options_RowSetLevel(size, 1.0f) == MOTECH_ERR_UNSUPPORTED,
               "a greyed resolution refuses a turn and a level");
    holds(cvars, SYS_CVAR_WINDOW_WIDTH, "0");

    /* The monitor reads its number and name, cut to its column, and steps around. */
    Test_Check(!node_of(20002, monitor_id, &focus)->disabled && node_of(20002, monitor_id, &focus)->kind == MWUI_CHOICE,
               "the monitor is a list and no slider");
    reads(monitor, "1: DELL U2720Q");
    Test_Check(turn(20002, monitor_id, 1) == MOTECH_OK, "the monitor turns");
    holds(cvars, SYS_CVAR_DISPLAY, "1");
    reads(monitor, "2: SAMSUNG ODYSSEY G...");
    Test_Check(turn(20002, monitor_id, 1) == MOTECH_OK, "the monitor wraps");
    holds(cvars, SYS_CVAR_DISPLAY, "0");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_DISPLAY, "5") == MOTECH_OK, "a monitor that is gone stays saved");
    reads(monitor, "6: NOT CONNECTED");
    Test_Check(turn(20002, monitor_id, -1) == MOTECH_OK, "a monitor that is gone turns to the first");
    holds(cvars, SYS_CVAR_DISPLAY, "0");
    s_machine.monitor_count = 1;
    Test_Check(node_of(20002, monitor_id, &focus)->disabled && turn(20002, monitor_id, 1) == MOTECH_ERR_UNSUPPORTED,
               "one monitor is greyed");
    reads(monitor, "1: DELL U2720Q");
    s_machine = (OptOutputs){0};
    Test_Check(node_of(20002, monitor_id, &focus)->disabled, "no monitor is greyed");
    reads(monitor, "NONE");
    reads(size, "AUTO");

    /* In a window the resolution steps through its sizes, both cvars at once, and the monitor is greyed. */
    s_machine = (OptOutputs){.monitor_count = 2};
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_FULLSCREEN, "0") == MOTECH_OK, "windowed sets");
    Test_Check(!node_of(20002, size_id, &focus)->disabled && node_of(20002, monitor_id, &focus)->disabled,
               "a window frees the resolution and greys the monitor");
    reads(size, "AUTO");
    Test_Check(turn(20002, size_id, 1) == MOTECH_OK, "the automatic size steps to the first fixed one");
    reads(size, "640X480");
    Test_Check(turn(20002, size_id, 1) == MOTECH_OK, "the resolution steps up");
    reads(size, "960X720");
    holds(cvars, SYS_CVAR_WINDOW_WIDTH, "960");
    holds(cvars, SYS_CVAR_WINDOW_HEIGHT, "720");
    Test_Check(turn(20002, size_id, -1) == MOTECH_OK && turn(20002, size_id, -1) == MOTECH_OK, "it steps down");
    reads(size, "AUTO");
    holds(cvars, SYS_CVAR_WINDOW_WIDTH, "0");
    holds(cvars, SYS_CVAR_WINDOW_HEIGHT, "0");
    Test_Check(turn(20002, size_id, -1) == MOTECH_OK, "it wraps down");
    reads(size, "3840X2160");
    Test_Check(turn(20002, size_id, 1) == MOTECH_OK, "it wraps up");
    reads(size, "AUTO");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_WINDOW_WIDTH, "1700") == MOTECH_OK &&
                   motech_cvar_set(cvars, SYS_CVAR_WINDOW_HEIGHT, "1000") == MOTECH_OK,
               "a size of no entry sets");
    reads(size, "1700X1000");
    Test_Check(turn(20002, size_id, -1) == MOTECH_OK, "a size of no entry steps to its neighbour");
    reads(size, "1600X900");
    Test_Check(Options_RowSetLevel(size, 0.0f) == MOTECH_OK, "a level picks a size");
    reads(size, "AUTO");

    /* The frame limit names each cap and turns the unlock on, since a cap holds only with it. */
    static const char *const names[] = {"AUTO", "30 FPS (ORIGINAL)", "60 FPS", "120 FPS", "UNLIMITED"};
    static const char *const caps[] = {"auto", "30", "60", "120", "max"};
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_FPS_CAP, "60") == MOTECH_OK &&
                   motech_cvar_set(cvars, SYS_CVAR_FPS_UNLOCK, "0") == MOTECH_OK,
               "a cap that does not hold sets");
    for (int i = 0; i < 5; ++i) {
        reads(limit, names[i]);
        Test_Check(turn(20002, limit_id, 1) == MOTECH_OK, "the frame limit turns");
        holds(cvars, SYS_CVAR_FPS_CAP, caps[(i + 1) % 5]);
        holds(cvars, SYS_CVAR_FPS_UNLOCK, "1");
    }
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_FPS_CAP, "144") == MOTECH_OK, "a cap of no entry sets");
    reads(limit, "144 FPS");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_FPS_CAP, "0") == MOTECH_OK, "a cap of zero sets");
    reads(limit, "UNLIMITED");
    Test_Check(turn(20002, limit_id, 1) == MOTECH_OK, "unlimited wraps");
    reads(limit, "AUTO");

    /* SYNC is one row over the vsync and the variable refresh cvars and never writes a pair the display refuses. */
    static const char *const syncs[][3] = {{"OFF", "0", "0"}, {"VSYNC", "1", "0"}, {"VARIABLE", "1", "1"}};
    Test_Check(!row_named(20002, "VSYNC:", &(int){0}) && !row_named(20002, "VARIABLE REFRESH:", &(int){0}),
               "vsync and variable refresh have no row of their own");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_VSYNC, "0") == MOTECH_OK && motech_cvar_set(cvars, SYS_CVAR_VRR, "0") == MOTECH_OK,
               "no wait sets");
    for (int i = 0; i < 6; ++i) {
        reads(sync, syncs[i % 3][0]);
        holds(cvars, SYS_CVAR_VSYNC, syncs[i % 3][1]);
        holds(cvars, SYS_CVAR_VRR, syncs[i % 3][2]);
        Test_Check(turn(20002, sync_id, 1) == MOTECH_OK, "the sync turns");
    }
    Test_Check(turn(20002, sync_id, -1) == MOTECH_OK, "it turns back past off");
    reads(sync, "VARIABLE");
    Test_Check(Options_RowSetLevel(sync, 0.5f) == MOTECH_OK, "a level picks a sync");
    reads(sync, "VSYNC");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_VSYNC, "0") == MOTECH_OK && motech_cvar_set(cvars, SYS_CVAR_VRR, "1") == MOTECH_OK,
               "a pair of no entry sets on the console");
    Test_Check(Options_RowValue(sync, past, sizeof past) == MOTECH_ERR_INVALID, "it is no sync");
    Test_Check(turn(20002, sync_id, 1) == MOTECH_OK, "it turns to the first entry");
    reads(sync, "OFF");

    /* Every rate of the matrix holds as a cap and reads on the row. */
    for (size_t i = 0; i < TEST_MATRIX_RATE_COUNT; ++i) {
        char cap[16], want[32];
        const unsigned hz = test_matrix_rates[i].hz;
        (void)snprintf(cap, sizeof cap, "%u", hz);
        (void)snprintf(want, sizeof want, hz == 30 ? "%u FPS (ORIGINAL)" : "%u FPS", hz);
        Test_Check(motech_cvar_set(cvars, SYS_CVAR_FPS_CAP, cap) == MOTECH_OK, "a matrix rate sets");
        reads(limit, want);
    }

    /* Every size of the matrix reads on the row. A side past the window limit is refused and changes nothing. */
    (void)snprintf(past, sizeof past, "%d", WINDOW_SIDE_MAX + 1);
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_WINDOW_WIDTH, past) != MOTECH_OK, "a side too long is refused");
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        char width[16], height[16];
        const TestMatrixSize *entry = &test_matrix_sizes[i];
        (void)snprintf(width, sizeof width, "%u", entry->width);
        (void)snprintf(height, sizeof height, "%u", entry->height);
        char want[32];
        (void)snprintf(want, sizeof want, "%sX%s", width, height);
        Test_Check(motech_cvar_set(cvars, SYS_CVAR_WINDOW_WIDTH, width) == MOTECH_OK &&
                       motech_cvar_set(cvars, SYS_CVAR_WINDOW_HEIGHT, height) == MOTECH_OK,
                   "a matrix size sets");
        reads(size, want);
    }
}

/** The cvars of the picture settings: render resolution, anti-aliasing method and level, blur and texture filter. */
static const char *const k_picture_cvars[] = {"r_renderLines", "r_aaMethod", "r_msaa", "r_renderScaleSmooth",
                                              "r_textureFilter"};
enum { PICTURE_CVARS = sizeof k_picture_cvars / sizeof k_picture_cvars[0] };

/**
 * Copies the texts of the picture cvars.
 * @param cvars Registry.
 * @param out Receives one text for each.
 */
static void picture_read(const MoTechCvarRegistry *cvars, char out[PICTURE_CVARS][16]) {
    for (int i = 0; i < PICTURE_CVARS; ++i)
        (void)snprintf(out[i], sizeof out[i], "%s", motech_cvar_find(cvars, k_picture_cvars[i])->string);
}

/**
 * The original preset, the render resolution beside the resolution and the picture rows of the Picture tab.
 * @param cvars Registry.
 */
static void check_picture(MoTechCvarRegistry *cvars) {
    static const struct {
        const char *caption;
        const char *cvar;
        int tab;
        int count;
        const char *values[5];
        const char *labels[5];
    } rows[] = {
        {"RENDER RESOLUTION:", "r_renderLines", 0, 5, {"0", "240", "480", "720", "1080"},
         {"WINDOW", "240P (ORIGINAL)", "480P", "720P", "1080P"}},
        {"AA METHOD:", "r_aaMethod", 2, 2, {"msaa", "ssaa"}, {"MSAA", "SUPERSAMPLE"}},
        {"AA LEVEL:", "r_msaa", 2, 4, {"0", "2", "4", "8"}, {"OFF", "2X", "4X", "8X"}},
        {"TEXTURE FILTER:", "r_textureFilter", 2, 3, {"0", "1", "2"},
         {"N64 3-POINT", "SMOOTH (BILINEAR)", "SHARP (NEAREST)"}},
        {"VI BLUR:", "r_renderScaleSmooth", 2, 2, {"0", "1"}, {"OFF", "ON"}},
    };
    static const char *const want[PICTURE_CVARS] = {"240", "msaa", "4", "1", "0"};
    int preset_id = 0, lines_id = 0, id = 0, focus = 0;
    const OptRow *preset = row_named(20002, "ORIGINAL PRESET", &preset_id);
    Test_Check(preset && preset->section == 2 && preset->preset && !preset->cvar, "the preset is a button with no cvar");
    Test_Check(Options_TabSet(Options_PageFind(20002), 2) == MOTECH_OK, "the Picture tab shows");
    Test_Check(node_of(20002, preset_id, &focus)->kind == MWUI_BUTTON, "the preset draws as a button");
    Test_Check(Options_RowSetLevel(preset, 1.0f) == MOTECH_ERR_INVALID, "a button holds no level");

    /* Each row turns through every value both ways and moves no other setting. */
    for (size_t r = 0; r < sizeof rows / sizeof rows[0]; ++r) {
        const OptRow *row = row_named(20002, rows[r].caption, &id);
        Test_Check(row && row->section == rows[r].tab && !strcmp(row->cvar, rows[r].cvar), "the row stands on its tab");
        Test_Check(motech_cvar_set(cvars, rows[r].cvar, rows[r].values[0]) == MOTECH_OK, "the row starts at its first");
        char before[PICTURE_CVARS][16], after[PICTURE_CVARS][16];
        picture_read(cvars, before);
        for (int step = 1; step <= rows[r].count * 2; ++step) {
            const int delta = step <= rows[r].count ? 1 : -1;
            const int at = step <= rows[r].count ? step % rows[r].count
                                                 : (rows[r].count * 2 - step) % rows[r].count;
            Test_Check(turn(20002, id, delta) == MOTECH_OK, "the row turns");
            holds(cvars, rows[r].cvar, rows[r].values[at]);
            reads(row, rows[r].labels[at]);
            picture_read(cvars, after);
            for (int c = 0; c < PICTURE_CVARS; ++c)
                Test_Check(!strcmp(k_picture_cvars[c], rows[r].cvar) || !strcmp(before[c], after[c]),
                           "a turned setting moves no other");
        }
    }

    /* One press writes exactly the original console's values, whatever stood before, and leaves the rest alone. */
    static const char *const messy[PICTURE_CVARS] = {"1080", "ssaa", "8", "0", "2"};
    for (int i = 0; i < PICTURE_CVARS; ++i)
        Test_Check(motech_cvar_set(cvars, k_picture_cvars[i], messy[i]) == MOTECH_OK, "other settings stand");
    const int refreshed = s_refreshed;
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ACTIVATE, preset_id, 0, 0, 0}) == MOTECH_OK &&
                   s_refreshed == refreshed + 1,
               "the preset applies and the page refreshes");
    for (int i = 0; i < PICTURE_CVARS; ++i)
        holds(cvars, k_picture_cvars[i], want[i]);
    Test_Check(turn(20002, preset_id, 1) == MOTECH_OK, "a second press holds the same values");
    for (int i = 0; i < PICTURE_CVARS; ++i)
        holds(cvars, k_picture_cvars[i], want[i]);

    /* One row sets the size of the picture. It stands under the size of the window. */
    Test_Check(!row_named(20002, "RENDER SCALE:", &id), "the render scale is gone");
    Test_Check(row_named(20002, "RENDER RESOLUTION:", &lines_id) && row_named(20002, "RESOLUTION:", &id) && lines_id == id + 1,
               "the render resolution stands under the resolution");
    Test_Check(Options_TabSet(Options_PageFind(20002), 0) == MOTECH_OK && !node_of(20002, lines_id, &focus)->disabled,
               "fixed lines grey nothing");

    /* The settings stay ordinary rows after the preset. */
    const OptRow *level = row_named(20002, "AA LEVEL:", &id);
    Test_Check(turn(20002, id, -1) == MOTECH_OK, "the level turns after the preset");
    reads(level, "2X");
    holds(cvars, "r_renderLines", "240");
    holds(cvars, "r_renderScaleSmooth", "1");
    Test_Check(motech_cvar_set(cvars, "r_renderLines", "0") == MOTECH_OK, "the lines of the window set");

    /* A value outside a setting is refused and the setting stays. */
    static const struct {
        const char *cvar, *value;
    } bad[] = {{"r_renderLines", "241"}, {"r_renderLines", "-240"}, {"r_renderLines", "20000"},
               {"r_renderLines", ""},    {"r_aaMethod", "fxaa"},    {"r_aaMethod", "MSAA"},
               {"r_msaa", "1"},          {"r_msaa", "3"},           {"r_msaa", "16"},
               {"r_renderScaleSmooth", "2"}, {"r_textureFilter", "3"}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        char before[16];
        (void)snprintf(before, sizeof before, "%s", motech_cvar_find(cvars, bad[i].cvar)->string);
        Test_Check(motech_cvar_set(cvars, bad[i].cvar, bad[i].value) != MOTECH_OK, "a bad value is refused");
        holds(cvars, bad[i].cvar, before);
    }

    /* A preset naming a cvar that is not registered writes nothing. */
    static const OptPresetValue broken[] = {{"r_renderLines", "1080"}, {"no_such_cvar", "1"}, {nullptr, nullptr}};
    const OptRow ghost = {.kind = OPT_ROW_CHOICE, .caption = {.text = "GHOST"}, .preset = broken};
    Test_Check(Options_RowAdjust(&ghost, 1) == MOTECH_ERR_NOT_FOUND, "a broken preset is refused");
    holds(cvars, "r_renderLines", "0");
    Options_TabReset(Options_PageFind(20002));
}

/**
 * AUDIO DEVICE on the Audio Output page.
 * @param cvars Registry.
 */
static void check_audio_device(MoTechCvarRegistry *cvars) {
    int id = 0, focus = 0;
    const OptRow *device = row_named(20034, "AUDIO DEVICE:", &id);
    s_test_devices[0] = "USB Headset";
    s_test_devices[1] = "Caf\xC3\xA9 Speakers";
    s_test_device_count = 2;
    Test_Check(device && id == 1 && node_of(20034, id, &focus)->kind == MWUI_CHOICE, "the audio device leads its page");
    reads(device, "AUTO");
    Test_Check(turn(20034, id, 1) == MOTECH_OK, "the device turns");
    holds(cvars, MOTECH_CVAR_S_DEVICE, "USB Headset");
    reads(device, "USB HEADSET");
    Test_Check(turn(20034, id, 1) == MOTECH_OK, "the device turns again");
    holds(cvars, MOTECH_CVAR_S_DEVICE, "Caf\xC3\xA9 Speakers");
    reads(device, "CAF? SPEAKERS");
    s_test_device_count = 0;
    reads(device, "CAF? SPEAKERS");
    Test_Check(turn(20034, id, 1) == MOTECH_OK, "an unplugged device turns to AUTO");
    holds(cvars, MOTECH_CVAR_S_DEVICE, "auto");
    Test_Check(turn(20034, id, -1) == MOTECH_OK, "with no device AUTO is the one entry");
    holds(cvars, MOTECH_CVAR_S_DEVICE, "auto");
}

/**
 * Every audio row applies at once through the table, and without open audio each one is greyed and refused.
 * @param cvars Registry.
 */
static void check_audio_rows(MoTechCvarRegistry *cvars) {
    static const struct {
        const char *caption, *cvar, *before, *after, *stored;
    } rows[] = {
        {"SPEAKERS:", MOTECH_CVAR_S_SPEAKERS, "AUTO", "HEADPHONES", "headphones"},
        {"MUTE IN BACKGROUND:", MOTECH_CVAR_S_MUTEUNFOCUSED, "OFF", "ON", "1"},
        {"AUDIO BUFFER:", MOTECH_CVAR_S_LATENCY, "BALANCED", "SAFE", "safe"},
    };
    int id = 0, focus = 0;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        const OptRow *row = row_named(20034, rows[i].caption, &id);
        Test_Check(row != nullptr, "the audio output page shows the row");
        reads(row, rows[i].before);
        Test_Check(turn(20034, id, 1) == MOTECH_OK, "the row turns");
        reads(row, rows[i].after);
        holds(cvars, rows[i].cvar, rows[i].stored);
    }
    static const char *const levels[] = {"MASTER:", "EFFECTS:", "MUSIC:", "VOICE:"};
    for (size_t i = 0; i < sizeof levels / sizeof levels[0]; ++i) {
        const OptRow *row = row_named(20028, levels[i], &id);
        Test_Check(row && node_of(20028, id, &focus)->kind == MWUI_SLIDER, "each volume is a slider");
        Test_Check(Options_RowSetLevel(row, 0.62f) == MOTECH_OK, "a level sets the volume");
        reads(row, "60%");
    }
    MoTechAudioOptions *table = s_test_table;
    s_test_table = nullptr;
    const OptRow *master = row_named(20028, "MASTER:", &id);
    Test_Check(node_of(20028, id, &focus)->disabled && turn(20028, id, 1) == MOTECH_ERR_UNSUPPORTED &&
                   Options_RowSetLevel(master, 1.0f) == MOTECH_ERR_UNSUPPORTED && Options_RowLevel(master) == 0.0f,
               "with no audio open a volume is greyed and refused");
    reads(master, "NO AUDIO");
    s_test_table = table;
}

/** The rows, cursor and locks of Cheats, and the credits roll it opens. */
static void check_cheats_page(void) {
    static const char *const captions[] = {"ALL WEAPONS:",       "UNLIMITED AMMO:",     "ALL CHARACTERS:", "EXTRA MODES:",
                                           "ENABLE ALL CHEATS:", "ENABLE ALL UNLOCKS:", "CREDITS",         "GO BACK"};
    const OptPage *cheats = Options_PageFind(20032);
    const OptPage *credits = Options_PageFind(OPT_PAGE_CREDITS);
    char text[OPT_VALUE_BYTES];
    int id = 0, focus = 0;
    Test_Check(cheats->count == 8, "cheats has six toggles, CREDITS and GO BACK");
    for (int i = 0; i < cheats->count; ++i)
        Test_Check(!strcmp(Options_RowCaption(&cheats->rows[i]), captions[i]), "the cheats rows stand in order");
    Test_Check(Options_PageBuild(cheats, &focus) && focus == 8, "cheats opens on GO BACK");
    focus = 3;
    Test_Check(Options_PageBuild(cheats, &focus) && focus == 3, "a rebuilt page keeps its cursor");
    s_locked = 3;
    Test_Check(node_of(20032, 3, &focus)->disabled && !node_of(20032, 4, &focus)->disabled, "a locked cheat is greyed");
    focus = 3;
    Test_Check(Options_PageBuild(cheats, &focus) && focus == 8, "a cursor on a row that was greyed goes to GO BACK");
    s_locked = 0;

    row_named(20032, "CREDITS", &id);
    Test_Check(G_MenuOptionsAction(20032, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0, 0}) == MOTECH_OK &&
                   s_opened == OPT_PAGE_CREDITS,
               "CREDITS opens the credits");
    focus = 0;
    const MwuiNode *root = Options_PageBuild(credits, &focus);
    Test_Check(root && root->child_count == OPT_CREDITS_SHOWN + 1 && focus == OPT_CREDITS_SHOWN + 1,
               "credits shows ten lines and stands on GO BACK");
    const UI_ScreenDef *screen = screen_of(OPT_PAGE_CREDITS);
    Test_Check(screen != nullptr, "the credits screen is registered");
    for (int i = 0; i < OPT_CREDITS_SHOWN; ++i)
        Test_Check(root->children[i].kind == MWUI_LABEL && screen->text(screen->state, root->children[i].text_key),
                   "each credits line is a label with a text");
    Options_CreditsReset();
    reads(&credits->rows[0], "TEAM");
    reads(&credits->rows[9], "NINE");
    for (int i = 1; i < OPT_CREDITS_TICKS; ++i)
        Options_CreditsTick();
    reads(&credits->rows[0], "TEAM");
    Options_CreditsTick();
    Test_Check(Options_RowValue(&credits->rows[0], text, sizeof text) == MOTECH_OK && !text[0], "the roll moves up a line");
    for (int i = 0; i < OPT_CREDITS_TICKS * 5; ++i)
        Options_CreditsTick();
    reads(&credits->rows[0], "TWO");
    reads(&credits->rows[9], "ELEVEN");
    Options_CreditsReset();
    reads(&credits->rows[0], "TEAM");
}

/**
 * ENHANCED MENUS is the one row of its cvar, on the Interface tab.
 * @param cvars Registry.
 */
static void check_enhanced_menus(const MoTechCvarRegistry *cvars) {
    int rows = 0;
    Test_Check(motech_cvar_find(cvars, SYS_CVAR_ENHANCED_MENUS) != nullptr, "the enhanced menus have a cvar");
    for (int p = 0; p < Options_PageCount(); ++p)
        for (int r = 0; r < Options_PageAt(p)->count; ++r) {
            const OptRow *row = &Options_PageAt(p)->rows[r];
            if (row->cvar && !strcmp(row->cvar, SYS_CVAR_ENHANCED_MENUS))
                rows += Options_PageAt(p)->owner == 20002 && row->section == 3 ? 1 : 100;
        }
    Test_Check(rows == 1, "one row changes them");
}

/**
 * THREADED PRESENT turns both ways from its start setting, and the threading settings follow each turn.
 * @param cvars Registry.
 * @param threaded The setting the run started with.
 * @param id Row id on Video Options.
 * @param row The row.
 */
static void check_smp_turns(MoTechCvarRegistry *cvars, bool threaded, int id, const OptRow *row) {
    static const char *const values[] = {"0", "1"};
    static const char *const shown[] = {"OFF", "ON"};
    static const MwuiActionKind kinds[] = {MWUI_ACT_ACTIVATE, MWUI_ACT_ADJUST};
    reads(row, shown[threaded]);
    bool state = threaded;
    for (int i = 0; i < 2; ++i) {
        state = !state;
        Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){kinds[i], id, -1, 0, 0}) == MOTECH_OK, "r_smp turns");
        holds(cvars, SYS_CVAR_SMP, values[state]);
        reads(row, shown[state]);
        Com_ThreadingSettings settings;
        Test_Check(Com_ThreadingSettingsRead(cvars, &settings) && settings.smp == state,
                   "the threading settings follow the menu");
    }
}

/**
 * Runs every menu check with r_smp at one setting.
 * @param threaded r_smp for the run.
 */
static void check_menus(bool threaded) {
    static const int owners[] = {4, 6, 13, 28, 20001, 20002, 20005, 20028, 20029, 20030, 20032, 20033, 20034};
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    char text[OPT_VALUE_BYTES];
    int id = 0, focus = 0;
    s_registered = s_opened = s_closed = s_refreshed = s_cues = s_fades = s_tracks = s_locked = 0;
    memset(s_cheats, 0, sizeof s_cheats);
    s_paused = false;
    s_mirrored = nullptr;
    s_machine = (OptOutputs){0};
    for (int p = 0; p < Options_PageCount(); ++p)
        Options_TabReset(Options_PageAt(p));
    Test_Check(Sys_CvarsRegister(cvars) == MOTECH_OK, "the cvar table registers");
    holds(cvars, SYS_CVAR_SMP, "0"); /* the default of a fresh table */
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_SMP, threaded ? "1" : "0") == MOTECH_OK, "r_smp sets for the run");
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_VOLUME, "1") == MOTECH_OK &&
                   motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "1") == MOTECH_OK,
               "the table holds the volume cvars with no audio open");
    s_test_device_count = 0;
    Test_Check(test_audio_table_open(cvars) == MOTECH_OK, "the audio options table opens on the registry");
    /* Every real option of every page is backed by a cvar of the table, so no page refuses its frame for a missing setting. */
    for (int p = 0; p < Options_PageCount(); ++p) {
        for (int r = 0; r < Options_PageAt(p)->count; ++r) {
            const OptRow *row = &Options_PageAt(p)->rows[r];
            const bool valued = row->kind == OPT_ROW_TOGGLE || row->kind == OPT_ROW_RANGE || row->kind == OPT_ROW_CHOICE ||
                                row->kind == OPT_ROW_AUDIO_LEVEL || row->kind == OPT_ROW_AUDIO;
            Test_Check(!valued || row->preset || (row->cvar && motech_cvar_find(cvars, row->cvar)),
                       "every option row but a preset has a cvar");
        }
    }
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_FPS_UNLOCK)->string, "1"), "the frame rate unlock defaults on");
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_FPS_CAP)->string, "max"), "the frame limit defaults to UNLIMITED");
    Test_Check(Options_Bind(&(OptBinding){.cvars = cvars}) == MOTECH_ERR_INVALID, "a binding with no config is refused");
    static int config_stand_in;
    OptBinding binding = {.cvars = cvars, .config = (MoTechConfig *)&config_stand_in,
                          .cheat_is_on = cheat_is_on, .cheat_set = cheat_set, .cheat_is_locked = cheat_is_locked,
                          .outputs = outputs, .credits_line = credits_line, .audio = test_audio_table};
    OptBinding partial = binding;
    partial.outputs = nullptr;
    Test_Check(Options_Bind(&partial) == MOTECH_ERR_INVALID, "a binding with no outputs is refused");
    partial = binding;
    partial.audio = nullptr;
    Test_Check(Options_Bind(&partial) == MOTECH_ERR_INVALID, "a binding with no audio hook is refused");
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the rows bind");

    UI_ScreensOptions();
    Test_Check(s_registered == 13, "thirteen options screens register");
    for (int i = 0; i < 13; ++i) {
        const OptPage *page = Options_PageFind(owners[i]);
        Test_Check(page && s_defs[i].owner == owners[i], "each owner has a page and a screen");
        Test_Check(s_defs[i].backdrop == UI_BACKDROP_ROCK && s_defs[i].layer == UI_LAYER_MENU,
                   "each options page is on the menu layer over solid rock, so a paused match never shows");
        focus = 0;
        const MwuiNode *root = s_defs[i].build(s_defs[i].state, &focus);
        Test_Check(root && root->child_count >= 1 && focus >= 1, "each page builds a tree with a focus");
        for (int r = 0; r < page->count; ++r) {
            const OptRow *row = &page->rows[r];
            if (!row->preset && (row->kind == OPT_ROW_RANGE || row->kind == OPT_ROW_AUDIO_LEVEL ||
                                 row->kind == OPT_ROW_AUDIO || row->kind == OPT_ROW_TOGGLE ||
                                 row->kind == OPT_ROW_CHOICE || row->kind == OPT_ROW_CHEAT)) {
                Test_Check(Options_RowValue(row, text, sizeof text) == MOTECH_OK && text[0],
                           "each value row reads its cvar");
            }
        }
    }
    Test_Check(Options_PageFind(1) == nullptr, "a screen that is not an options page has no table");

    /* Options root has no header and has the native rows plus EXPANSIONS. */
    const OptPage *opt_root = Options_PageFind(20001);
    const MwuiNode *opt_tree = Options_PageBuild(opt_root, &focus);
    Test_Check(opt_tree->child_count == 8 && opt_tree->children[6].kind == MWUI_SPACER && opt_tree->children[7].id == 7,
               "options root has no header and seven rows, the last one set apart");
    for (int i = 0; i < opt_tree->child_count; ++i)
        Test_Check(i == 6 || (opt_tree->children[i].min_h == opt_root->row_h && opt_tree->children[i].letters > 1.0f),
                   "its rows are taller and its words larger than those of a page of settings");
    for (int i = 0; i < Options_PageCount(); ++i) {
        const OptPage *any = Options_PageAt(i);
        const MwuiNode *any_tree = any ? Options_PageBuild(any, &focus) : nullptr;
        Test_Check(any_tree && (any->tab_count > 0 || any_tree->child_count == any->count + (any->back_gap > 0.0f)),
                   "an untabbed options page builds its rows and no invented header");
    }

    /* Video Options is tabbed (DISPLAY, GRAPHICS, PICTURE, INTERFACE) with no Frame Interpolation row. */
    const OptPage *video = Options_PageFind(20002);
    Test_Check(video->tab_count == 4 && !strcmp(video->tabs[0], "DISPLAY") && !strcmp(video->tabs[1], "GRAPHICS") &&
                   !strcmp(video->tabs[2], "PICTURE") && !strcmp(video->tabs[3], "INTERFACE"),
               "video options uses the four tabs");
    Test_Check(!row_named(20002, "FRAME INTERPOLATION", &id) && !row_named(20002, "FRAME INTERPOLATION:", &id),
               "frame interpolation is removed from video options");
    const MwuiNode *vid_tree = Options_PageBuild(video, &focus);
    Test_Check(vid_tree->children[0].kind == MWUI_TABS && vid_tree->children[0].id == OPT_TAB_ID &&
                   !strcmp(vid_tree->children[0].text_key, "DISPLAY"),
               "video options opens on the DISPLAY tab");

    /* The Video pages set GO BACK apart from the row above it on every tab. */
    for (int t = 0; t < video->tab_count; ++t) {
        Test_Check(Options_TabSet(video, t) == MOTECH_OK, "the tab shows");
        const MwuiNode *tree = Options_PageBuild(video, &focus);
        const MwuiNode *back = &tree->children[tree->child_count - 1];
        const MwuiNode *gap = &tree->children[tree->child_count - 2];
        Test_Check(back->id == video->count && gap->kind == MWUI_SPACER && gap->min_h > 0.0f,
                   "a bottom margin stands above GO BACK");
    }
    Options_TabReset(video);

    /* GIBS stands right after RAGDOLLS, starts HIGH and steps around its four levels. */
    int ragdoll_id = 0, gibs_id = 0;
    static const char *const gib_labels[] = {"HIGH", "OFF", "ORIGINAL", "ENHANCED"};
    static const char *const gib_values[] = {"3", "0", "1", "2"};
    const OptRow *ragdoll = row_named(20005, "RAGDOLLS:", &ragdoll_id);
    const OptRow *gibs = row_named(20005, "GIBS:", &gibs_id);
    Test_Check(ragdoll && gibs && gibs_id == ragdoll_id + 1 && gibs->section == ragdoll->section &&
                   !strcmp(gibs->cvar, "g_gibs"),
               "gibs has its row beside ragdolls");
    for (int i = 0; i < 4; ++i) {
        reads(gibs, gib_labels[i]);
        holds(cvars, "g_gibs", gib_values[i]);
        Test_Check(Options_RowAdjust(gibs, 1) == MOTECH_OK, "gibs steps");
    }
    reads(gibs, "HIGH");

    /* A toggle turns and wraps. */
    const OptRow *enhanced = row_named(20002, "ENHANCED MENUS:", &id);
    Test_Check(enhanced && enhanced->section == 3 && !strcmp(enhanced->cvar, SYS_CVAR_ENHANCED_MENUS) &&
                   Options_RowValue(enhanced, text, sizeof text) == MOTECH_OK && !strcmp(text, "ON"),
               "the enhanced menus start on");
    Test_Check(!row_named(20002, "SMOOTH MENU FILTER:", &(int){0}), "the menu filter is gone");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0, 0}) == MOTECH_OK, "accept turns the row");
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_ENHANCED_MENUS)->string, "0"), "the enhanced menus are off");
    Test_Check(s_refreshed == 1, "a turned row refreshes its page once");

    /* A range clamps at its end and formats percent when marked. */
    const OptRow *gamma = row_named(4, "GAMMA:", &id);
    for (int i = 0; i < 12; ++i)
        Test_Check(G_MenuOptionsAction(4, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0, 0}) == MOTECH_OK, "a range turns");
    Test_Check(!strcmp(motech_cvar_find(cvars, "r_brightness")->string, "100"), "the brightness clamps at 100");
    Test_Check(Options_RowValue(gamma, text, sizeof text) == MOTECH_OK && !strcmp(text, "100%"),
               "the brightness displays a percent sign");
    Test_Check(Options_RowLevel(gamma) == 1.0f, "the slider level is full");
    Test_Check(Options_RowSetLevel(gamma, 0.5f) == MOTECH_OK, "the brightness goes back to its middle");

    /* The field of view is a bar over its list: ten stops, the first the lens of the cartridge, and it stops at both ends. */
    const OptRow *fov = row_named(20002, "FIELD OF VIEW:", &id);
    static const char *const stops[] = {"ORIGINAL", "70", "75", "80", "85", "90", "95", "100", "105", "110"};
    Test_Check(fov && node_of(20002, id, &focus)->kind == MWUI_SLIDER, "the field of view is a bar");
    Test_Check(turn(20002, id, -1) == MOTECH_OK && Options_RowLevel(fov) == 0.0f, "a step under the original stays there");
    for (int i = 0; i < 10; ++i) {
        reads(fov, stops[i]);
        holds(cvars, "r_fov", i == 0 ? "0" : stops[i]);
        const float level = Options_RowLevel(fov);
        Test_Check(level > (float)i / 9.0f - 0.001f && level < (float)i / 9.0f + 0.001f, "the bar fills by a ninth a stop");
        Test_Check(turn(20002, id, 1) == MOTECH_OK, "the field of view steps up");
    }
    reads(fov, "110");
    Test_Check(Options_RowSetLevel(fov, 0.0f) == MOTECH_OK, "a press at the left end is the original");
    reads(fov, "ORIGINAL");

    /* Every setting shown in percent is a bar. */
    for (int p = 0; p < Options_PageCount(); ++p) {
        const OptPage *any = Options_PageAt(p);
        for (int t = 0; t < (any->tab_count > 0 ? any->tab_count : 1); ++t) {
            Test_Check(any->tab_count <= 0 || Options_TabSet(any, t) == MOTECH_OK, "the tab shows");
            const MwuiNode *root = Options_PageBuild(any, &focus);
            for (int i = 0; i < root->child_count; ++i) {
                const MwuiNode *row = &root->children[i];
                if (row->id < 1 || row->id > any->count || !row->value_key)
                    continue;
                Test_Check(Options_RowValue(&any->rows[row->id - 1], text, sizeof text) == MOTECH_OK, "the row reads");
                Test_Check(!strchr(text, '%') || row->kind == MWUI_SLIDER, "a percentage is a bar");
            }
        }
        Options_TabReset(any);
    }

    /* Switch to GRAPHICS tab and check brightness, the anti-aliasing level and r_smp. */
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, OPT_TAB_ID, 1, 0, 0}) == MOTECH_OK,
               "video tab switches to GRAPHICS");
    focus = OPT_TAB_ID;
    vid_tree = Options_PageBuild(video, &focus);
    Test_Check(!strcmp(vid_tree->children[0].text_key, "GRAPHICS"), "GRAPHICS tab is active");
    Test_Check(focus == OPT_TAB_ID, "a turned tab keeps the cursor on the tabs");
    const OptRow *bump = row_named(20002, "BUMP MAPS:", &id);
    Test_Check(bump && bump->section == 1 && Options_RowValue(bump, text, sizeof text) == MOTECH_OK && !strcmp(text, "ON"),
               "bump maps are on the GRAPHICS tab and start ON");
    const OptRow *shadows = row_named(20002, "SHADOW QUALITY:", &id);
    Test_Check(shadows && shadows->section == 1 && Options_RowValue(shadows, text, sizeof text) == MOTECH_OK &&
                   !strcmp(text, "LOW"),
               "shadow quality is on the GRAPHICS tab and starts LOW");
    static const struct {
        const char *caption, *cvar, *start;
    } layers[] = {{"LEVEL LIGHTING:", "r_levelDynamicLighting", "AUTHENTIC"},
                  {"WEAPON LIGHTING:", "r_weaponDynamicLighting", "ON"},
                  {"PROP LIGHTING:", "r_propDynamicLighting", "ON"}};
    for (size_t i = 0; i < sizeof layers / sizeof *layers; ++i) {
        const OptRow *layer = row_named(20002, layers[i].caption, &id);
        Test_Check(layer && layer->section == 1 && !strcmp(layer->cvar, layers[i].cvar) &&
                       Options_RowValue(layer, text, sizeof text) == MOTECH_OK && !strcmp(text, layers[i].start),
                   "each lighting layer has its own row on the GRAPHICS tab");
    }
    const OptRow *bright = row_named(20002, "BRIGHTNESS:", &id);
    Test_Check(bright && Options_RowValue(bright, text, sizeof text) == MOTECH_OK && !strcmp(text, "50%"),
               "brightness displays 50%");
    const OptRow *msaa = row_named(20002, "AA LEVEL:", &id);
    Test_Check(msaa && Options_RowValue(msaa, text, sizeof text) == MOTECH_OK && !strcmp(text, "OFF"),
               "anti-aliasing starts OFF");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0, 0}) == MOTECH_OK &&
                   Options_RowValue(msaa, text, sizeof text) == MOTECH_OK && !strcmp(text, "2X") &&
                   !strcmp(motech_cvar_find(cvars, "r_msaa")->string, "2"),
               "anti-aliasing steps to 2X");

    /* FOG cycles OFF, ON and VOLUMETRIC, starts OFF, and each step writes r_fog. */
    const OptRow *fog = row_named(20002, "FOG:", &id);
    Test_Check(fog && fog->kind == OPT_ROW_CHOICE && !strcmp(fog->cvar, "r_fog") &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "OFF") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "0"),
               "fog starts OFF with r_fog 0");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0, 0}) == MOTECH_OK &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "ON") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "1"),
               "fog steps to ON");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0, 0}) == MOTECH_OK &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "VOLUMETRIC") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "2"),
               "fog steps to VOLUMETRIC");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, -1, 0, 0}) == MOTECH_OK &&
                   G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, -1, 0, 0}) == MOTECH_OK &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "0"),
               "fog steps back to OFF");

    /* WEAPON DETAIL starts HIGH at g_weaponModels 0 and steps to ORIGINAL (1) and LOW (2). It is the one row of the setting. */
    static const char *const weapon_labels[] = {"HIGH", "ORIGINAL", "LOW"};
    static const char *const weapon_values[] = {"0", "1", "2"};
    int models_id = 0;
    const OptRow *detail = row_named(20002, "WEAPON DETAIL:", &id);
    Test_Check(detail && !strcmp(detail->cvar, "g_weaponModels") && !row_named(20005, "WEAPON MODELS:", &models_id),
               "one weapon row turns g_weaponModels");
    for (int i = 0; i < 3; ++i) {
        Test_Check(i == 0 || G_MenuOptionsAction(20002, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0, 0}) == MOTECH_OK,
                   "weapon detail steps");
        Test_Check(!strcmp(motech_cvar_find(cvars, "g_weaponModels")->string, weapon_values[i]),
                   "weapon detail counts 0, 1, 2");
        Test_Check(Options_RowValue(detail, text, sizeof text) == MOTECH_OK && !strcmp(text, weapon_labels[i]),
                   "weapon detail reads HIGH, ORIGINAL, LOW");
    }

    /* r_smp is the one Experimental toggle under Enhanced Options on Graphics. */
    const OptRow *smp = row_named(20002, "THREADED PRESENT (EXPERIMENTAL)", &id);
    Test_Check(smp && smp->experimental && smp->kind == OPT_ROW_TOGGLE && !strcmp(smp->cvar, "r_smp"),
               "r_smp is an Experimental toggle");
    Test_Check(id > 1 && video->rows[id - 2].kind == OPT_ROW_LABEL &&
                   !strcmp(Options_RowCaption(&video->rows[id - 2]), "ENHANCED OPTIONS"),
               "r_smp sits under the Enhanced Options label");
    check_smp_turns(cvars, threaded, id, smp);
    for (int p = 0; p < Options_PageCount(); ++p)
        for (int r = 0; r < Options_PageAt(p)->count; ++r)
            if (Options_PageAt(p)->rows[r].cvar && !strcmp(Options_PageAt(p)->rows[r].cvar, "r_smp"))
                Test_Check(Options_PageAt(p)->owner == 20002, "r_smp lives on Video Options Graphics only");

    /* Game Options has a match and a general tab, and no page has the Expansion Pak. */
    const OptPage *game = Options_PageFind(20005);
    Test_Check(game->tab_count == 2 && !strcmp(game->tabs[0], "MATCH") && !strcmp(game->tabs[1], "GENERAL"),
               "game options uses the two native tabs");
    for (int p = 0; p < Options_PageCount(); ++p)
        Test_Check(!row_named(Options_PageAt(p)->owner, "EXPANSION PAK:", &(int){0}), "no page has the Expansion Pak");
    const OptRow *censored = row_named(20005, "CENSORED MODELS:", &id);
    Test_Check(censored && censored->section == 1 && !strcmp(censored->cvar, "g_censoredModels"),
               "the censored models stay on the general tab");

    /* Sound Options links to Audio Output (20034). */
    row_named(20028, "AUDIO OUTPUT", &id);
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0, 0}) == MOTECH_OK && s_opened == 20034,
               "sound opens audio output");
    const OptRow *spatial = row_named(20034, "SPATIAL AUDIO:", &id);
    Test_Check(spatial && G_MenuOptionsAction(20034, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0, 0}) == MOTECH_OK &&
                   !strcmp(motech_cvar_find(cvars, MOTECH_CVAR_S_SPATIAL)->string, "1"),
               "spatial audio turns on at once");
    const OptRow *blood = row_named(4, "BLOOD COLOR:", &id);
    Test_Check(Options_RowValue(blood, text, sizeof text) == MOTECH_OK && !strcmp(text, "UNSET"),
               "an unmade choice reads unset");

    /* Cheats go through the hooks, links open their screen, back closes through a save. */
    row_named(28, "UNLIMITED AMMO:", &id);
    Test_Check(G_MenuOptionsAction(28, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0, 0}) == MOTECH_OK && s_cheats[1] == 1,
               "a cheat turns on");
    row_named(20001, "VIDEO OPTIONS", &id);
    Test_Check(G_MenuOptionsAction(20001, &(MwuiAction){MWUI_ACT_ACTIVATE, id, 0, 0, 0}) == MOTECH_OK && s_opened == 20002,
               "video opens");
    Test_Check(G_MenuOptionsAction(20001, &(MwuiAction){MWUI_ACT_ACTIVATE, 99, 0, 0, 0}) == MOTECH_ERR_INVALID,
               "a row that does not exist is refused");
    Test_Check(G_MenuOptionsAction(7, &(MwuiAction){MWUI_ACT_ACTIVATE, 1, 0, 0, 0}) == MOTECH_ERR_NOT_FOUND,
               "another owner is not an options screen");
    Test_Check(G_MenuOptionsAction(7, &(MwuiAction){MWUI_ACT_BACK, 0, 0, 0, 0}) == MOTECH_ERR_NOT_FOUND && s_closed == 0,
               "back on another owner closes nothing");

    /* Volume rows play the tick cue and move the music through the audio events. */
    row_named(20028, "MUSIC:", &id);
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.5") == MOTECH_OK, "music volume sets");
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0, 0}) == MOTECH_OK && s_cues == 1 && s_tracks == 1,
               "music turns, ticks and plays the menu track");
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.05") == MOTECH_OK, "music volume lowers");
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ADJUST, id, -1, 0, 0}) == MOTECH_OK && s_fades == 1,
               "music at zero fades out");

    /* The same page opens over a paused match: the level is stored and ticks, and the menu track never starts there. */
    s_paused = true;
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0, 0}) == MOTECH_OK && s_tracks == 1 &&
                   s_fades == 1 && s_cues == 3 && strcmp(motech_cvar_find(cvars, MOTECH_CVAR_S_MUSICVOLUME)->string, "0") != 0,
               "music over a paused match changes its level and starts no menu track");
    s_paused = false;
    const OptRow *blood_row = row_named(20005, "BLOOD COLOR:", &id);
    Test_Check(blood_row && G_MenuOptionsAction(20005, &(MwuiAction){MWUI_ACT_ADJUST, id, 1, 0, 0}) == MOTECH_OK &&
                   s_mirrored == blood_row,
               "a turned row reaches the setting of the running match");

    check_display(cvars);
    check_picture(cvars);
    check_audio_device(cvars);
    check_audio_rows(cvars);
    check_cheats_page();
    check_enhanced_menus(cvars);

    /* An unregistered cvar fails fast. */
    static const char *const ghost_labels[] = {"OFF", "ON", nullptr};
    const OptRow ghost = {.kind = OPT_ROW_TOGGLE, .caption = {.text = "GHOST"}, .cvar = "no_such_cvar", .labels = ghost_labels};
    Test_Check(Options_RowAdjust(&ghost, 1) == MOTECH_ERR_NOT_FOUND, "a missing cvar is named, never defaulted");
    holds(cvars, SYS_CVAR_SMP, threaded ? "1" : "0"); /* no other row moved it */
    test_audio_table_close();
    motech_cvar_registry_destroy(cvars);
}

int main(void) {
    check_menus(false);
    check_menus(true);
    return 0;
}
