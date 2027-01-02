/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The options row tables over the real cvar table: every page registers and builds, tabbed pages switch sections cleanly, the
 * settings that hang on another one grey with it, the reset to the original console writes every page, the volumes turn with no
 * audio open and percentages show %. Every check runs with r_smp 0 and again with 1. */
#include "test_menu_steps.h"
#include "motech/audio.h"
#include "motech/config.h"
#include "motech/console.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "qcommon/com_threads.h"
#include "sys/sys_cvars.h"
#include "test_audio_table.h"
#include "test_check.h"
#include "test_text.h"
#include "ui/screens/pause_ids.h"
#include "test_matrix.h"

#include <math.h>
#include <string.h>

#include "audio/s_events.h"
#include "game/include/PORT/MENU_SEAM.H"
#include "ui/mwui_theme.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/headcount.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/rom_text.h"
#include "test_no_mods.h"
#include "ui/ui_screen.h"
#include "qcommon/com_format.h"

/* The steps a line of the credits stands for. */
#define CREDITS_STEPS ((int)(OPT_CREDITS_SECONDS / MENU_STEP + 0.5))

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
/** What the audio calls answer: MOTECH_ERR_CONTRACT is a game with no audio open. */
static int s_audio;
int S_EventPlay(uint32_t cue, const S_EventSource *source, uint32_t *voice) {
    (void)source; (void)voice;
    (void)cue;
    s_cues++;
    return s_audio;
}
int S_MusicFade(float gain, uint32_t milliseconds) { (void)gain; (void)milliseconds; ++s_fades; return s_audio; }
int S_MusicTrack(uint32_t track, float gain, bool loop) {
    (void)track; (void)gain; (void)loop;
    ++s_tracks;
    return s_audio;
}
static bool s_paused;
static int s_swept_back;
static const OptRow *s_mirrored;
bool G_MatchPaused(void) { return s_paused; }
int G_PauseSweepBack(int page) { s_swept_back = page; return MOTECH_OK; }
int G_OptionRowMirror(const OptRow *row) { s_mirrored = row; return MOTECH_OK; }
static int cheat_is_on(int index) { return s_cheats[index]; }
static void cheat_set(int index, int on) { s_cheats[index] = on; }
static int s_locked;
static int cheat_is_locked(int index) { return index < s_locked; }
static int s_controls_resets;
static bool s_controls_refused;
static bool controls_reset(void) {
    ++s_controls_resets;
    return !s_controls_refused;
}
static OptOutputs s_machine;
static void outputs(OptOutputs *out) { *out = s_machine; }
/** Gives the machine a display of these modes with this current rate. */
static void set_modes(const MoTechDisplayMode *modes, int count, uint32_t current_mhz) {
    Test_Check(count <= OPT_MODE_MAX, "the modes fit");
    for (int i = 0; i < count && i < OPT_MODE_MAX; ++i)
        s_machine.mode[i] = modes[i];
    s_machine.mode_count = count;
    s_machine.current_mhz = current_mhz;
}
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

/** Tells what a row of a page counts as when it turns. */
static MwuiSay say_of(int owner, const char *caption) {
    int id = 0, focus = 0;
    (void)row_named(owner, caption, &id);
    const MwuiNode *root = Options_PageBuild(Options_PageFind(owner), &focus);
    Test_Check(root != nullptr, "the page builds");
    for (int i = 0; i < root->child_count; i++) {
        if (root->children[i].id == id) {
            return root->children[i].say;
        }
    }
    Test_Check(false, "the page shows the row");
    return MWUI_SAY_KIND;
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
 * Sets a cvar of the check.
 * @param cvars Registry.
 * @param name Cvar name.
 * @param value New text.
 */
static void put(MoTechCvarRegistry *cvars, const char *name, const char *value) {
    Test_Check(motech_cvar_set(cvars, name, value) == MOTECH_OK, name);
}

/**
 * Changes a setting through the options action.
 * @param owner Page owner id.
 * @param id Row id.
 * @param delta Minus one or one.
 * @return The status of the action.
 */
static int turn(int owner, int id, int delta) {
    return G_MenuOptionsAction(owner, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = delta});
}

/**
 * Turns the frame limit up through every entry from Auto and checks the text and the cap of each.
 * @param cvars Registry.
 * @param limit The frame limit row.
 * @param id Its row id.
 * @param caps The cap text of each entry, ended by nullptr.
 */
static void walk_limits(MoTechCvarRegistry *cvars, const OptRow *limit, int id, const char *const *caps) {
    put(cvars, SYS_CVAR_FPS_UNLOCK, "1");
    put(cvars, SYS_CVAR_FPS_CAP, "auto");
    for (int i = 0; caps[i]; ++i) {
        char want[OPT_VALUE_BYTES];
        if (!strcmp(caps[i], "auto"))
            Test_Text(want, sizeof want, "AUTO");
        else if (!strcmp(caps[i], "max"))
            Test_Text(want, sizeof want, "UNLIMITED");
        else
            Test_Text(want, sizeof want, "%s HZ", caps[i]);
        holds(cvars, SYS_CVAR_FPS_CAP, caps[i]);
        reads(limit, want);
        Test_Check(turn(20002, id, 1) == MOTECH_OK, "the frame limit turns");
    }
    holds(cvars, SYS_CVAR_FPS_CAP, "auto"); /* past Unlimited it wraps to Auto */
}

/**
 * The FRAME LIMIT choices follow the refresh rates of the display.
 * @param cvars Registry.
 * @param limit The frame limit row.
 * @param id Its row id.
 */
static void check_frame_limit(MoTechCvarRegistry *cvars, const OptRow *limit, int id) {
    static const MoTechDisplayMode fast[] = {{1920, 1080, 60000}, {1920, 1080, 143981}, {2560, 1440, 143981}};
    static const char *const fast_caps[] = {"auto", "30",  "36",  "48",  "60",  "72",
                                            "144",  "288", "432", "576", "max", nullptr};
    set_modes(fast, 3, 143981);
    walk_limits(cvars, limit, id, fast_caps);

    static const MoTechDisplayMode plain[] = {{1920, 1080, 60000}};
    static const char *const plain_caps[] = {"auto", "15", "20", "30", "60", "120", "180", "240", "max", nullptr};
    set_modes(plain, 1, 60000);
    walk_limits(cvars, limit, id, plain_caps);

    /* A display that lists no mode and no rate still offers the console rate. */
    static const char *const bare_caps[] = {"auto", "30", "max", nullptr};
    set_modes(plain, 0, 0);
    walk_limits(cvars, limit, id, bare_caps);

    set_modes(plain, 1, 60000);
    put(cvars, SYS_CVAR_FPS_CAP, "120");
    put(cvars, SYS_CVAR_FPS_UNLOCK, "0");
    reads(limit, "AUTO"); /* with the unlock off the display paces the pictures */
    Test_Check(turn(20002, id, 1) == MOTECH_OK, "a locked cap turns past Auto");
    holds(cvars, SYS_CVAR_FPS_CAP, "15");
    holds(cvars, SYS_CVAR_FPS_UNLOCK, "1");
    put(cvars, SYS_CVAR_FPS_CAP, "144");
    reads(limit, "144 HZ");
    Test_Check(turn(20002, id, 1) == MOTECH_OK, "a cap of no entry turns up to its neighbour");
    holds(cvars, SYS_CVAR_FPS_CAP, "180");
    put(cvars, SYS_CVAR_FPS_CAP, "144");
    Test_Check(turn(20002, id, -1) == MOTECH_OK, "a cap of no entry turns down to its neighbour");
    holds(cvars, SYS_CVAR_FPS_CAP, "120");
    put(cvars, SYS_CVAR_FPS_CAP, "0");
    reads(limit, "UNLIMITED");
    Test_Check(Options_RowSetLevel(limit, 0.0f) == MOTECH_OK, "a level picks a frame limit");
    holds(cvars, SYS_CVAR_FPS_CAP, "auto");
}

/**
 * RESOLUTION, FRAME LIMIT, VERTICAL SYNC and DISPLAY on the Display tab.
 * @param cvars Registry.
 */
