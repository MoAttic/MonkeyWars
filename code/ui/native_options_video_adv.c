/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui/n64c_menu.h"
#include "render/native_display.h"
#include "native_options_rows.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert((int)NATIVE_WINDOW_WINDOWED == (int)N64C_WIN_WINDOWED,
               "the monitor row reads the options screen's windowed mode");
_Static_assert((int)NATIVE_WINDOW_BORDERLESS == (int)N64C_WIN_BORDERLESS,
               "the monitor row reads the options screen's borderless mode");
_Static_assert((int)NATIVE_WINDOW_FULLSCREEN == (int)N64C_WIN_FULLSCREEN,
               "the monitor row reads the options screen's fullscreen mode");

static const char *const texture_names[] = {"N64 3-POINT", "SMOOTH (BILINEAR)", "SHARP (NEAREST)", NULL};
static const char *const msaa_names[] = {"OFF", "2X", "4X", "8X", NULL};
static const int msaa_values[] = {0, 2, 4, 8};
/* The field of view bar. Level 0 is ORIGINAL, level n is the angle N64C_FOV_MIN + (n - 1) * N64C_FOV_STEP, up to
 * N64C_FOV_MAX at FOV_LEVEL_MAX. The step is one degree, so the bar moves the angle smoothly. */
enum { FOV_LEVEL_MAX = (N64C_FOV_MAX - N64C_FOV_MIN) / N64C_FOV_STEP + 1 };

static int texture_read(const N64cOptions *options)
{
    return options->advanced_video.value[N64C_TEXTURE_FILTER];
}
static void texture_write(N64cOptions *options, int choice)
{
    options->advanced_video.value[N64C_TEXTURE_FILTER] = choice;
}

static int msaa_read(const N64cOptions *options)
{
    const int samples = options->advanced_video.value[N64C_MSAA];
    for (unsigned i = 0; i < sizeof msaa_values / sizeof msaa_values[0]; ++i)
        if (msaa_values[i] == samples) return (int)i;
    return 0;
}
static void msaa_write(N64cOptions *options, int choice)
{
    options->advanced_video.value[N64C_MSAA] = msaa_values[choice];
}

/* The level that shows an angle: ORIGINAL is 0, and any other angle is the nearest level inside the bar's range. */
static int fov_read(const N64cOptions *options)
{
    /* One field of view for every player: the menu shows player 1's. Settings.json keeps a field per player for whoever
     * edits it by hand, and the menu writes the same angle to all of them (fov_write). */
    const int degrees = options->player_fov[0];
    if (degrees == N64C_FOV_ORIGINAL) return 0;
    const int clamped = degrees < N64C_FOV_MIN ? N64C_FOV_MIN : degrees > N64C_FOV_MAX ? N64C_FOV_MAX : degrees;
    return 1 + (clamped - N64C_FOV_MIN + N64C_FOV_STEP / 2) / N64C_FOV_STEP;
}
static void fov_write(N64cOptions *options, int level)
{
    const int clamped = level < 0 ? 0 : level > FOV_LEVEL_MAX ? FOV_LEVEL_MAX : level;
    const int degrees = clamped == 0 ? N64C_FOV_ORIGINAL : N64C_FOV_MIN + (clamped - 1) * N64C_FOV_STEP;
    for (int slot = 0; slot < N64C_PLAYER_SLOTS; ++slot) options->player_fov[slot] = degrees;
    options->advanced_video.value[N64C_FOV] = degrees;
}
static void fov_label(int level, char *text, size_t capacity)
{
    const int clamped = level < 0 ? 0 : level > FOV_LEVEL_MAX ? FOV_LEVEL_MAX : level;
    if (clamped == 0) snprintf(text, capacity, "ORIGINAL");
    else snprintf(text, capacity, "%d DEG", N64C_FOV_MIN + (clamped - 1) * N64C_FOV_STEP);
}