static void check_display(MoTechCvarRegistry *cvars) {
    char past[OPT_VALUE_BYTES];
    int size_id = 0, limit_id = 0, sync_id = 0, monitor_id = 0, focus = 0;
    const OptRow *size = row_named(20002, "RESOLUTION", &size_id);
    const OptRow *limit = row_named(20002, "FRAME LIMIT", &limit_id);
    const OptRow *sync = row_named(20002, "VERTICAL SYNC", &sync_id);
    const OptRow *monitor = row_named(20002, "DISPLAY", &monitor_id);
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
    reads(size, "DESKTOP 2560X1440");
    Test_Check(turn(20002, size_id, 1) == MOTECH_ERR_UNSUPPORTED &&
                   Options_RowSetLevel(size, 1.0f) == MOTECH_ERR_UNSUPPORTED,
               "a greyed resolution refuses a turn and a level");
    holds(cvars, SYS_CVAR_WINDOW_WIDTH, "0");

    /* The monitor reads its number and name, cut to its column, and steps around. */
    Test_Check(!node_of(20002, monitor_id, &focus)->disabled && node_of(20002, monitor_id, &focus)->kind == MWUI_CHOICE,
               "the monitor is a list and no slider");
    reads(monitor, "1 DELL U2720Q");
    Test_Check(turn(20002, monitor_id, 1) == MOTECH_OK, "the monitor turns");
    holds(cvars, SYS_CVAR_DISPLAY, "1");
    reads(monitor, "2 SAMSUNG ODYSSEY G...");
    Test_Check(turn(20002, monitor_id, 1) == MOTECH_OK, "the monitor wraps");
    holds(cvars, SYS_CVAR_DISPLAY, "0");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_DISPLAY, "5") == MOTECH_OK, "a monitor that is gone stays saved");
    reads(monitor, "6 NOT CONNECTED");
    Test_Check(turn(20002, monitor_id, -1) == MOTECH_OK, "a monitor that is gone turns to the first");
    holds(cvars, SYS_CVAR_DISPLAY, "0");
    s_machine.monitor_count = 1;
    Test_Check(node_of(20002, monitor_id, &focus)->disabled && turn(20002, monitor_id, 1) == MOTECH_ERR_UNSUPPORTED,
               "one monitor is greyed");
    reads(monitor, "1 DELL U2720Q");
    s_machine = (OptOutputs){0};
    Test_Check(node_of(20002, monitor_id, &focus)->disabled, "no monitor is greyed");
    reads(monitor, "NONE");
    reads(size, "DESKTOP");

    /* In a window the resolution steps through its sizes, both cvars at once, and the monitor is greyed. */
    s_machine = (OptOutputs){.monitor_count = 2};
    /* The modes come in no order, one size at two rates. */
    static const MoTechDisplayMode window_modes[] = {
        {3840, 2160, 60000}, {640, 480, 60000},   {960, 720, 60000},   {1280, 720, 60000},
        {1600, 900, 60000},  {1920, 1080, 60000}, {1920, 1080, 50000}, {2560, 1440, 60000},
    };
    set_modes(window_modes, (int)(sizeof window_modes / sizeof window_modes[0]), 60000);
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

    check_frame_limit(cvars, limit, limit_id);

    /* VERTICAL SYNC is one row over the vsync and the variable refresh cvars and never writes a pair the display refuses. */
    static const char *const syncs[][3] = {{"OFF", "0", "0"}, {"ON (VSYNC)", "1", "0"}, {"ADAPTIVE (VRR)", "1", "1"}};
    Test_Check(!row_named(20002, "VSYNC", &(int){0}) && !row_named(20002, "VARIABLE REFRESH", &(int){0}),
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
    reads(sync, "ADAPTIVE (VRR)");
    Test_Check(Options_RowSetLevel(sync, 0.5f) == MOTECH_OK, "a level picks a sync");
    reads(sync, "ON (VSYNC)");
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_VSYNC, "0") == MOTECH_OK && motech_cvar_set(cvars, SYS_CVAR_VRR, "1") == MOTECH_OK,
               "a pair of no entry sets on the console");
    Test_Check(Options_RowValue(sync, past, sizeof past) == MOTECH_ERR_INVALID, "it is no sync");
    Test_Check(turn(20002, sync_id, 1) == MOTECH_OK, "it turns to the first entry");
    reads(sync, "OFF");

    /* Every rate of the matrix holds as a cap and reads on the row. */
    for (size_t i = 0; i < TEST_MATRIX_RATE_COUNT; ++i) {
        char cap[16], want[32];
        const unsigned hz = test_matrix_rates[i].hz;
        Test_Text(cap, sizeof cap, "%u", hz);
        Test_Text(want, sizeof want, "%u HZ", hz);
        Test_Check(motech_cvar_set(cvars, SYS_CVAR_FPS_CAP, cap) == MOTECH_OK, "a matrix rate sets");
        reads(limit, want);
    }

    /* Every size of the matrix reads on the row. A side past the window limit is refused and changes nothing. */
    Test_Text(past, sizeof past, "%d", WINDOW_SIDE_MAX + 1);
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_WINDOW_WIDTH, past) != MOTECH_OK, "a side too long is refused");
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        char width[16], height[16];
        const TestMatrixSize *entry = &test_matrix_sizes[i];
        Test_Text(width, sizeof width, "%u", entry->width);
        Test_Text(height, sizeof height, "%u", entry->height);
        char want[32];
        Test_Text(want, sizeof want, "%sX%s", width, height);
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
        Test_Text(out[i], sizeof out[i], "%s", motech_cvar_find(cvars, k_picture_cvars[i])->string);
}

/**
 * The internal resolution beside the resolution, and the texture filter and the screen blur of the Graphics tab.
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
        {"INTERNAL RESOLUTION", "r_renderLines", 0, 5, {"0", "240", "480", "720", "1080"},
         {"NATIVE", "240P (N64)", "480P", "720P", "1080P"}},
        {"TEXTURE FILTERING", "r_textureFilter", 2, 3, {"0", "1", "2"}, {"N64 3-POINT", "BILINEAR", "NEAREST"}},
        {"TEXTURE ANIMATION", "r_texAnimInterp", 2, 2, {"0", "1"}, {"ORIGINAL", "SMOOTH"}},
        {"N64 SCREEN BLUR", "r_renderScaleSmooth", 2, 2, {"0", "1"}, {"OFF", "ON"}},
        {"GRAPHICS API", SYS_CVAR_RENDERER, 0, 4, {"auto", "vulkan", "opengl", "software"},
         {"SYSTEM DEFAULT", "VULKAN DEFAULT", "OPENGL", "SOFTWARE"}},
        {"OLED CARE", "r_oledCare", 2, 3, {"0", "1", "2"}, {"OFF", "GENTLE", "STRONG"}},
        {"CRT SCANLINES", "r_crt", 2, 2, {"0", "1"}, {"OFF", "ON"}},
        {"ASPECT RATIO", SYS_CVAR_ASPECT_RATIO, 0, 5, {"0", "1", "2", "3", "4"},
         {"NATIVE", "4:3 (N64)", "16:9", "16:10", "21:9"}},
    };
    int lines_id = 0, id = 0, focus = 0;

    /* Each row turns through every value both ways and moves no other setting. */
    for (size_t r = 0; r < sizeof rows / sizeof rows[0]; ++r) {
        const OptRow *row = row_named(20002, rows[r].caption, &id);
        Test_Check(row && row->section == rows[r].tab && !strcmp(row->cvar, rows[r].cvar), "the row stands on its tab");
        put(cvars, rows[r].cvar, rows[r].values[0]);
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

    /* One row sets the size of the picture. It stands under the size of the window. */
    Test_Check(!row_named(20002, "RENDER SCALE", &id), "the render scale is gone");
    Test_Check(row_named(20002, "INTERNAL RESOLUTION", &lines_id) && row_named(20002, "RESOLUTION", &id) && lines_id == id + 1,
               "the internal resolution stands under the resolution");
    Test_Check(Options_TabSet(Options_PageFind(20002), 0) == MOTECH_OK && !node_of(20002, lines_id, &focus)->disabled,
               "fixed lines grey nothing");

    /* A value outside a setting is refused and the setting stays. */
    static const struct {
        const char *cvar, *value;
    } bad[] = {{"r_renderLines", "241"}, {"r_renderLines", "-240"}, {"r_renderLines", "20000"},
               {"r_renderLines", ""},    {"r_aaMethod", "taa"},     {"r_aaMethod", "MSAA"},
               {"r_msaa", "1"},          {"r_msaa", "3"},           {"r_msaa", "16"},
               {"r_renderScaleSmooth", "2"}, {"r_textureFilter", "3"}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        char before[16];
        Test_Text(before, sizeof before, "%s", motech_cvar_find(cvars, bad[i].cvar)->string);
        Test_Check(motech_cvar_set(cvars, bad[i].cvar, bad[i].value) != MOTECH_OK, "a bad value is refused");
        holds(cvars, bad[i].cvar, before);
    }
    Options_TabReset(Options_PageFind(20002));
}

/**
 * ANTIALIASING steps through its methods, and AA SAMPLES is greyed under the two that draw none.
 * @param cvars Registry.
 */
static void check_antialiasing(MoTechCvarRegistry *cvars) {
    static const struct {
        const char *label, *method;
        bool sampled;
    } methods[] = {{"OFF", "0", false}, {"FXAA", "fxaa", false}, {"MSAA", "msaa", true}, {"SUPERSAMPLE", "ssaa", true}};
    int id = 0, samples_id = 0, focus = 0;
    const OptRow *method = row_named(20002, "ANTIALIASING", &id);
    const OptRow *samples = row_named(20002, "AA SAMPLES", &samples_id);
    Test_Check(method && samples && method->section == 2 && samples_id == id + 1, "the samples stand under the method");
    Test_Check(Options_TabSet(Options_PageFind(20002), 2) == MOTECH_OK, "the Detail tab shows");
    put(cvars, "r_aaMethod", "0");
    put(cvars, "r_msaa", "0");
    for (int i = 0; i < 8; ++i) {
        reads(method, methods[i % 4].label);
        holds(cvars, "r_aaMethod", methods[i % 4].method);
        Test_Check(node_of(20002, samples_id, &focus)->disabled == !methods[i % 4].sampled, "the samples grey with the method");
        reads(samples, methods[i % 4].sampled ? "4X" : "OFF");
        if (!methods[i % 4].sampled) {
            Test_Check(turn(20002, samples_id, 1) == MOTECH_ERR_UNSUPPORTED &&
                           Options_RowSetLevel(samples, 1.0f) == MOTECH_ERR_UNSUPPORTED,
                       "greyed samples take no change");
        }
        Test_Check(turn(20002, id, 1) == MOTECH_OK, "the method turns");
    }
    put(cvars, "r_aaMethod", "msaa");
    Test_Check(turn(20002, samples_id, 1) == MOTECH_OK, "the samples turn");
    reads(samples, "8X");
    Test_Check(turn(20002, samples_id, 1) == MOTECH_OK, "the samples wrap");
    reads(samples, "2X");
    holds(cvars, "r_msaa", "2");
    /* A method kept from an older config with no samples draws none, so it reads as what it is. */
    put(cvars, "r_msaa", "0");
    reads(method, "OFF");
    reads(samples, "OFF");
    Test_Check(node_of(20002, samples_id, &focus)->disabled, "no samples, nothing to turn");
    Test_Check(turn(20002, id, -1) == MOTECH_OK, "it turns back past off");
    reads(method, "SUPERSAMPLE");
    reads(samples, "4X");
    put(cvars, "r_aaMethod", "0");
    put(cvars, "r_msaa", "0");
    Options_TabReset(Options_PageFind(20002));
}

/**
 * DYNAMIC LIGHTING turns the weapon lights, the prop lights and the shadows off with it and greys them.
 * @param cvars Registry.
 */
static void check_lighting(MoTechCvarRegistry *cvars) {
    static const struct {
        const char *caption, *cvar, *best, *shown;
    } layers[] = {{"WEAPON LIGHTS", "r_weaponDynamicLighting", "1", "ON"},
                  {"PROP LIGHTS", "r_propDynamicLighting", "1", "ON"},
                  {"SHADOW DETAIL", "r_shadowQuality", "3", "HIGH"}};
    int id = 0, layer_id = 0, focus = 0;
    const OptRow *light = row_named(20002, "DYNAMIC LIGHTING", &id);
    Test_Check(light && light->section == 1 && Options_TabSet(Options_PageFind(20002), 1) == MOTECH_OK,
               "the light is on Graphics");
    for (int turns = 0; turns < 4; ++turns) {
        const bool on = turns % 2 == 0;
        reads(light, on ? "ON" : "OFF (N64)");
        for (size_t i = 0; i < sizeof layers / sizeof layers[0]; ++i) {
            const OptRow *row = row_named(20002, layers[i].caption, &layer_id);
            Test_Check(row && row->section == 1 && node_of(20002, layer_id, &focus)->disabled == !on,
                       "a layer greys with the light");
            holds(cvars, layers[i].cvar, on ? layers[i].best : "0");
            reads(row, on ? layers[i].shown : "OFF");
            Test_Check(on || (turn(20002, layer_id, 1) == MOTECH_ERR_UNSUPPORTED &&
                              Options_RowSetLevel(row, 1.0f) == MOTECH_ERR_UNSUPPORTED),
                       "a greyed layer takes no change");
        }
        if (turns % 4 < 2)
            Test_Check(turn(20002, id, 1) == MOTECH_OK, "the light turns");
        else
            Test_Check(Options_RowSetLevel(light, on ? 0.0f : 1.0f) == MOTECH_OK, "a level turns the light");
    }
    /* A layer of its own choice stays while the light stays, and one kept on under a light that is off reads off. */
    (void)row_named(20002, "SHADOW DETAIL", &layer_id);
    Test_Check(turn(20002, layer_id, -1) == MOTECH_OK && Options_RowSetLevel(light, 1.0f) == MOTECH_OK, "the light set again");
    holds(cvars, "r_shadowQuality", "2");
    put(cvars, "r_levelDynamicLighting", "0");
    reads(&Options_PageFind(20002)->rows[layer_id - 1], "OFF");
    put(cvars, "r_levelDynamicLighting", "1");
    put(cvars, "r_shadowQuality", "3");
    Options_TabReset(Options_PageFind(20002));
}

/**
 * ALLY BOT SPLIT SCREEN reads ON for every count of bots from 1. A turn off writes 0 and a turn on writes 1.
 * @param cvars Registry.
 */
static void check_ally_split(MoTechCvarRegistry *cvars) {
    static const char *const counts[] = {"1", "10", "16"};
    int id = 0;
    const OptRow *row = row_named(20005, "ALLY BOT SPLIT SCREEN", &id);
    Test_Check(row && row->kind == OPT_ROW_TOGGLE && row == Options_RowFind("g_allyBotSplit"), "a toggle turns the ally bot views");
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        put(cvars, "g_allyBotSplit", counts[i]);
        reads(row, "ON");
        Test_Check(Options_RowIndex(row) == 1 && Options_RowAdjust(row, i % 2 ? -1 : 1) == MOTECH_OK, "the row turns off");
        holds(cvars, "g_allyBotSplit", "0");
        reads(row, "OFF");
        Test_Check(Options_RowIndex(row) == 0 && Options_RowAdjust(row, i % 2 ? -1 : 1) == MOTECH_OK, "the row turns on");
        holds(cvars, "g_allyBotSplit", "1");
        reads(row, "ON");
    }
}

/**
 * MAX PLAYERS turns the most warriors of a match through 4, 8 and 16 and writes each at once. The console takes as many as there
 * are seats. A number set in the console that it does not offer shows as it is, and a turn goes back to the first offer.
 * @param cvars Registry.
 */
static void check_max_players(MoTechCvarRegistry *cvars) {
    static const char *const offered[] = {"4", "8", "16"};
    enum { OFFERED = sizeof offered / sizeof offered[0] };
    int id = 0;
    const OptRow *row = row_named(20005, "MAX PLAYERS", &id);
    Test_Check(row && row->kind == OPT_ROW_CHOICE && row->section == 1 && row == Options_RowFind(HEADCOUNT_MOST_CVAR),
               "a choice of the Multiplayer tab turns the most warriors");
    holds(cvars, HEADCOUNT_MOST_CVAR, "4");
    for (int i = 0; i < OFFERED; ++i) {
        reads(row, offered[i]);
        Test_Check(Options_RowIndex(row) == i && turn(20005, id, 1) == MOTECH_OK, "the most warriors turns up");
        holds(cvars, HEADCOUNT_MOST_CVAR, offered[(i + 1) % OFFERED]);
    }
    Test_Check(turn(20005, id, -1) == MOTECH_OK, "and down past the first offer");
    holds(cvars, HEADCOUNT_MOST_CVAR, offered[OFFERED - 1]);
    static const char *const others[] = {"6", "32", "33", COM_SEAT_MAX_TEXT};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; ++i) {
        put(cvars, HEADCOUNT_MOST_CVAR, others[i]);
        reads(row, others[i]);
        Test_Check(Options_RowIndex(row) == -1 && turn(20005, id, 1) == MOTECH_OK, "a number that is not offered turns");
        holds(cvars, HEADCOUNT_MOST_CVAR, offered[0]);
    }
}

/**
 * RESET TO N64 EXPERIENCE asks first, resets the controls and writes the original console over every page.
 * @param cvars Registry.
 */