static int dyn_light_read(const N64cOptions *options)
{
    return options->advanced_video.value[N64C_DYNAMIC_LIGHTING] != 0;
}
static void dyn_light_write(N64cOptions *options, int choice)
{
    options->advanced_video.value[N64C_DYNAMIC_LIGHTING] = choice ? 1 : 0;
}
static const char *const k_lighting_modes[] = {"CLASSIC", "HYBRID", "ENHANCED", NULL};
static int lighting_mode_read(const N64cOptions *options)
{
    return n64c_advanced_video_clamp(N64C_LIGHTING_MODE, options->advanced_video.value[N64C_LIGHTING_MODE]);
}
static void lighting_mode_write(N64cOptions *options, int choice)
{
    options->advanced_video.value[N64C_LIGHTING_MODE] = n64c_advanced_video_clamp(N64C_LIGHTING_MODE, choice);
}
static const char *const k_shadow_qualities[] = {"OFF", "LOW", "MEDIUM", "HIGH", NULL};
static int shadow_quality_read(const N64cOptions *options)
{
    return n64c_advanced_video_clamp(N64C_SHADOW_QUALITY, options->advanced_video.value[N64C_SHADOW_QUALITY]);
}
static void shadow_quality_write(N64cOptions *options, int choice)
{
    options->advanced_video.value[N64C_SHADOW_QUALITY] = n64c_advanced_video_clamp(N64C_SHADOW_QUALITY, choice);
}
static const char *const k_weapon_models[] ={"HIGH", "ORIGINAL", "LOW", NULL};
static int weapon_models_read(const N64cOptions *options)
{
    return options->weapon_models >= 0 && options->weapon_models <= N64C_WEAPON_MODELS_MAX
        ? options->weapon_models : N64C_WEAPON_MODELS_HIGH;
}
static void weapon_models_write(N64cOptions *options, int value)
{
    options->weapon_models = value >= 0 && value <= N64C_WEAPON_MODELS_MAX ? value : N64C_WEAPON_MODELS_HIGH;
}

static int window_read(const N64cOptions *options) { return options->display.fullscreen; }
static void window_write(N64cOptions *options, int value) { options->display.fullscreen = value; }
static const char *const k_window_modes[] = {"WINDOWED", "BORDERLESS", "FULLSCREEN", NULL}; /* N64C_WIN_* order */
static const char *const k_aspect_ratios[] = {"AUTO", "4:3", "16:9", "16:10", "21:9", NULL}; /* N64C_ASPECT_* order */
static int aspect_read(const N64cOptions *options)
{
    return options->display.aspect_ratio >= N64C_ASPECT_AUTO && options->display.aspect_ratio <= N64C_ASPECT_MAX
        ? options->display.aspect_ratio : N64C_ASPECT_AUTO;
}
static void aspect_write(N64cOptions *options, int value)
{
    options->display.aspect_ratio = value >= N64C_ASPECT_AUTO && value <= N64C_ASPECT_MAX
        ? value : N64C_ASPECT_AUTO;
}

static const char *const k_hud_layouts[] = {"CORNERS", "CENTRE", NULL};
static const char *const k_cursor_styles[] = {"SYSTEM", "STYLIZED", NULL};
/* The swap's three modes in one row: off, vsync, and adaptive (the variable refresh display's swap, with pacing on real
 * frame times). Adaptive is vsync plus the vrr flag, so an archive without r_vrr reads as ON or OFF as before. */
enum { SYNC_OFF, SYNC_ON, SYNC_ADAPTIVE };
static const char *const k_sync_modes[] = {"OFF", "ON", "ADAPTIVE (VRR)", NULL};
static int vsync_read(const N64cOptions *options)
{
    if (!options->presentation.vsync) return SYNC_OFF;
    return options->presentation.vrr ? SYNC_ADAPTIVE : SYNC_ON;
}
static void vsync_write(N64cOptions *options, int value)
{
    options->presentation.vsync = value != SYNC_OFF;
    options->presentation.vrr = value == SYNC_ADAPTIVE;
}
static int hud_read(const N64cOptions *options)
{
    const int p = NativeControlOptions_SelectedPlayer();
    const int slot = p >= 0 && p < N64C_PLAYER_SLOTS ? p : 0;
    return !options->player_hud_corners[slot];
}
static void hud_write(N64cOptions *options, int value)
{
    const int p = NativeControlOptions_SelectedPlayer();
    const int slot = p >= 0 && p < N64C_PLAYER_SLOTS ? p : 0;
    options->player_hud_corners[slot] = !value;
    if (slot == 0) options->hud_corners = !value;
}
static int fps_read(const N64cOptions *options) { return options->show_fps; }
static void fps_write(N64cOptions *options, int value) { options->show_fps = value; }
static int cursor_read(const N64cOptions *options) { return options->menu_cursor; }
static void cursor_write(N64cOptions *options, int value) { options->menu_cursor = value; }
static const char *const k_ui_filters[] = {"SHARP (NEAREST)", "SMOOTH (LINEAR)", NULL}; /* N64cUiFilter order */
static int ui_filter_read(const N64cOptions *options) { return options->ui_smooth != 0; }
static void ui_filter_write(N64cOptions *options, int value) { options->ui_smooth = value != 0; }

/* The frame rate entries. A setting none of them stands for (a saved cap of 75 or 144, or an automatic cap) is FPS_OTHER:
 * the list shows it as it is (rate_other_label) and leaves it in force until another entry is chosen. */
enum { FPS_ORIGINAL, FPS_60, FPS_120, FPS_UNLIMITED, FPS_OTHER };
static const char *const k_frame_rates[] = {"30 FPS (ORIGINAL)", "60 FPS", "120 FPS", "UNLIMITED", NULL};
static const unsigned k_fixed_cap_hz[] = {[FPS_60] = 60, [FPS_120] = 120};
static int rate_read(const N64cOptions *options)
{
    const N64cPresentationSettings *present = &options->presentation;
    if (!present->unlock) return FPS_ORIGINAL;
    if (present->cap_policy == N64C_CAP_MAX) return FPS_UNLIMITED;
    if (present->cap_policy == N64C_CAP_FIXED)
        for (int entry = FPS_60; entry <= FPS_120; ++entry)
            if (present->cap_hz == k_fixed_cap_hz[entry]) return entry;
    return FPS_OTHER;
}
static void rate_write(N64cOptions *options, int value)
{
    N64cPresentationSettings *present = &options->presentation;
    if (value == FPS_OTHER) return; /* the setting in force is already the one this entry shows */
    present->unlock = value != FPS_ORIGINAL;
    present->cap_policy = value == FPS_ORIGINAL ? N64C_CAP_AUTO : value == FPS_UNLIMITED ? N64C_CAP_MAX : N64C_CAP_FIXED;
    present->cap_hz = value == FPS_60 || value == FPS_120 ? k_fixed_cap_hz[value] : 0;
}
static void rate_other_label(const N64cOptions *options, char *text, size_t capacity)
{
    const N64cPresentationSettings *present = &options->presentation;
    if (present->cap_policy == N64C_CAP_FIXED) snprintf(text, capacity, "%u FPS", present->cap_hz);
    else snprintf(text, capacity, "AUTO");
}

/* Renderer, graphics adapter and monitor. The lists show what the host machine offers (the topology the host
 * reports), filled again each time the page opens, so a monitor plugged in since shows up. Every list starts with the
 * entry that follows the machine: AUTO for the renderer and adapter, the primary monitor otherwise. */
static const char *const k_renderer_names[N64C_RENDERERS] = {"AUTO", "OPENGL", "VULKAN", "SOFTWARE"};
static char s_monitor_text[N64C_TOPOLOGY_MAX][OPT_OUTPUT_LABEL];
static const char *s_monitor_values[N64C_TOPOLOGY_MAX + 1];
static char s_adapter_text[N64C_TOPOLOGY_MAX + 1][OPT_OUTPUT_LABEL];
static const char *s_adapter_values[N64C_TOPOLOGY_MAX + 2];
static const char *s_renderer_values[N64C_RENDERERS + 1];
static int s_renderer_choice[N64C_RENDERERS]; /* the N64C_RENDERER_* each shown entry stands for */
static int s_renderer_choices;

/* The list shows capitals, digits and punctuation, at most OPT_OUTPUT_SHOWN of them. A longer name is cut and ends in
 * three dots, so a long adapter, monitor or audio device name fits its value column. */
void options_output_label(char *out, size_t capacity, const char *prefix, const char *name)
{
    size_t limit = capacity > 0 ? capacity - 1 : 0;
    if (limit > OPT_OUTPUT_SHOWN) limit = OPT_OUTPUT_SHOWN;
    size_t at = 0;
    for (; prefix && *prefix && at < limit; ++prefix) out[at++] = *prefix;
    const size_t name_at = at;
    for (; name && *name && at < limit; ++name) {
        const unsigned char c = (unsigned char)*name;
        out[at++] = c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c >= ' ' && c < 127 ? (char)c : '?';
    }
    if (name && *name && limit >= name_at + 4) {
        at = limit - 3;
        while (at > name_at && out[at - 1] == ' ') --at;
        out[at++] = '.';
        out[at++] = '.';
        out[at++] = '.';
    }
    if (capacity > 0) out[at] = 0;
}