static void check_n64_reset(MoTechCvarRegistry *cvars) {
    static const struct {
        const char *name, *value;
    } want[] = {{"r_renderLines", "240"}, {SYS_CVAR_ASPECT_RATIO, "1"}, {"r_fov", "75"}, {SYS_CVAR_FPS_CAP, "30"},
                {"r_levelDynamicLighting", "0"}, {"r_weaponDynamicLighting", "0"}, {"r_propDynamicLighting", "0"},
                {"r_bumpMaps", "0"}, {"r_shadowQuality", "0"}, {"r_fog", "1"}, {"r_particles", "0"}, {"r_texAnimInterp", "0"},
                {"g_weaponModels", "1"}, {"r_aaMethod", "0"},
                {"r_textureFilter", "0"}, {"r_oledCare", "0"}, {"r_crt", "0"}, {"r_renderScaleSmooth", "1"}, {MOTECH_CVAR_S_VOLUME, "0.8"},
                {MOTECH_CVAR_S_SPATIAL, "1"}, {MOTECH_CVAR_S_MUTEUNFOCUSED, "1"}, {"g_bloodColor", "0"}, {"g_blood", "1"},
                {"g_twoPlayerLayout", "0"}, {"g_threePlayerLayout", "1"}, {"g_allyBotSplit", "0"}, {"g_ragdoll", "0"}, {"g_gibs", "1"},
                {"g_corpsefade", "0"}, {"g_fragTagBug", "1"}, {"g_flyoverRun", "1"}, {"g_botRapidSwap", "1"},
                {"g_censoredModels", "0"}, {HEADCOUNT_MOST_CVAR, "4"}, {"g_meleeBattleCries", "1"}};
    int id = 0, focus = 0;
    Test_Check(!row_named(20001, "RESET TO N64 EXPERIENCE", &id), "the root has no reset");
    row_named(20005, "RESET TO N64 EXPERIENCE", &id);
    Test_Check(G_MenuOptionsAction(20005, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = id, .delta = 0}) == MOTECH_OK &&
                   s_opened == OPT_PAGE_N64_RESET && s_controls_resets == 0,
               "the reset asks and changes nothing");
    const OptPage *question = Options_PageFind(OPT_PAGE_N64_RESET);
    const MwuiNode *root = Options_PageBuild(question, &focus);
    Test_Check(root && root->child_count == 3 && root->children[0].kind == MWUI_LABEL &&
                   !strcmp(root->children[0].text_key, "ARE YOU SURE?") && !strcmp(root->children[2].text_key, "CANCEL") &&
                   focus == root->children[2].id,
               "the question opens on CANCEL");
    const OptRow *yes = row_named(OPT_PAGE_N64_RESET, "YES, RESET TO N64", &id);
    Test_Check(yes && root->children[1].kind == MWUI_BUTTON && !yes->cvar && Options_RowSetLevel(yes, 1.0f) == MOTECH_ERR_INVALID,
               "YES is a button with no level");
    s_closed = 0;
    row_named(OPT_PAGE_N64_RESET, "CANCEL", &focus);
    put(cvars, "r_fog", "2");
    Test_Check(G_MenuOptionsAction(OPT_PAGE_N64_RESET, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = focus, .delta = 0}) == MOTECH_OK &&
                   s_closed == OPT_PAGE_N64_RESET && s_controls_resets == 0,
               "CANCEL closes the question");
    holds(cvars, "r_fog", "2");

    /* Controls that are not reset leave every setting as it is. */
    s_controls_refused = true;
    Test_Check(G_MenuOptionsAction(OPT_PAGE_N64_RESET, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = id, .delta = 0}) == MOTECH_ERR_CONTRACT,
               "refused controls refuse the reset");
    s_controls_refused = false;
    holds(cvars, "r_fog", "2");

    s_closed = 0;
    s_controls_resets = 0;
    Test_Check(G_MenuOptionsAction(OPT_PAGE_N64_RESET, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK &&
                   s_controls_resets == 0,
               "a turn is no answer");
    put(cvars, "g_gibs", "3");
    put(cvars, "r_fov1", "90");
    put(cvars, "r_fov" COM_SEAT_MAX_TEXT, "90");
    put(cvars, "g_blood", "2");
    put(cvars, HEADCOUNT_MOST_CVAR, "16");
    put(cvars, MOTECH_CVAR_S_SPATIAL, "0");
    Test_Check(G_MenuOptionsAction(OPT_PAGE_N64_RESET, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = id, .delta = 0}) == MOTECH_OK &&
                   s_closed == OPT_PAGE_N64_RESET && s_controls_resets == 1 && s_mirrored == yes,
               "YES resets, reaches the running match and closes the question");
    for (size_t i = 0; i < sizeof want / sizeof want[0]; ++i)
        holds(cvars, want[i].name, want[i].value);
    /* Every setting the reset writes is one the menus turn or the seat overrides of one, and holds its value. */
    for (const OptPresetValue *at = yes->preset; at->cvar; ++at)
        holds(cvars, at->cvar, at->value);
    for (const OptPresetValue *at = yes->seat_preset; at->cvar; ++at)
        for (int seat = 0; seat < COM_SEAT_MAX; ++seat) {
            char name[SYS_SEAT_CVAR_BYTES];
            Test_Check(Com_SeatCvarName(at->cvar, seat, name, sizeof name) == COM_SEAT_OK, "the seat has a cvar");
            holds(cvars, name, at->value);
        }
    /* Every setting of the pages goes with it, the cheats and the credits apart. */
    for (int p = 0; p < Options_PageCount(); ++p)
        for (int r = 0; r < Options_PageAt(p)->count; ++r) {
            const char *cvar = Options_PageAt(p)->rows[r].cvar;
            if (!cvar || Options_PageAt(p)->owner == 20032)
                continue;
            const OptPresetValue *at = yes->preset;
            while (at->cvar && strcmp(at->cvar, cvar) != 0)
                ++at;
            Test_Check(at->cvar != nullptr, cvar);
        }

    /* A preset naming a cvar that is not registered writes nothing. */
    static const OptPresetValue broken[] = {{"r_renderLines", "1080"}, {"no_such_cvar", "1"}, {nullptr, nullptr}};
    const OptRow ghost = {.kind = OPT_ROW_PRESET, .caption = {.text = "GHOST"}, .preset = broken};
    Test_Check(Options_RowAdjust(&ghost, 1) == MOTECH_ERR_NOT_FOUND && s_controls_resets == 1, "a broken preset is refused");
    holds(cvars, "r_renderLines", "240");
}

/**
 * OUTPUT DEVICE on the Audio page.
 * @param cvars Registry.
 */
static void check_audio_device(MoTechCvarRegistry *cvars) {
    int id = 0, focus = 0;
    const OptRow *device = row_named(20028, "OUTPUT DEVICE", &id);
    s_test_devices[0] = "USB Headset";
    s_test_devices[1] = "Caf\xC3\xA9 Speakers";
    s_test_device_count = 2;
    Test_Check(device && id == 5 && node_of(20028, id, &focus)->kind == MWUI_CHOICE,
               "the output device stands under the volumes");
    reads(device, "SYSTEM DEFAULT");
    Test_Check(turn(20028, id, 1) == MOTECH_OK, "the device turns");
    holds(cvars, MOTECH_CVAR_S_DEVICE, "USB Headset");
    reads(device, "USB HEADSET");
    Test_Check(turn(20028, id, 1) == MOTECH_OK, "the device turns again");
    holds(cvars, MOTECH_CVAR_S_DEVICE, "Caf\xC3\xA9 Speakers");
    reads(device, "CAF? SPEAKERS");
    s_test_device_count = 0;
    reads(device, "CAF? SPEAKERS");
    Test_Check(turn(20028, id, 1) == MOTECH_OK, "an unplugged device turns to the default");
    holds(cvars, MOTECH_CVAR_S_DEVICE, "auto");
    Test_Check(turn(20028, id, -1) == MOTECH_OK, "with no device the default is the one entry");
    holds(cvars, MOTECH_CVAR_S_DEVICE, "auto");
}

/**
 * Every audio row applies at once through the table. Without open audio the volumes and the choices turn what is saved, and the
 * device and the speakers alone are greyed and refused.
 * @param cvars Registry.
 */
static void check_audio_rows(MoTechCvarRegistry *cvars) {
    static const struct {
        const char *caption, *cvar, *before, *after, *stored;
    } rows[] = {
        {"SPEAKER CONFIG", MOTECH_CVAR_S_SPEAKERS, "SYSTEM DEFAULT", "HEADPHONES", "headphones"},
        {"MUTE WHEN UNFOCUSED", MOTECH_CVAR_S_MUTEUNFOCUSED, "ON", "OFF", "0"},
        {"AUDIO LATENCY", MOTECH_CVAR_S_LATENCY, "BALANCED", "SAFE", "safe"},
    };
    int id = 0, focus = 0;
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        const OptRow *row = row_named(20028, rows[i].caption, &id);
        Test_Check(row != nullptr, "the audio page shows the row");
        reads(row, rows[i].before);
        Test_Check(turn(20028, id, 1) == MOTECH_OK, "the row turns");
        reads(row, rows[i].after);
        holds(cvars, rows[i].cvar, rows[i].stored);
    }
    static const char *const levels[] = {"MASTER VOLUME", "SOUND EFFECTS", "MUSIC VOLUME", "VOICE VOLUME"};
    for (size_t i = 0; i < sizeof levels / sizeof levels[0]; ++i) {
        const OptRow *row = row_named(20028, levels[i], &id);
        Test_Check(row && node_of(20028, id, &focus)->kind == MWUI_SLIDER, "each volume is a slider");
        Test_Check(Options_RowSetLevel(row, 0.62f) == MOTECH_OK, "a level sets the volume");
        reads(row, "60%");
    }
    MoTechAudioOptions *table = s_test_table;
    s_test_table = nullptr;
    s_audio = MOTECH_ERR_CONTRACT;
    for (size_t i = 0; i < sizeof levels / sizeof levels[0]; ++i) {
        const OptRow *row = row_named(20028, levels[i], &id);
        reads(row, "60%");
        Test_Check(!node_of(20028, id, &focus)->disabled && turn(20028, id, 1) == MOTECH_OK, "a volume turns with no audio open");
        reads(row, "65%");
        holds(cvars, row->cvar, "0.65");
        Test_Check(Options_RowSetLevel(row, 1.0f) == MOTECH_OK && turn(20028, id, 1) == MOTECH_OK &&
                       Options_RowLevel(row) == 1.0f,
                   "it stops at full");
        Test_Check(Options_RowSetLevel(row, 0.0f) == MOTECH_OK && turn(20028, id, -1) == MOTECH_OK &&
                       Options_RowLevel(row) == 0.0f,
                   "and at silence");
        holds(cvars, row->cvar, "0");
    }
    static const struct {
        const char *caption, *cvar, *before, *after, *stored;
    } saved[] = {{"SPATIAL AUDIO", MOTECH_CVAR_S_SPATIAL, "ON", "OFF", "0"},
                 {"MUTE WHEN UNFOCUSED", MOTECH_CVAR_S_MUTEUNFOCUSED, "OFF", "ON", "1"},
                 {"AUDIO LATENCY", MOTECH_CVAR_S_LATENCY, "SAFE", "LOW", "low"}};
    for (size_t i = 0; i < sizeof saved / sizeof saved[0]; ++i) {
        const OptRow *row = row_named(20028, saved[i].caption, &id);
        reads(row, saved[i].before);
        Test_Check(!node_of(20028, id, &focus)->disabled && turn(20028, id, 1) == MOTECH_OK, "a choice turns with no audio open");
        reads(row, saved[i].after);
        holds(cvars, saved[i].cvar, saved[i].stored);
    }
    static const char *const hardware[] = {"OUTPUT DEVICE", "SPEAKER CONFIG"};
    for (size_t i = 0; i < sizeof hardware / sizeof hardware[0]; ++i) {
        const OptRow *row = row_named(20028, hardware[i], &id);
        Test_Check(node_of(20028, id, &focus)->disabled && turn(20028, id, 1) == MOTECH_ERR_UNSUPPORTED &&
                       Options_RowSetLevel(row, 1.0f) == MOTECH_ERR_UNSUPPORTED,
                   "with no audio open the hardware is greyed and refused");
        reads(row, "NO AUDIO DEVICE");
    }
    s_audio = MOTECH_OK;
    s_test_table = table;
}