void options_output_prepare(void)
{
    N64cOutputTopology topology;
    n64c_options_output_topology(&topology);
    int monitors = topology.monitors < 0 ? 0 : topology.monitors > N64C_TOPOLOGY_MAX ? N64C_TOPOLOGY_MAX : topology.monitors;
    for (int i = 0; i < monitors; ++i) {
        char number[8];
        snprintf(number, sizeof number, "%d: ", i + 1);
        options_output_label(s_monitor_text[i], sizeof s_monitor_text[i], number, topology.monitor[i]);
        s_monitor_values[i] = s_monitor_text[i];
    }
    if (!monitors) {
        snprintf(s_monitor_text[0], sizeof s_monitor_text[0], "PRIMARY");
        s_monitor_values[monitors++] = s_monitor_text[0];
    }
    s_monitor_values[monitors] = NULL;

    s_renderer_choices = 0;
    for (int i = 0; i < N64C_RENDERERS; ++i)
        if (i == N64C_RENDERER_AUTO || (topology.renderers & (1u << i))) {
            s_renderer_values[s_renderer_choices] = k_renderer_names[i];
            s_renderer_choice[s_renderer_choices++] = i;
        }
    s_renderer_values[s_renderer_choices] = NULL;

    int adapters = topology.adapters < 0 ? 0 : topology.adapters > N64C_TOPOLOGY_MAX ? N64C_TOPOLOGY_MAX : topology.adapters;
    snprintf(s_adapter_text[0], sizeof s_adapter_text[0], "AUTO");
    s_adapter_values[0] = s_adapter_text[0];
    for (int i = 0; i < adapters; ++i) {
        options_output_label(s_adapter_text[i + 1], sizeof s_adapter_text[i + 1], "", topology.adapter[i]);
        s_adapter_values[i + 1] = s_adapter_text[i + 1];
    }
    s_adapter_values[adapters + 1] = NULL;
}

/* The Monitor row follows the display mode: greyed while windowed (the window is dragged freely), with one monitor
 * and where the host cannot move windows, live in Borderless Window and Fullscreen. */
int options_output_monitor_greyed(const N64cOptions *options, const N64cOutputTopology *topology)
{
    return native_monitor_row_state(options->display.fullscreen, topology->monitors, topology->monitor_select != 0) ==
           NATIVE_MONITOR_GREYED;
}

static int monitor_read(const N64cOptions *options)
{
    N64cOutputTopology topology;
    n64c_options_output_topology(&topology);
    const int saved = options->output.monitor;
    if (saved >= 0 && saved < topology.monitors) return saved;
    return topology.primary_monitor >= 0 && topology.primary_monitor < topology.monitors ? topology.primary_monitor : 0;
}
static void monitor_write(N64cOptions *options, int choice) { options->output.monitor = choice; }

static int renderer_read(const N64cOptions *options)
{
    for (int i = 0; i < s_renderer_choices; ++i)
        if (s_renderer_choice[i] == options->output.renderer) return i;
    return 0;
}
static void renderer_write(N64cOptions *options, int choice)
{
    options->output.renderer = s_renderer_choice[choice < s_renderer_choices ? choice : 0];
}

static int adapter_read(const N64cOptions *options)
{
    N64cOutputTopology topology;
    n64c_options_output_topology(&topology);
    const char *saved = options->output.adapter;
    for (int i = 0; saved[0] && i < topology.adapters && i < N64C_TOPOLOGY_MAX; ++i)
        if (!strcmp(topology.adapter[i], saved)) return i + 1;
    return 0;
}
static void adapter_write(N64cOptions *options, int choice)
{
    N64cOutputTopology topology;
    n64c_options_output_topology(&topology);
    memset(options->output.adapter, 0, sizeof options->output.adapter);
    if (choice > 0 && choice <= topology.adapters && choice <= N64C_TOPOLOGY_MAX)
        snprintf(options->output.adapter, sizeof options->output.adapter, "%s", topology.adapter[choice - 1]);
}