/** The rows, cursor and locks of Cheats, and the credits roll it opens. */
static void check_cheats_page(void) {
    static const char *const captions[] = {"ALL CHARACTERS", "ALL WEAPONS", "UNLIMITED AMMO", "EXTRA MODES",
                                           "UNLOCK ALL CHEATS", "UNLOCK ALL CHARACTERS", "UNLOCK ALL WEAPONS",
                                           "UNLOCK ALL TRIALS", "UNLOCK ALL CHARACTERS", "UNLOCK ALL WEAPONS", "CREDITS",
                                           "GO BACK"};
    const OptPage *cheats = Options_PageFind(20032);
    const OptPage *credits = Options_PageFind(OPT_PAGE_CREDITS);
    char text[OPT_VALUE_BYTES];
    int id = 0, focus = 0;
    Test_Check(cheats->count == 12, "cheats has eight toggles, the two of a mod, CREDITS and GO BACK");
    for (int i = 0; i < cheats->count; ++i)
        Test_Check(!strcmp(Options_RowCaption(&cheats->rows[i]), captions[i]), "the cheats rows stand in order");
    Test_Check(Options_PageBuild(cheats, &focus) && focus == 12, "cheats opens on GO BACK");
    focus = 3;
    Test_Check(Options_PageBuild(cheats, &focus) && focus == 3, "a rebuilt page keeps its cursor");
    s_locked = 3;
    Test_Check(node_of(20032, 3, &focus)->disabled && !node_of(20032, 4, &focus)->disabled, "a locked cheat is greyed");
    focus = 3;
    Test_Check(Options_PageBuild(cheats, &focus) && focus == 12, "a cursor on a row that was greyed goes to GO BACK");
    s_locked = 0;

    row_named(20032, "CREDITS", &id);
    Test_Check(G_MenuOptionsAction(20032, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = id, .delta = 0}) == MOTECH_OK &&
                   s_opened == OPT_PAGE_CREDITS,
               "CREDITS opens the credits");
    focus = 0;
    const MwuiNode *root = Options_PageBuild(credits, &focus);
    Test_Check(root && root->child_count == OPT_CREDITS_SHOWN + 2 && focus == OPT_CREDITS_SHOWN + 1,
               "credits shows ten lines, the room under them and GO BACK, where it stands");
    const UI_ScreenDef *screen = screen_of(OPT_PAGE_CREDITS);
    Test_Check(screen != nullptr, "the credits screen is registered");
    for (int i = 0; i < OPT_CREDITS_SHOWN; ++i)
        Test_Check(root->children[i].kind == MWUI_LABEL && screen->text(screen->state, root->children[i].text_key),
                   "each credits line is a label with a text");
    Options_CreditsReset();
    reads(&credits->rows[0], "TEAM");
    reads(&credits->rows[9], "NINE");
    for (int i = 1; i < CREDITS_STEPS; ++i)
        Options_CreditsStep(MENU_STEP);
    reads(&credits->rows[0], "TEAM");
    Options_CreditsStep(MENU_STEP);
    Test_Check(Options_RowValue(&credits->rows[0], text, sizeof text) == MOTECH_OK && !text[0], "the roll moves up a line");
    for (int i = 0; i < CREDITS_STEPS * 5; ++i)
        Options_CreditsStep(MENU_STEP);
    reads(&credits->rows[0], "TWO");
    reads(&credits->rows[9], "ELEVEN");
    Options_CreditsReset();
    reads(&credits->rows[0], "TEAM");
}

/**
 * THREADED RENDERING turns both ways from its start setting, and the threading settings follow each turn.
 * @param cvars Registry.
 * @param threaded The setting the run started with.
 * @param id Row id on the Video page.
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
        Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = kinds[i], .id = id, .delta = -1}) == MOTECH_OK, "r_smp turns");
        holds(cvars, SYS_CVAR_SMP, values[state]);
        reads(row, shown[state]);
        Com_ThreadingSettings settings;
        Test_Check(Com_ThreadingSettingsRead(cvars, &settings) && settings.smp == state,
                   "the threading settings follow the menu");
    }
}

/** Takes the saved config and keeps no file. */
static int keep_nothing(void *user, const char *path, const char *text, size_t size) {
    (void)user;
    (void)path;
    (void)text;
    (void)size;
    return MOTECH_OK;
}

/**
 * Checks the gaps of the page or tab that shows: GO BACK is the last row, a reset stands right above it, one gap stands above
 * them, one under the tab selector and no other on the page.
 * @param page The page.
 * @param reset True where the reset belongs to the foot.
 * @return The height of the box in design units.
 */
static float foot_of(const OptPage *page, bool reset) {
    int focus = 0;
    float w = 0.0f, h = 0.0f;
    const MwuiNode *root = Options_PageBuild(page, &focus);
    const int back = root->child_count - 1, top = back - (int)reset;
    const bool tabbed = root->children[0].kind == MWUI_TABS;
    Test_Check(root->children[back].id == page->count && !strcmp(root->children[back].text_key, "GO BACK"),
               "GO BACK ends every page");
    Test_Check(!reset || !strcmp(root->children[top].text_key, "RESET TO N64 EXPERIENCE"), "the reset stands right above GO BACK");
    for (int i = 0; i < root->child_count; ++i) {
        const MwuiNode *node = &root->children[i];
        const bool head = tabbed && i == 1;
        Test_Check((node->kind == MWUI_SPACER) == (head || i == top - 1), "a gap stands under the tabs and one above the foot");
        Test_Check(node->kind != MWUI_SPACER || node->min_h >= (head ? MWUI_SUBPAGE_HEAD_GAP : MWUI_ACTIONS_GAP),
                   "and it is no smaller than the gap of every menu");
        Test_Check(reset || !node->text_key || strcmp(node->text_key, "RESET TO N64 EXPERIENCE") != 0, "no other tab has the reset");
    }
    const MwuiTheme *theme = mwui_theme_shared();
    Test_Check(mwui_measure(root, theme, 1.0f, &w, &h), "the page measures");
    /* The glass of the console gives its rows 176 of the 222 rows of the screen. A page in it has no border of a panel. */
    Test_Check(h - 2.0f * theme->spacing.pad <= theme->design_h * 176.0f / 222.0f, "the rows fit the glass at their full height");
    return h;
}

/** Every page ends in GO BACK set apart by one gap, and the box of a tabbed page is as tall on every tab. */
static void check_foot(void) {
    for (int p = 0; p < Options_PageCount(); ++p) {
        const OptPage *page = Options_PageAt(p);
        for (int r = 0; r < page->count; ++r)
            Test_Check(page->rows[r].kind != OPT_ROW_BACK || page->owner == OPT_PAGE_N64_RESET ||
                           (r == page->count - 1 && !strcmp(Options_RowCaption(&page->rows[r]), "GO BACK")),
                       "the row that leaves a page is GO BACK, and it is the last");
        if (page->owner == OPT_PAGE_N64_RESET)
            continue; /* a question ends in its answers */
        if (page->tab_count <= 0) {
            (void)foot_of(page, false);
            continue;
        }
        float tall = 0.0f;
        for (int t = 0; t < page->tab_count; ++t) {
            Test_Check(Options_TabSet(page, t) == MOTECH_OK, "the tab shows");
            const float h = foot_of(page, page->owner == 20005 && t == 2);
            Test_Check(t == 0 || fabsf(h - tall) < 0.01f, "the box is as tall on every tab");
            tall = h;
        }
        Options_TabReset(page);
    }
}

/**
 * The pause puts each options screen on the glass of the console. On every tab the glass holds the rows the main menu shows,
 * in the same order and state.
 */
static void check_pause_parity(const int *owners, int count) {
    for (int i = 0; i < count; ++i) {
        const UI_ScreenDef *screen = screen_of(owners[i]);
        const OptPage *page = Options_PageFind(owners[i]);
        const int tabs = Options_TabCount(page);
        for (int tab = 0; tab < (tabs > 0 ? tabs : 1); ++tab) {
            MwuiNode menu[OPT_MAX_ROWS + 2];
            int menu_focus = 0, pause_focus = 0;
            Test_Check(tabs == 0 || Options_TabSet(page, tab) == MOTECH_OK, "the tab turns");
            ConsoleFrame_Set(nullptr);
            const MwuiNode *plain = screen->build(screen->state, &menu_focus);
            Test_Check(plain && plain->child_count <= OPT_MAX_ROWS + 2, "the main menu builds the page");
            const int rows = plain->child_count;
            memcpy(menu, plain->children, (size_t)rows * sizeof menu[0]);

            ConsoleFrame_Set(&(ConsoleFrame){.up = true, .fighters = 1});
            const MwuiNode *framed = screen->build(screen->state, &pause_focus);
            Test_Check(framed && framed->kind == MWUI_PAGE, "the pause builds the page in the console");
            const MwuiNode *glass = &framed->children[3].children[0].children[1];
            Test_Check(glass->child_count == rows && pause_focus == menu_focus, "as many rows and the same first focus");
            for (int r = 0; r < rows; ++r) {
                const MwuiNode *a = &menu[r], *b = &glass->children[r];
                Test_Check(a->kind == b->kind && a->id == b->id && a->disabled == b->disabled &&
                               !strcmp(a->text_key ? a->text_key : "", b->text_key ? b->text_key : "") &&
                               !strcmp(a->value_key ? a->value_key : "", b->value_key ? b->value_key : ""),
                           "each row is the main menu's row");
            }
            ConsoleFrame_Set(nullptr);
        }
        Options_TabReset(page);
    }
}

/** The Game page: every row on its tab, in order, and the retired foot placement on none. */
static void check_game_tabs(void) {
    static const struct {
        int tab;
        const char *caption;
    } rows[] = {{0, "BLOOD COLOR"}, {0, "BLOOD"}, {0, "RAGDOLLS"}, {0, "GIBS"}, {0, "CORPSE DURATION"}, {0, "SKIP INTRO"},
                {1, "2P SPLIT SCREEN"}, {1, "3P SPLIT POSITION"}, {1, "ALLY BOT SPLIT SCREEN"},
                {1, "MAX PLAYERS"},
                {2, "ORIGINAL FRAG TAG BUG"}, {2, "MELEE BATTLE CRIES"}, {2, "FLYOVER RUN IN PLACE BUG"},
                {2, "CLASSIC BOT WEAPON SWAP"}, {2, "CENSORED MODELS"}, {2, "RESET TO N64 EXPERIENCE"}, {-1, "GO BACK"}};
    static const char *const tabs[] = {"GENERAL", "MULTIPLAYER", "N64 OPTIONS"};
    enum { ROWS = sizeof rows / sizeof rows[0], TABS = sizeof tabs / sizeof tabs[0] };
    const OptPage *game = Options_PageFind(20005);
    Test_Check(game->count == ROWS && game->tab_count == TABS, "game has its rows on three tabs");
    for (int i = 0; i < ROWS; ++i)
        Test_Check(game->rows[i].section == rows[i].tab && !strcmp(Options_RowCaption(&game->rows[i]), rows[i].caption),
                   rows[i].caption);
    for (int t = 0; t < TABS; ++t)
        Test_Check(!strcmp(game->tabs[t], tabs[t]), tabs[t]);
    Test_Check(game->rows[ROWS - 2].kind == OPT_ROW_LINK && game->rows[ROWS - 2].target == OPT_PAGE_N64_RESET,
               "the reset opens its question");
    Test_Check(Options_RowFind("g_footik") == nullptr, "no row turns the retired foot placement");
}

/**
 * Runs every menu check with r_smp at one setting.
 * @param threaded r_smp for the run.
 */