const OptRow k_video_rows[OPT_VIDEO_ROWS] = {
    {.kind = ROW_LIST, .section = 0, .caption = "DISPLAY MODE:", .values = k_window_modes, .what = N64C_DO_WINDOW,
     .read = window_read, .write = window_write},
    {.kind = ROW_RESOLUTION, .section = 0, .caption = "RESOLUTION:", .what = N64C_DO_WINDOW},
    {.kind = ROW_LIST, .section = 0, .caption = "ASPECT RATIO:", .values = k_aspect_ratios,
     .what = N64C_DO_ASPECT_RATIO, .read = aspect_read, .write = aspect_write},
    {.kind = ROW_LIST, .section = 0, .caption = "FRAME RATE:", .values = k_frame_rates, .what = N64C_DO_PRESENTATION,
     .read = rate_read, .write = rate_write, .requires = N64C_VIDEO_FRAME_RATE, .other_label = rate_other_label},
    {.kind = ROW_LIST, .section = 0, .caption = "VSYNC:", .values = k_sync_modes, .what = N64C_DO_PRESENTATION,
     .read = vsync_read, .write = vsync_write, .requires = N64C_VIDEO_VSYNC},
    {.kind = ROW_LIST, .section = 0, .caption = "MONITOR:", .values = s_monitor_values, .what = N64C_DO_OUTPUT,
     .read = monitor_read, .write = monitor_write},
    {.kind = ROW_SLIDER, .section = 1, .caption = "BRIGHTNESS:", .what = N64C_DO_BRIGHTNESS},
    {.kind = ROW_LIST, .section = 1, .caption = "TEXTURE FILTER:", .values = texture_names, .what = N64C_DO_ADVANCED_VIDEO,
     .read = texture_read, .write = texture_write, .requires = N64C_VIDEO_ADVANCED},
    {.kind = ROW_MSAA, .section = 1, .caption = "ANTI-ALIASING:", .values = msaa_names, .what = N64C_DO_ADVANCED_VIDEO,
     .read = msaa_read, .write = msaa_write, .requires = N64C_VIDEO_MSAA_LEVELS},
    {.kind = ROW_LIST, .section = 1, .caption = "DYNAMIC LIGHTING:", .values = k_toggles, .what = N64C_DO_ADVANCED_VIDEO,
     .read = dyn_light_read, .write = dyn_light_write, .requires = N64C_VIDEO_ADVANCED},
    {.kind = ROW_LIST, .section = 1, .caption = "LIGHTING MODE:", .values = k_lighting_modes, .what = N64C_DO_ADVANCED_VIDEO,
     .read = lighting_mode_read, .write = lighting_mode_write, .requires = N64C_VIDEO_ADVANCED},
    {.kind = ROW_LIST, .section = 1, .caption = "SHADOW QUALITY:", .values = k_shadow_qualities, .what = N64C_DO_ADVANCED_VIDEO,
     .read = shadow_quality_read, .write = shadow_quality_write, .requires = N64C_VIDEO_ADVANCED},
    {.kind = ROW_LIST, .section = 1, .caption = "WEAPON DETAIL:", .values = k_weapon_models,
     .what = N64C_DO_WEAPON_MODELS, .read = weapon_models_read, .write = weapon_models_write},
    {.kind = ROW_LIST, .section = 1, .caption = "RENDERER:", .values = s_renderer_values, .what = N64C_DO_OUTPUT,
     .read = renderer_read, .write = renderer_write},
    {.kind = ROW_LIST, .section = 1, .caption = "GPU ADAPTER:", .values = s_adapter_values, .what = N64C_DO_OUTPUT,
     .read = adapter_read, .write = adapter_write},
    {.kind = ROW_SLIDER, .section = 1, .caption = "FIELD OF VIEW:", .what = N64C_DO_PLAYER_FOV,
     .level_max = FOV_LEVEL_MAX, .options_read = fov_read, .options_write = fov_write, .level_label = fov_label},
    {.kind = ROW_LIST, .section = 2, .caption = "FPS COUNTER:", .values = k_toggles, .what = N64C_DO_SHOW_FPS,
     .read = fps_read, .write = fps_write},
    {.kind = ROW_LIST, .section = 2, .caption = "MENU CURSOR:", .values = k_cursor_styles, .what = N64C_DO_MENU_CURSOR,
     .read = cursor_read, .write = cursor_write},
    {.kind = ROW_LIST, .section = 2, .caption = "UI FILTER:", .values = k_ui_filters, .what = N64C_DO_UI_FILTER,
     .read = ui_filter_read, .write = ui_filter_write},
    {.kind = ROW_BACK},
};

const OptRow k_player_settings_rows[OPT_PLAYER_SETTINGS_ROWS] = {
    {.kind = ROW_LIST, .section = 0, .caption = "HUD LAYOUT:", .values = k_hud_layouts, .what = N64C_DO_HUD,
     .read = hud_read, .write = hud_write},
    {.kind = ROW_BACK},
};