static void check_menus(bool threaded) {
    static const int owners[] = {20001, 20002, 20005, 20028, 20032, OPT_PAGE_CREDITS, OPT_PAGE_N64_RESET};
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    char text[OPT_VALUE_BYTES];
    int id = 0, focus = 0;
    s_registered = s_opened = s_closed = s_refreshed = s_cues = s_fades = s_tracks = s_locked = s_controls_resets = 0;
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
            Test_Check(!valued || (row->cvar && motech_cvar_find(cvars, row->cvar)), "every option row has a cvar");
        }
    }
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_FPS_UNLOCK)->string, "1"), "the frame rate unlock defaults on");
    Test_Check(!strcmp(motech_cvar_find(cvars, SYS_CVAR_FPS_CAP)->string, "max"), "the frame limit defaults to UNLIMITED");
    Test_Check(Options_Bind(&(OptBinding){.cvars = cvars}) == MOTECH_ERR_INVALID, "a binding with no config is refused");
    MoTechConsole *console = motech_console_create(cvars);
    MoTechConfig *config = console ? motech_config_create(console, cvars, nullptr) : nullptr;
    Test_Check(config != nullptr, "a config over the registry");
    motech_config_set_writer(config, keep_nothing, nullptr);
    OptBinding binding = {.cvars = cvars, .config = config,
                          .cheat_is_on = cheat_is_on, .cheat_set = cheat_set, .cheat_is_locked = cheat_is_locked,
                          .mods = TEST_NO_MODS,
                          .outputs = outputs, .credits_line = credits_line, .audio = test_audio_table,
                          .controls_reset = controls_reset};
    OptBinding partial = binding;
    partial.outputs = nullptr;
    Test_Check(Options_Bind(&partial) == MOTECH_ERR_INVALID, "a binding with no outputs is refused");
    partial = binding;
    partial.audio = nullptr;
    Test_Check(Options_Bind(&partial) == MOTECH_ERR_INVALID, "a binding with no audio hook is refused");
    partial = binding;
    partial.controls_reset = nullptr;
    Test_Check(Options_Bind(&partial) == MOTECH_ERR_INVALID, "a binding with no controls hook is refused");
    partial = binding;
    partial.mods.state = nullptr;
    Test_Check(Options_Bind(&partial) == MOTECH_ERR_INVALID, "a binding with half the mod hooks is refused");
    Test_Check(Options_Bind(&binding) == MOTECH_OK, "the rows bind");

    UI_ScreensOptions();
    Test_Check(s_registered == 7, "seven options screens register");
    for (int i = 0; i < 7; ++i) {
        const OptPage *page = Options_PageFind(owners[i]);
        Test_Check(page && s_defs[i].owner == owners[i], "each owner has a page and a screen");
        Test_Check(s_defs[i].backdrop == UI_BACKDROP_ROCK && s_defs[i].layer == UI_LAYER_MENU,
                   "each options page is on the menu layer over solid rock, so a paused match never shows");
        focus = 0;
        const MwuiNode *root = s_defs[i].build(s_defs[i].state, &focus);
        Test_Check(root && root->child_count >= 1 && focus >= 1, "each page builds a tree with a focus");
        for (int r = 0; r < page->count; ++r) {
            const OptRow *row = &page->rows[r];
            if (row->kind == OPT_ROW_RANGE || row->kind == OPT_ROW_AUDIO_LEVEL || row->kind == OPT_ROW_AUDIO ||
                row->kind == OPT_ROW_TOGGLE || row->kind == OPT_ROW_CHOICE || row->kind == OPT_ROW_CHEAT) {
                Test_Check(Options_RowValue(row, text, sizeof text) == MOTECH_OK && text[0],
                           "each value row reads its cvar");
            }
        }
    }
    static const int gone[] = {1, 4, 6, 11, 13, 28, 20029, 20030, 20034, 20045};
    for (size_t i = 0; i < sizeof gone / sizeof gone[0]; ++i)
        Test_Check(Options_PageFind(gone[i]) == nullptr, "an old page and a page of another slice have no table");
    /* No row names a bare AUTO, and no page has a line that is no setting but the question of the reset. */
    for (int p = 0; p < Options_PageCount(); ++p)
        for (int r = 0; r < Options_PageAt(p)->count; ++r) {
            const OptRow *row = &Options_PageAt(p)->rows[r];
            for (int i = 0; row->labels && row->labels[i]; ++i)
                Test_Check(strcmp(row->labels[i], "AUTO") != 0, "every default says what it is");
            Test_Check(row->kind != OPT_ROW_LABEL || Options_PageAt(p)->owner == OPT_PAGE_N64_RESET, "no page has a subtitle");
        }

    /* Options root has no header, and its rows lead to the pages in this order. */
    static const struct {
        const char *caption;
        int target;
    } roots[] = {{"VIDEO OPTIONS", 20002}, {"AUDIO OPTIONS", 20028}, {"CONTROL OPTIONS", 5}, {"GAME OPTIONS", 20005},
                 {"CONTENT OPTIONS", 20035}, {"CHEATS", 20032}, {"GO BACK", 0}};
    for (int i = 0; i < 7; ++i) {
        const OptRow *row = &Options_PageFind(20001)->rows[i];
        Test_Check(!strcmp(Options_RowCaption(row), roots[i].caption) && row->target == roots[i].target, "the root leads on");
    }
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
        int rows = 0; /* with no mod, the rows of a mod do not show */
        for (int r = 0; any && r < any->count; ++r)
            rows += any->rows[r].kind != OPT_ROW_MOD_UNLOCK;
        Test_Check(any_tree && (any->tab_count > 0 || any_tree->child_count == rows + (any->owner != OPT_PAGE_N64_RESET)),
                   "an untabbed options page builds its rows, the room over GO BACK and no invented header");
    }

    /* Video is tabbed (DISPLAY, GRAPHICS, DETAIL, HUD) with no Frame Interpolation row. */
    const OptPage *video = Options_PageFind(20002);
    Test_Check(video->tab_count == 4 && !strcmp(video->tabs[0], "DISPLAY") && !strcmp(video->tabs[1], "GRAPHICS") &&
                   !strcmp(video->tabs[2], "DETAIL") && !strcmp(video->tabs[3], "HUD"),
               "video uses the four tabs");
    Test_Check(!row_named(20002, "FRAME INTERPOLATION", &id) && !row_named(20002, "FRAME INTERPOLATION", &id),
               "frame interpolation is removed from video options");
    focus = 0;
    const MwuiNode *vid_tree = Options_PageBuild(video, &focus);
    Test_Check(focus == OPT_TAB_ID, "video options opens with the cursor on the tabs");
    Test_Check(vid_tree->children[0].kind == MWUI_TABS && vid_tree->children[0].id == OPT_TAB_ID &&
                   !strcmp(vid_tree->children[0].text_key, "DISPLAY"),
               "video options opens on the DISPLAY tab");
    const int back = vid_tree->children[vid_tree->child_count - 1].id; /* GO BACK is never greyed */
    focus = back;
    Test_Check(Options_PageBuild(video, &focus) && back > 0 && focus == back, "a rebuilt tabbed page keeps its row");
    focus = 0;
    Test_Check(Options_PageBuild(Options_PageFind(20005), &focus) && focus == OPT_TAB_ID,
               "game options opens with the cursor on the tabs");

    check_foot();
    check_game_tabs();

    /* GIBS stands right after RAGDOLLS, starts EXTREME and steps around its four levels. */
    int ragdoll_id = 0, gibs_id = 0;
    static const char *const gib_labels[] = {"EXTREME", "OFF", "ORIGINAL", "HIGH"};
    static const char *const gib_values[] = {"3", "0", "1", "2"};
    const OptRow *ragdoll = row_named(20005, "RAGDOLLS", &ragdoll_id);
    const OptRow *gibs = row_named(20005, "GIBS", &gibs_id);
    Test_Check(ragdoll && gibs && gibs_id == ragdoll_id + 1 && gibs->section == ragdoll->section &&
                   !strcmp(gibs->cvar, "g_gibs"),
               "gibs has its row beside ragdolls");
    for (int i = 0; i < 4; ++i) {
        reads(gibs, gib_labels[i]);
        holds(cvars, "g_gibs", gib_values[i]);
        Test_Check(Options_RowAdjust(gibs, 1) == MOTECH_OK, "gibs steps");
    }
    reads(gibs, "EXTREME");

    /* BLOOD stands right after BLOOD COLOR, starts ORIGINAL and steps around its three levels. */
    int color_id = 0, blood_id = 0;
    static const char *const blood_labels[] = {"ORIGINAL", "HIGH", "OFF"};
    static const char *const blood_values[] = {"1", "2", "0"};
    const OptRow *blood_color = row_named(20005, "BLOOD COLOR", &color_id);
    const OptRow *blood_level = row_named(20005, "BLOOD", &blood_id);
    Test_Check(blood_color && blood_level && blood_id == color_id + 1 && !strcmp(blood_color->cvar, "g_bloodColor") &&
                   !strcmp(blood_level->cvar, "g_blood"),
               "the amount of blood has its row under the color");
    for (int i = 0; i < 3; ++i) {
        reads(blood_level, blood_labels[i]);
        holds(cvars, "g_blood", blood_values[i]);
        Test_Check(Options_RowAdjust(blood_level, 1) == MOTECH_OK, "blood steps");
    }
    reads(blood_level, "ORIGINAL");

    /* A toggle turns and wraps. */
    const OptRow *fps = row_named(20002, "SHOW FPS", &id);
    Test_Check(fps && fps->section == 3 && Options_RowValue(fps, text, sizeof text) == MOTECH_OK && !strcmp(text, "OFF"),
               "the frame counter starts off on the HUD tab");
    Test_Check(!row_named(20002, "ENHANCED MENUS", &(int){0}) && !row_named(20002, "SMOOTH MENU FILTER", &(int){0}),
               "the menus have one look");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = id, .delta = 0}) == MOTECH_OK, "accept turns the row");
    holds(cvars, "r_showFps", "1");
    Test_Check(s_refreshed == 1, "a turned row refreshes its page once");

    /* A range clamps at its end and formats percent when marked. */
    const OptRow *gamma = row_named(20002, "BRIGHTNESS", &id);
    for (int i = 0; i < 12; ++i)
        Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK, "a range turns");
    Test_Check(!strcmp(motech_cvar_find(cvars, "r_brightness")->string, "100"), "the brightness clamps at 100");
    Test_Check(Options_RowValue(gamma, text, sizeof text) == MOTECH_OK && !strcmp(text, "100%"),
               "the brightness displays a percent sign");
    Test_Check(Options_RowLevel(gamma) == 1.0f, "the slider level is full");
    Test_Check(Options_RowSetLevel(gamma, 0.5f) == MOTECH_OK, "the brightness goes back to its middle");

    /* The field of view is a slider of whole degrees that opens on the lens of the cartridge and stops at both ends. */
    const OptRow *fov = row_named(20002, "FIELD OF VIEW", &id);
    Test_Check(fov && node_of(20002, id, &focus)->kind == MWUI_SLIDER, "the field of view is a slider");
    reads(fov, "75");
    Test_Check(Options_RowSetLevel(fov, 0.0f) == MOTECH_OK && turn(20002, id, -1) == MOTECH_OK, "a step under the narrowest");
    for (int degrees = 60; degrees <= 110; ++degrees) {
        char want[8];
        Test_Text(want, sizeof want, "%d", degrees);
        reads(fov, want);
        holds(cvars, "r_fov", want);
        const float level = (float)(degrees - 60) / 50.0f;
        Test_Check(Options_RowLevel(fov) > level - 0.001f && Options_RowLevel(fov) < level + 0.001f, "the bar fills evenly");
        Test_Check(turn(20002, id, 1) == MOTECH_OK, "the field of view steps up");
    }
    reads(fov, "110");
    put(cvars, "r_fov", "75");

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

    /* Switch to GRAPHICS tab and check brightness, the lights and r_smp. */
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = OPT_TAB_ID, .delta = 1}) == MOTECH_OK,
               "video tab switches to GRAPHICS");
    focus = OPT_TAB_ID;
    vid_tree = Options_PageBuild(video, &focus);
    Test_Check(!strcmp(vid_tree->children[0].text_key, "GRAPHICS"), "GRAPHICS tab is active");
    Test_Check(focus == OPT_TAB_ID, "a turned tab keeps the cursor on the tabs");
    const OptRow *bump = row_named(20002, "BUMP MAPPING", &id);
    Test_Check(bump && bump->section == 1 && Options_RowValue(bump, text, sizeof text) == MOTECH_OK && !strcmp(text, "ON"),
               "bump mapping is on the GRAPHICS tab and starts ON");
    const OptRow *bright = row_named(20002, "BRIGHTNESS", &id);
    Test_Check(bright && Options_RowValue(bright, text, sizeof text) == MOTECH_OK && !strcmp(text, "50%"),
               "brightness displays 50%");
    /* FOG cycles OFF, ORIGINAL and ENHANCED, starts ENHANCED, and each step writes r_fog. */
    const OptRow *fog = row_named(20002, "FOG", &id);
    Test_Check(fog && fog->kind == OPT_ROW_CHOICE && !strcmp(fog->cvar, "r_fog") &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "ENHANCED") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "2"),
               "fog starts ENHANCED with r_fog 2");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "OFF") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "0"),
               "fog wraps to OFF");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "ORIGINAL") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "1"),
               "fog steps to ORIGINAL");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK &&
                   Options_RowValue(fog, text, sizeof text) == MOTECH_OK && !strcmp(text, "ENHANCED") &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "2"),
               "fog steps to ENHANCED");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = -1}) == MOTECH_OK &&
                   G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = -1}) == MOTECH_OK &&
                   !strcmp(motech_cvar_find(cvars, "r_fog")->string, "0"),
               "fog steps back to OFF");

    /* PARTICLES is a separate row on GRAPHICS cycling ORIGINAL and ENHANCED, starting ENHANCED. */
    const OptRow *particles = row_named(20002, "PARTICLES", &id);
    Test_Check(particles && particles->section == 1 && particles->kind == OPT_ROW_CHOICE &&
                   !strcmp(particles->cvar, "r_particles") &&
                   Options_RowValue(particles, text, sizeof text) == MOTECH_OK && !strcmp(text, "ENHANCED") &&
                   !strcmp(motech_cvar_find(cvars, "r_particles")->string, "1"),
               "particles starts ENHANCED with r_particles 1");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK &&
                   Options_RowValue(particles, text, sizeof text) == MOTECH_OK && !strcmp(text, "ORIGINAL") &&
                   !strcmp(motech_cvar_find(cvars, "r_particles")->string, "0"),
               "particles steps to ORIGINAL without touching r_fog");
    Test_Check(!strcmp(motech_cvar_find(cvars, "r_fog")->string, "0"), "changing particles leaves r_fog unchanged");
    Test_Check(G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK &&
                   Options_RowValue(particles, text, sizeof text) == MOTECH_OK && !strcmp(text, "ENHANCED") &&
                   !strcmp(motech_cvar_find(cvars, "r_particles")->string, "1"),
               "particles steps back to ENHANCED");

    /* MODEL DETAIL starts HIGH at g_weaponModels 0 and steps to ORIGINAL (1) and LOW (2). It is the one row of the setting. */
    static const char *const weapon_labels[] = {"HIGH", "ORIGINAL", "LOW"};
    static const char *const weapon_values[] = {"0", "1", "2"};
    int models_id = 0;
    const OptRow *detail = row_named(20002, "MODEL DETAIL", &id);
    Test_Check(detail && !strcmp(detail->cvar, "g_weaponModels") && !row_named(20005, "WEAPON MODELS", &models_id),
               "one weapon row turns g_weaponModels");
    for (int i = 0; i < 3; ++i) {
        Test_Check(i == 0 || G_MenuOptionsAction(20002, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK,
                   "model detail steps");
        Test_Check(!strcmp(motech_cvar_find(cvars, "g_weaponModels")->string, weapon_values[i]),
                   "model detail counts 0, 1, 2");
        Test_Check(Options_RowValue(detail, text, sizeof text) == MOTECH_OK && !strcmp(text, weapon_labels[i]),
                   "model detail reads HIGH, ORIGINAL, LOW");
    }

    /* r_smp is a toggle of the Detail tab. */
    const OptRow *smp = row_named(20002, "THREADED RENDERING", &id);
    Test_Check(smp && smp->section == 2 && smp->kind == OPT_ROW_TOGGLE && !strcmp(smp->cvar, "r_smp"), "r_smp is a toggle");
    check_smp_turns(cvars, threaded, id, smp);
    for (int p = 0; p < Options_PageCount(); ++p)
        for (int r = 0; r < Options_PageAt(p)->count; ++r)
            if (Options_PageAt(p)->rows[r].cvar && !strcmp(Options_PageAt(p)->rows[r].cvar, "r_smp"))
                Test_Check(Options_PageAt(p)->owner == 20002, "r_smp lives on the Video page only");

    /* No page has the Expansion Pak. */
    const OptPage *game = Options_PageFind(20005);
    for (int p = 0; p < Options_PageCount(); ++p)
        Test_Check(!row_named(Options_PageAt(p)->owner, "EXPANSION PAK", &(int){0}), "no page has the Expansion Pak");
    static const struct {
        const char *caption, *cvar;
    } quirks[] = {{"ORIGINAL FRAG TAG BUG", "g_fragTagBug"}, {"FLYOVER RUN IN PLACE BUG", "g_flyoverRun"},
                  {"CLASSIC BOT WEAPON SWAP", "g_botRapidSwap"}, {"CENSORED MODELS", "g_censoredModels"}};
    for (size_t i = 0; i < sizeof quirks / sizeof quirks[0]; ++i) {
        const OptRow *quirk = row_named(20005, quirks[i].caption, &id);
        Test_Check(quirk && !strcmp(quirk->cvar, quirks[i].cvar) && Options_RowFind(quirks[i].cvar) == quirk,
                   "the N64 options hold the quirks");
        Test_Check(quirk->section == 2 && quirk->kind == OPT_ROW_TOGGLE, "each is a toggle of their tab");
        reads(quirk, "OFF");
    }
    const OptRow *cries = row_named(20005, "MELEE BATTLE CRIES", &id);
    Test_Check(cries && cries->section == 2 && cries->kind == OPT_ROW_CHOICE &&
                   !strcmp(cries->cvar, "g_meleeBattleCries"), "the battle cries are a choice of the N64 Options tab");
    static const char *const choices[] = {"COMBAT", "ORIGINAL", "OFF"};
    for (size_t i = 0; i < sizeof choices / sizeof choices[0]; ++i) {
        reads(cries, choices[i]);
        row_named(20005, "MELEE BATTLE CRIES", &id);
        Test_Check(turn(20005, id, 1) == MOTECH_OK, "the battle cries turn");
    }
    reads(cries, "COMBAT");
    static const struct {
        const char *caption, *shown;
    } starts[] = {{"2P SPLIT SCREEN", "VERTICAL"}, {"3P SPLIT POSITION", "CENTER"}, {"RAGDOLLS", "ON"},
                  {"CORPSE DURATION", "10 SECONDS"}, {"SKIP INTRO", "OFF"}};
    for (size_t i = 0; i < sizeof starts / sizeof starts[0]; ++i)
        reads(row_named(20005, starts[i].caption, &id), starts[i].shown);
    row_named(20005, "2P SPLIT SCREEN", &id);
    Test_Check(turn(20005, id, 1) == MOTECH_OK, "the split turns");
    reads(&game->rows[id - 1], "HORIZONTAL");
    holds(cvars, "g_twoPlayerLayout", "1");
    Test_Check(turn(20005, id, 1) == MOTECH_OK, "and back");

    /* Audio is one page. Spatial audio starts on and turns at once. */
    Test_Check(!row_named(20028, "AUDIO OUTPUT", &id), "audio has no page under it");
    const OptRow *spatial = row_named(20028, "SPATIAL AUDIO", &id);
    reads(spatial, "ON");
    Test_Check(turn(20028, id, 1) == MOTECH_OK, "spatial audio turns");
    holds(cvars, MOTECH_CVAR_S_SPATIAL, "0");
    Test_Check(turn(20028, id, 1) == MOTECH_OK, "and turns back");
    const OptRow *blood = row_named(20005, "BLOOD COLOR", &id);
    Test_Check(Options_RowValue(blood, text, sizeof text) == MOTECH_OK && !strcmp(text, "RED"),
               "blood starts red");

    /* Cheats go through the hooks, links open their screen, back closes through a save. */
    row_named(20032, "UNLIMITED AMMO", &id);
    Test_Check(G_MenuOptionsAction(20032, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = id, .delta = 0}) == MOTECH_OK && s_cheats[2] == 1,
               "a cheat turns on");
    row_named(20001, "VIDEO OPTIONS", &id);
    Test_Check(G_MenuOptionsAction(20001, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = id, .delta = 0}) == MOTECH_OK && s_opened == 20002,
               "video opens");
    Test_Check(G_MenuOptionsAction(20001, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = 99, .delta = 0}) == MOTECH_ERR_INVALID,
               "a row that does not exist is refused");
    Test_Check(G_MenuOptionsAction(7, &(MwuiAction){.kind = MWUI_ACT_ACTIVATE, .id = 1, .delta = 0}) == MOTECH_ERR_NOT_FOUND,
               "another owner is not an options screen");
    Test_Check(G_MenuOptionsAction(7, &(MwuiAction){.kind = MWUI_ACT_BACK, .id = 0, .delta = 0}) == MOTECH_ERR_NOT_FOUND && s_closed == 0,
               "back on another owner closes nothing");

    /* A turned music volume is heard in the song that plays: it sounds no tick and starts, fades and restarts nothing. */
    row_named(20028, "MUSIC VOLUME", &id);
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.5") == MOTECH_OK, "music volume sets");
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK && s_cues == 0 && s_tracks == 0,
               "the music volume turns with no tick and no song");
    Test_Check(motech_cvar_set(cvars, MOTECH_CVAR_S_MUSICVOLUME, "0.05") == MOTECH_OK, "music volume lowers");
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = -1}) == MOTECH_OK && s_fades == 0,
               "and at zero the song is let be, silent");

    /* The same page opens over a paused match: the level is stored and the menu track never starts there. */
    s_paused = true;
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK && s_tracks == 0 &&
                   s_fades == 0 && s_cues == 0 && strcmp(motech_cvar_find(cvars, MOTECH_CVAR_S_MUSICVOLUME)->string, "0") != 0,
               "music over a paused match changes its level and starts no menu track");
    s_closed = s_swept_back = 0;
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){.kind = MWUI_ACT_BACK, .id = 0, .delta = 0}) == MOTECH_OK && s_closed == 20028 &&
                   s_swept_back == 0,
               "a page under Options returns with no sweep");
    s_closed = 0;
    Test_Check(G_MenuOptionsAction(20001, &(MwuiAction){.kind = MWUI_ACT_BACK, .id = 0, .delta = 0}) == MOTECH_OK && s_closed == 0 &&
                   s_swept_back == 20001,
               "Options over a paused match leaves behind the sweep");
    s_paused = false;
    row_named(20028, "SOUND EFFECTS", &id);
    Test_Check(G_MenuOptionsAction(20028, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = -1}) == MOTECH_OK && s_cues == 0 && s_tracks == 0,
               "a volume of the effects turns and leaves its sound to the page");
    Test_Check(say_of(20028, "SOUND EFFECTS") == MWUI_SAY_LEVEL && say_of(20028, "MUSIC VOLUME") == MWUI_SAY_KIND,
               "the page hears a volume of the effects, as on the cartridge, and not the music's");
    const OptRow *blood_row = row_named(20005, "BLOOD COLOR", &id);
    Test_Check(blood_row && G_MenuOptionsAction(20005, &(MwuiAction){.kind = MWUI_ACT_ADJUST, .id = id, .delta = 1}) == MOTECH_OK &&
                   s_mirrored == blood_row,
               "a turned row reaches the setting of the running match");

    check_display(cvars);
    check_picture(cvars);
    check_antialiasing(cvars);
    check_lighting(cvars);
    check_audio_device(cvars);
    check_audio_rows(cvars);
    check_cheats_page();
    check_pause_parity(owners, (int)(sizeof owners / sizeof owners[0]));

    /* An unregistered cvar fails fast. */
    static const char *const ghost_labels[] = {"OFF", "ON", nullptr};
    const OptRow ghost = {.kind = OPT_ROW_TOGGLE, .caption = {.text = "GHOST"}, .cvar = "no_such_cvar", .labels = ghost_labels};
    Test_Check(Options_RowAdjust(&ghost, 1) == MOTECH_ERR_NOT_FOUND, "a missing cvar is named, never defaulted");
    holds(cvars, SYS_CVAR_SMP, threaded ? "1" : "0"); /* no other row moved it */
    check_ally_split(cvars);
    check_max_players(cvars);
    check_n64_reset(cvars);
    test_audio_table_close();
    motech_config_destroy(config);
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
}

/* No words of a menu label hold a colon, neither a port caption nor a cartridge word. */
static void check_no_label_colons(void) {
    enum { ROM_IDS = 4096 };
    for (int id = 0; id < ROM_IDS; ++id)
        Test_Check(!RomText(id) || !strchr(RomText(id), ':'), "a cartridge word has no colon");
    for (int p = 0; p < Options_PageCount(); ++p) {
        const OptPage *page = Options_PageAt(p);
        for (int i = 0; i < page->count; ++i) {
            const char *caption = Options_RowCaption(&page->rows[i]);
            Test_Check(!caption || !strchr(caption, ':'), caption ? caption : "a row without words");
        }
    }
}

int main(void) {
    check_no_label_colons();
    check_menus(false);
    check_menus(true);
    return 0;
}
