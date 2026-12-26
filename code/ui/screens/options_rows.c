/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The options page tables (the native hierarchy and tabs) and the builder and adjuster that serve them.
 */
#include "ui/screens/options_rows.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/audio.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "ui/screens/rom_text.h"

/* Shared choice labels. */
static const char *const k_onoff[] = {"OFF", "ON", nullptr};
static const char *const k_blood[] = {"RED", "GREEN", "NONE", nullptr};
static const char *const k_bodies[] = {"ORIGINAL", "10 SECONDS", "30 SECONDS", "1 MINUTE", "5 MINUTES", "10 MINUTES",
                                       "ALWAYS", nullptr};
static const char *const k_bodies_values[] = {"0", "10", "30", "60", "300", "600", "-1", nullptr};
static const char *const k_gibs[] = {"OFF", "ORIGINAL", "ENHANCED", "HIGH", nullptr};
static const char *const k_two_player[] = {"SIDE BY SIDE", "STACKED", nullptr};
static const char *const k_three_player[] = {"LEFT", "CENTER", "RIGHT", nullptr};
static const char *const k_window[] = {"WINDOWED", "BORDERLESS", "FULLSCREEN", nullptr};
static const char *const k_aspect[] = {"AUTO", "4:3", "16:9", "16:10", "21:9", nullptr};
static const char *const k_filter[] = {"N64 3-POINT", "SMOOTH (BILINEAR)", "SHARP (NEAREST)", nullptr};
static const char *const k_aa_level[] = {"OFF", "2X", "4X", "8X", nullptr};
static const char *const k_aa_level_values[] = {"0", "2", "4", "8", nullptr};
static const char *const k_aa_method[] = {"MSAA", "SUPERSAMPLE", nullptr};
static const char *const k_aa_method_values[] = {"msaa", "ssaa", nullptr};
static const char *const k_lines[] = {"WINDOW", "240P (ORIGINAL)", "480P", "720P", "1080P", nullptr};
static const char *const k_lines_values[] = {"0", "240", "480", "720", "1080", nullptr};
/* The picture of the original console: 240 lines, its edges anti-aliased, the video output's blur on the way to the screen
 * and its three point texture filter. MSAA at four samples stands for the console's coverage anti-aliasing, a level every
 * GPU the port runs on makes. */
static const OptPresetValue k_original_preset[] = {
    {"r_renderLines", "240"}, {"r_aaMethod", "msaa"},   {"r_msaa", "4"},
    {"r_renderScaleSmooth", "1"}, {"r_textureFilter", "0"}, {nullptr, nullptr},
};
static const char *const k_renderer[] = {"AUTO", "OPENGL", "VULKAN", "SOFTWARE", nullptr};
static const char *const k_renderer_values[] = {"auto", "opengl", "vulkan", "software", nullptr};
static const char *const k_fov[] = {"ORIGINAL", "70", "75", "80", "85", "90", "95", "100", "105", "110", nullptr};
static const char *const k_fov_values[] = {"0", "70", "75", "80", "85", "90", "95", "100", "105", "110", nullptr};
static const char *const k_lighting[] = {"AUTHENTIC", "DYNAMIC", nullptr};
static const char *const k_fog[] = {"OFF", "ON", "VOLUMETRIC", nullptr};
static const char *const k_shadow[] = {"OFF", "LOW", "MEDIUM", "HIGH", nullptr};
static const char *const k_weapons[] = {"HIGH", "ORIGINAL", "LOW", nullptr};
/* Tab names of the Video options (20002) and Game options (20005) pages: port words, the cartridge has no tab strings. */
static const char *const k_video_tabs[] = {"DISPLAY", "GRAPHICS", "PICTURE", "INTERFACE"};
static const char *const k_game_tabs[] = {"MATCH", "GENERAL"};
/* The window sizes RESOLUTION steps through: the automatic size (0 by 0), then the fixed ones, smallest first. */
static const struct {
    long width, height;
} k_sizes[] = {{0, 0}, {640, 480}, {960, 720}, {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
enum { SIZE_COUNT = sizeof k_sizes / sizeof k_sizes[0] };
/* The FRAME LIMIT entries and the cap each one writes. The cartridge drew at most 30 pictures a second. */
static const char *const k_limits[] = {"AUTO", "30 FPS (ORIGINAL)", "60 FPS", "120 FPS", "UNLIMITED"};
static const char *const k_limit_caps[] = {"auto", "30", "60", "120", "max"};
enum { LIMIT_COUNT = sizeof k_limits / sizeof k_limits[0], LIMIT_AUTO = 0, LIMIT_NONE = LIMIT_COUNT - 1 };
static_assert(sizeof k_limits == sizeof k_limit_caps, "a cap for each frame limit");
/* The SYNC entries: how a picture waits for the display. Each writes both cvars, so no pair the display refuses is ever set. */
static const struct {
    const char *label, *vsync, *vrr;
} k_syncs[] = {{"OFF", "0", "0"}, {"VSYNC", "1", "0"}, {"VARIABLE", "1", "1"}};
enum { SYNC_COUNT = sizeof k_syncs / sizeof k_syncs[0] };
/** Most characters of a monitor or audio device name a row shows. A longer name ends in three dots. */
enum { OUTPUT_SHOWN = 20 };

/* The text argument of a row macro is either a string literal, a port word the cartridge has no string for, or ROM(id) for
 * a cartridge string of rom_text.h. The ON and OFF choice labels stay literal: the cartridge numbers OFF (126) but has no
 * ON string, and the two read as one pair. */
#define ROM(id) .rom_id = (id)

/* A literal caption sets .text positionally and leaves rom_id zero on purpose. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"

#define OPT_TOGGLE(text, name) {.kind = OPT_ROW_TOGGLE, .caption = {text}, .cvar = (name), .labels = k_onoff, .section = -1}
#define OPT_RANGE(text, name, lo, hi, by) \
    {.kind = OPT_ROW_RANGE, .caption = {text}, .cvar = (name), .min = (lo), .max = (hi), .step = (by), .section = -1}
#define LEVEL(text, id) {.kind = OPT_ROW_AUDIO_LEVEL, .caption = {text}, .cvar = (id), .section = -1}
#define AUDIO(text, id) {.kind = OPT_ROW_AUDIO, .caption = {text}, .cvar = (id), .section = -1}
#define OPT_CHOICE(text, name, list) \
    {.kind = OPT_ROW_CHOICE, .caption = {text}, .cvar = (name), .labels = (list), .section = -1}
#define SEC_LABEL(sec, text) {.kind = OPT_ROW_LABEL, .caption = {text}, .section = (sec)}
#define SEC_TOGGLE(sec, text, name) \
    {.kind = OPT_ROW_TOGGLE, .caption = {text}, .cvar = (name), .labels = k_onoff, .section = (sec)}
#define SEC_RANGE(sec, text, name, lo, hi, by, pct) \
    {.kind = OPT_ROW_RANGE, .caption = {text}, .cvar = (name), .min = (lo), .max = (hi), .step = (by), \
     .section = (sec), .percent = (pct)}
#define SEC_CHOICE(sec, text, name, list) \
    {.kind = OPT_ROW_CHOICE, .caption = {text}, .cvar = (name), .labels = (list), .section = (sec)}
#define SEC_CHOICE_TEXT(sec, text, name, list, texts) \
    {.kind = OPT_ROW_CHOICE, .caption = {text}, .cvar = (name), .labels = (list), .values = (texts), .section = (sec)}
/* A list drawn as a bar, which stops at its ends as every bar does. */
#define SEC_CHOICE_BAR(sec, text, name, list, texts) \
    {.kind = OPT_ROW_CHOICE, .caption = {text}, .cvar = (name), .labels = (list), .values = (texts), .section = (sec), .bar = true}
#define SEC_PRESET(sec, text, list) {.kind = OPT_ROW_CHOICE, .caption = {text}, .preset = (list), .section = (sec)}
#define CHEAT(text, index) {.kind = OPT_ROW_CHEAT, .caption = {text}, .target = (index), .labels = k_onoff, .section = -1}
#define LINK(text, owner) {.kind = OPT_ROW_LINK, .caption = {text}, .target = (owner), .section = -1}
#define SEC_OUTPUT(sec, what, text, name) {.kind = (what), .caption = {text}, .cvar = (name), .section = (sec)}
/* The audio rows show the options of MoTech's table, so their values and refusals are the table's own. */
#define CREDIT(line) {.kind = OPT_ROW_CREDIT, .target = (line), .section = -1}
#define SAVE(text) {.kind = OPT_ROW_SAVE, .caption = {text}, .section = -1}
#define BACK {.kind = OPT_ROW_BACK, .caption = {ROM(ROM_TEXT_GO_BACK)}, .section = -1}

/* Rows with a literal caption are port words: the cartridge has no GAMMA, TWO PLAYER SCREEN, MUSIC, SOUND, APPLY, VIDEO
 * OPTIONS, GAME OPTIONS, EXPANSIONS or any enhanced option string. Options (20001) and the pages under it are the port's own
 * native pages, as they were on v1.0. */
static const OptRow k_archive_rows[] = {
    OPT_CHOICE(ROM(ROM_TEXT_BLOOD_COLOR), "g_bloodColor", k_blood),
    OPT_CHOICE("TWO PLAYER SCREEN:", "g_twoPlayerLayout", k_two_player),
    {.kind = OPT_ROW_RANGE, .caption = {"GAMMA:"}, .cvar = "r_brightness", .min = 0, .max = 100, .step = 5,
     .section = -1, .percent = true},
    BACK,
};
static const OptRow k_volume_rows[] = {
    LEVEL("SOUND:", MOTECH_CVAR_S_VOLUME),
    LEVEL("MUSIC:", MOTECH_CVAR_S_MUSICVOLUME),
    BACK,
};
static const OptRow k_popup_rows[] = {
    LEVEL("SOUND:", MOTECH_CVAR_S_VOLUME),
    LEVEL("MUSIC:", MOTECH_CVAR_S_MUSICVOLUME),
    SAVE("APPLY"),
    BACK,
};
static const OptRow k_cheat_rows[] = {
    CHEAT(ROM(ROM_TEXT_ALL_WEAPONS), 0),
    CHEAT(ROM(ROM_TEXT_UNLIMITED_AMMO), 1),
    CHEAT(ROM(ROM_TEXT_ALL_CHARACTERS), 2),
    CHEAT(ROM(ROM_TEXT_EXTRA_MODES), 3),
    LINK("CREDITS", OPT_PAGE_CREDITS),
    BACK,
};
static const OptRow k_options_rows[] = {
    LINK("VIDEO OPTIONS", 20002),
    LINK(ROM(ROM_TEXT_SOUND_OPTIONS), 20028),
    LINK(ROM(ROM_TEXT_PLAYER_OPTIONS), 5),
    LINK("GAME OPTIONS", 20005),
    LINK(ROM(ROM_TEXT_CHEATS), 20032),
    LINK("EXPANSIONS", 20035),
    BACK,
};
static const OptRow k_video_rows[] = {
    /* Tab 0: DISPLAY */
    SEC_CHOICE(0, "DISPLAY MODE:", SYS_CVAR_FULLSCREEN, k_window),
    SEC_OUTPUT(0, OPT_ROW_RESOLUTION, ROM(ROM_TEXT_RESOLUTION), SYS_CVAR_WINDOW_WIDTH),
    SEC_CHOICE_TEXT(0, "RENDER RESOLUTION:", "r_renderLines", k_lines, k_lines_values),
    SEC_CHOICE(0, "ASPECT RATIO:", SYS_CVAR_ASPECT_RATIO, k_aspect),
    SEC_CHOICE_BAR(0, "FIELD OF VIEW:", "r_fov", k_fov, k_fov_values),
    SEC_OUTPUT(0, OPT_ROW_FRAME_LIMIT, "FRAME LIMIT:", SYS_CVAR_FPS_CAP),
    SEC_OUTPUT(0, OPT_ROW_SYNC, "SYNC:", SYS_CVAR_VSYNC),
    SEC_OUTPUT(0, OPT_ROW_MONITOR, "MONITOR:", SYS_CVAR_DISPLAY),
    SEC_CHOICE_TEXT(0, "RENDERER:", SYS_CVAR_RENDERER, k_renderer, k_renderer_values),
    /* Tab 1: GRAPHICS */
    SEC_RANGE(1, ROM(ROM_TEXT_BRIGHTNESS), "r_brightness", 0, 100, 5, true),
    SEC_CHOICE(1, "LEVEL LIGHTING:", "r_levelDynamicLighting", k_lighting),
    SEC_TOGGLE(1, "WEAPON LIGHTING:", "r_weaponDynamicLighting"),
    SEC_TOGGLE(1, "PROP LIGHTING:", "r_propDynamicLighting"),
    SEC_TOGGLE(1, "BUMP MAPS:", "r_bumpMaps"),
    SEC_CHOICE(1, "SHADOW QUALITY:", "r_shadowQuality", k_shadow),
    SEC_CHOICE(1, "FOG:", "r_fog", k_fog),
    SEC_CHOICE(1, "WEAPON DETAIL:", "g_weaponModels", k_weapons),
    SEC_LABEL(1, "ENHANCED OPTIONS"),
    {.kind = OPT_ROW_TOGGLE, .caption = {"THREADED PRESENT (EXPERIMENTAL)"}, .cvar = SYS_CVAR_SMP,
     .labels = k_onoff, .section = 1, .experimental = true},
    /* Tab 2: PICTURE */
    SEC_PRESET(2, "ORIGINAL PRESET", k_original_preset),
    SEC_CHOICE_TEXT(2, "AA METHOD:", "r_aaMethod", k_aa_method, k_aa_method_values),
    SEC_CHOICE_TEXT(2, "AA LEVEL:", "r_msaa", k_aa_level, k_aa_level_values),
    SEC_CHOICE(2, "TEXTURE FILTER:", "r_textureFilter", k_filter),
    SEC_TOGGLE(2, "VI BLUR:", "r_renderScaleSmooth"),
    /* Tab 3: INTERFACE */
    SEC_TOGGLE(3, "FPS COUNTER:", "r_showFps"),
    SEC_TOGGLE(3, "HUD CORNERS:", "r_hudCorners"),
    SEC_TOGGLE(3, "MENU CURSOR:", "ui_menuCursor"),
    SEC_TOGGLE(3, "ENHANCED MENUS:", SYS_CVAR_ENHANCED_MENUS),
    BACK,
};
static const OptRow k_game_rows[] = {
    /* Tab 0: MATCH */
    SEC_CHOICE(0, ROM(ROM_TEXT_BLOOD_COLOR), "g_bloodColor", k_blood),
    SEC_CHOICE(0, ROM(ROM_TEXT_LAYOUT_2P), "g_twoPlayerLayout", k_two_player),
    SEC_CHOICE(0, "3 PLAYER LAYOUT:", "g_threePlayerLayout", k_three_player),
    SEC_TOGGLE(0, "FRAG TAG BUG:", "g_fragTagBug"),
    SEC_TOGGLE(0, "RAGDOLLS:", "g_ragdoll"),
    SEC_CHOICE(0, "GIBS:", "g_gibs", k_gibs),
    SEC_CHOICE_TEXT(0, "BODIES STAY:", "g_corpsefade", k_bodies, k_bodies_values),
    SEC_TOGGLE(0, "FOOT IK:", "g_footik"),
    /* Tab 1: GENERAL */
    SEC_TOGGLE(1, "SKIP INTRO:", "g_skipIntro"),
    SEC_TOGGLE(1, "FLYOVER RUN:", "g_flyoverRun"),
    SEC_TOGGLE(1, "CENSORED MODELS:", "g_censoredModels"),
    BACK,
};
static const OptRow k_sound_rows[] = {
    LEVEL("MASTER:", MOTECH_CVAR_S_VOLUME),
    LEVEL("EFFECTS:", MOTECH_CVAR_S_SFXVOLUME),
    LEVEL("MUSIC:", MOTECH_CVAR_S_MUSICVOLUME),
    LEVEL("VOICE:", MOTECH_CVAR_S_VOICEVOLUME),
    LINK("AUDIO OUTPUT", 20034),
    BACK,
};
static const OptRow k_sound_output_rows[] = {
    AUDIO("AUDIO DEVICE:", MOTECH_CVAR_S_DEVICE),
    AUDIO("SPEAKERS:", MOTECH_CVAR_S_SPEAKERS),
    AUDIO("SPATIAL AUDIO:", MOTECH_CVAR_S_SPATIAL),
    AUDIO("MUTE IN BACKGROUND:", MOTECH_CVAR_S_MUTEUNFOCUSED),
    AUDIO("AUDIO BUFFER:", MOTECH_CVAR_S_LATENCY),
    BACK,
};
static const OptRow k_cheats_rows[] = {
    CHEAT(ROM(ROM_TEXT_ALL_WEAPONS), 0),
    CHEAT(ROM(ROM_TEXT_UNLIMITED_AMMO), 1),
    CHEAT(ROM(ROM_TEXT_ALL_CHARACTERS), 2),
    CHEAT(ROM(ROM_TEXT_EXTRA_MODES), 3),
    OPT_TOGGLE("ENABLE ALL CHEATS:", "g_enableAllCheats"),
    OPT_TOGGLE("ENABLE ALL UNLOCKS:", "g_enableAllUnlocks"),
    LINK("CREDITS", OPT_PAGE_CREDITS),
    BACK,
};
static const OptRow k_credits_rows[] = {
    CREDIT(0), CREDIT(1), CREDIT(2), CREDIT(3), CREDIT(4), CREDIT(5), CREDIT(6), CREDIT(7), CREDIT(8), CREDIT(9),
    BACK,
};
static_assert(sizeof k_credits_rows / sizeof k_credits_rows[0] == OPT_CREDITS_SHOWN + 1, "a row for each line shown");

/* The number of entries of a table. */
#define ENTRIES(table) ((int)(sizeof(table) / sizeof((table)[0])))
#define PAGE(id, label, width, table) {.owner = (id), .name = (label), .min_w = (width), .rows = (table), .count = ENTRIES(table)}
/* Room in design units that sets GO BACK apart from the row above it. */
#define BACK_GAP 3.8f
/* The first page of the options: a pane 1060 by 708 pixels large at 1080 lines, with larger words and GO BACK set apart. */
#define ROOT_PAGE(id, label, table)                                                                      \
    {.owner = (id), .name = (label), .min_w = 235.6f, .rows = (table), .count = ENTRIES(table), .row_h = 17.6f, \
     .letters = 1.15f, .back_gap = BACK_GAP}
/* A page whose cursor opens on GO BACK, its last row. */
#define BACK_PAGE(id, label, width, table) \
    {.owner = (id), .name = (label), .min_w = (width), .rows = (table), .count = ENTRIES(table), .start_on_back = true}
#define TAB_PAGE(id, label, tab_table, width, table, gap)                                               \
    {.owner = (id), .name = (label), .tabs = (tab_table), .tab_count = ENTRIES(tab_table), .min_w = (width), \
     .rows = (table), .count = ENTRIES(table), .back_gap = (gap)}

static const OptPage k_pages[] = {
    PAGE(4, "Archive options", 280.0f, k_archive_rows),
    PAGE(6, "Volume options", 260.0f, k_volume_rows),
    PAGE(13, "Volume sliders", 260.0f, k_popup_rows),
    BACK_PAGE(28, "Cheats archive", 240.0f, k_cheat_rows),
    ROOT_PAGE(20001, "Options", k_options_rows),
    TAB_PAGE(20002, "Video options", k_video_tabs, 300.0f, k_video_rows, BACK_GAP),
    TAB_PAGE(20005, "Game options", k_game_tabs, 290.0f, k_game_rows, 0.0f),
    PAGE(20028, "Sound options", 260.0f, k_sound_rows),
    PAGE(20029, "Sound apply confirmation", 260.0f, k_popup_rows),
    PAGE(20030, "Apply changes confirmation", 260.0f, k_popup_rows),
    BACK_PAGE(20032, "Cheats", 260.0f, k_cheats_rows),
    BACK_PAGE(OPT_PAGE_CREDITS, "Credits", 260.0f, k_credits_rows),
    PAGE(20034, "Audio output", 300.0f, k_sound_output_rows),
};

#pragma clang diagnostic pop

/** The live node storage of one page. */
typedef struct OptBuilt {
    const OptPage *page;
    MwuiNode root;
    MwuiNode kids[OPT_MAX_ROWS + 2]; /* one slot for the tab strip and one for the room above GO BACK */
    char vkey[OPT_MAX_ROWS][8];
} OptBuilt;

static OptBinding s_bind;
static bool s_bound;
static OptBuilt s_built[sizeof k_pages / sizeof k_pages[0]];
static int s_tab[sizeof k_pages / sizeof k_pages[0]];
/* The monitors and playback devices of the machine, read again at every build and turn that shows them. */
static OptOutputs s_outputs;
/* The credits roll: the line at the top and the ticks it has stood there. */
static int s_credits_top, s_credits_ticks;

int Options_Bind(const OptBinding *binding) {
    if (!binding || !binding->cvars || !binding->config || !binding->cheat_is_on || !binding->cheat_set ||
        !binding->cheat_is_locked || !binding->outputs || !binding->credits_line || !binding->audio)
        return MOTECH_ERR_INVALID;
    s_bind = *binding;
    s_bound = true;
    return MOTECH_OK;
}

const OptPage *Options_PageFind(int owner) {
    for (size_t i = 0; i < sizeof k_pages / sizeof k_pages[0]; ++i)
        if (k_pages[i].owner == owner)
            return &k_pages[i];
    return nullptr;
}

int Options_PageCount(void) { return (int)(sizeof k_pages / sizeof k_pages[0]); }

const OptPage *Options_PageAt(int index) {
    return index >= 0 && index < Options_PageCount() ? &k_pages[index] : nullptr;
}

int Options_TabAdjust(const OptPage *page, int delta) {
    if (!page || page->tab_count <= 0 || (delta != -1 && delta != 1))
        return MOTECH_ERR_INVALID;
    const ptrdiff_t slot = page - k_pages;
    if (slot < 0 || slot >= Options_PageCount())
        return MOTECH_ERR_INVALID;
    s_tab[slot] = (s_tab[slot] + delta + page->tab_count) % page->tab_count;
    return MOTECH_OK;
}

int Options_TabSet(const OptPage *page, int index) {
    if (!page || page->tab_count <= 0 || index < 0 || index >= page->tab_count)
        return MOTECH_ERR_INVALID;
    const ptrdiff_t slot = page - k_pages;
    if (slot < 0 || slot >= Options_PageCount())
        return MOTECH_ERR_INVALID;
    s_tab[slot] = index;
    return MOTECH_OK;
}

void Options_TabReset(const OptPage *page) {
    if (!page)
        return;
    const ptrdiff_t slot = page - k_pages;
    if (slot >= 0 && slot < Options_PageCount())
        s_tab[slot] = 0;
}

/**
 * Finds the live cvar of a row.
 * @param row Row table entry.
 * @return The cvar, or nullptr when unbound or never registered.
 */
static const MoTechCvar *row_cvar(const OptRow *row) {
    if (!s_bound || !row->cvar)
        return nullptr;
    return motech_cvar_find(s_bind.cvars, row->cvar);
}

/**
 * Parses a whole decimal number and refuses trailing text.
 * @param text Cvar text.
 * @param out Receives the number.
 * @return True when the text is a whole number.
 */
static bool parse_whole(const char *text, long *out) {
    char *end = nullptr;
    errno = 0;
    long number = strtol(text, &end, 10);
    if (!text[0] || *end || errno)
        return false;
    *out = number;
    return true;
}

/**
 * Finds the choice index of a cvar text.
 * @param row Choice row.
 * @param text Cvar text.
 * @return The index, or -1 when the text names no choice.
 */
static int choice_index(const OptRow *row, const char *text) {
    long number;
    if (row->values) {
        for (int i = 0; row->values[i]; ++i)
            if (!strcmp(row->values[i], text))
                return i;
        return -1;
    }
    if (!parse_whole(text, &number) || number < 0)
        return -1;
    for (int i = 0; row->labels[i]; ++i)
        if (i == number)
            return i;
    return -1;
}

/**
 * Tells whether a row steps through a list the machine or the port gives, not through labels of its table.
 * @param row Row table entry.
 * @return True for the resolution, frame limit, sync and monitor rows.
 */
static bool is_output(const OptRow *row) {
    return row->kind == OPT_ROW_RESOLUTION || row->kind == OPT_ROW_FRAME_LIMIT || row->kind == OPT_ROW_SYNC ||
           row->kind == OPT_ROW_MONITOR;
}

/**
 * Tells whether a row shows an option of the audio options table.
 * @param row Row table entry.
 * @return True for the audio rows.
 */
static bool is_audio(const OptRow *row) {
    return row->kind == OPT_ROW_AUDIO_LEVEL || row->kind == OPT_ROW_AUDIO;
}

/**
 * Finds the option of an audio row.
 * @param row Audio row.
 * @param table Receives the table when the option is found.
 * @return The option, or nullptr while no audio is open.
 */
static const MoTechAudioOptionDesc *row_option(const OptRow *row, MoTechAudioOptions **table) {
    *table = s_bound ? s_bind.audio() : nullptr;
    return *table ? motech_audio_options_find(*table, row->cvar) : nullptr;
}

/**
 * Reads a cvar as a whole number.
 * @param name Cvar name.
 * @param out Receives the number.
 * @return True when the cvar is registered and holds one.
 */
static bool cvar_whole(const char *name, long *out) {
    const MoTechCvar *var = s_bound ? motech_cvar_find(s_bind.cvars, name) : nullptr;
    return var && parse_whole(var->string, out);
}

/**
 * Tells whether the game runs in a window, the one mode with a size of its own.
 * @return True for the windowed mode.
 */
static bool windowed(void) {
    long mode;
    return cvar_whole(SYS_CVAR_FULLSCREEN, &mode) && mode == 0;
}

/** Reads what the machine offers now, so an output plugged in since the last read shows. */
static void outputs_read(void) {
    s_outputs = (OptOutputs){0};
    if (s_bound)
        s_bind.outputs(&s_outputs);
}

/**
 * Tells whether a row is greyed: a cheat the profiles have not earned, the resolution outside a window, whose size is then
 * the display's own, and the monitor in a window or with no second one to move to. A greyed setting keeps its value.
 * @param row Row table entry.
 * @return True for a greyed row.
 */
static bool row_disabled(const OptRow *row) {
    if (!s_bound)
        return false;
    switch (row->kind) {
    case OPT_ROW_CHEAT:
        return s_bind.cheat_is_locked(row->target) != 0;
    case OPT_ROW_RESOLUTION:
        return !windowed();
    case OPT_ROW_MONITOR:
        return windowed() || s_outputs.monitor_count < 2;
    case OPT_ROW_AUDIO_LEVEL:
    case OPT_ROW_AUDIO: {
        MoTechAudioOptions *table;
        return !row_option(row, &table);
    }
    default:
        return false;
    }
}

/**
 * Counts the entries of an output row.
 * @param row Output row.
 * @return The entry count, 0 with nothing to choose.
 */
static int output_count(const OptRow *row) {
    switch (row->kind) {
    case OPT_ROW_RESOLUTION:
        return SIZE_COUNT;
    case OPT_ROW_FRAME_LIMIT:
        return LIMIT_COUNT;
    case OPT_ROW_SYNC:
        return SYNC_COUNT;
    default:
        return s_outputs.monitor_count;
    }
}

/**
 * Finds the entry an output row stands on.
 * @param row Output row.
 * @param text Text of its cvar.
 * @return The entry, or -1 for a setting that is none of them.
 */
static int output_index(const OptRow *row, const char *text) {
    long number, height;
    switch (row->kind) {
    case OPT_ROW_RESOLUTION:
        for (int i = 0; i < SIZE_COUNT; ++i)
            if (parse_whole(text, &number) && cvar_whole(SYS_CVAR_WINDOW_HEIGHT, &height) &&
                k_sizes[i].width == number && k_sizes[i].height == height)
                return i;
        return -1;
    case OPT_ROW_SYNC: {
        const MoTechCvar *vrr = motech_cvar_find(s_bind.cvars, SYS_CVAR_VRR);
        for (int i = 0; vrr && i < SYNC_COUNT; ++i)
            if (!strcmp(text, k_syncs[i].vsync) && !strcmp(vrr->string, k_syncs[i].vrr))
                return i;
        return -1;
    }
    case OPT_ROW_FRAME_LIMIT:
        /* With the unlock off the display paces the pictures, which is what AUTO does. A cap of 0 is no cap. */
        if (cvar_whole(SYS_CVAR_FPS_UNLOCK, &number) && number == 0)
            return LIMIT_AUTO;
        for (int i = 0; i < LIMIT_COUNT; ++i)
            if (!strcmp(text, k_limit_caps[i]))
                return i;
        return strcmp(text, "0") ? -1 : LIMIT_NONE;
    default:
        return parse_whole(text, &number) && number >= 0 && number < s_outputs.monitor_count ? (int)number : -1;
    }
}

/**
 * Stores one entry of an output row.
 * @param row Output row.
 * @param index Entry below output_count.
 * @return MOTECH_OK or the refusal of the registry.
 */
static int output_store(const OptRow *row, int index) {
    char text[OPT_VALUE_BYTES];
    int status;
    switch (row->kind) {
    case OPT_ROW_RESOLUTION:
        snprintf(text, sizeof text, "%ld", k_sizes[index].width);
        status = motech_cvar_set(s_bind.cvars, SYS_CVAR_WINDOW_WIDTH, text);
        if (status != MOTECH_OK)
            return status;
        snprintf(text, sizeof text, "%ld", k_sizes[index].height);
        return motech_cvar_set(s_bind.cvars, SYS_CVAR_WINDOW_HEIGHT, text);
    case OPT_ROW_SYNC:
        status = motech_cvar_set(s_bind.cvars, SYS_CVAR_VSYNC, k_syncs[index].vsync);
        return status != MOTECH_OK ? status : motech_cvar_set(s_bind.cvars, SYS_CVAR_VRR, k_syncs[index].vrr);
    case OPT_ROW_FRAME_LIMIT:
        status = motech_cvar_set(s_bind.cvars, SYS_CVAR_FPS_UNLOCK, "1"); /* a cap holds only with the unlock on */
        return status != MOTECH_OK ? status : motech_cvar_set(s_bind.cvars, SYS_CVAR_FPS_CAP, k_limit_caps[index]);
    default:
        snprintf(text, sizeof text, "%d", index);
        return motech_cvar_set(s_bind.cvars, SYS_CVAR_DISPLAY, text);
    }
}

/**
 * Finds the listed window size next to the one in force, which can lie between two entries.
 * @param delta Minus one for the next smaller, one for the next larger.
 * @return The entry, the other end of the list past its last one, or -1 when the size cannot be read.
 */
static int size_next(int delta) {
    long width, height;
    if (!cvar_whole(SYS_CVAR_WINDOW_WIDTH, &width) || !cvar_whole(SYS_CVAR_WINDOW_HEIGHT, &height))
        return -1;
    const int start = delta > 0 ? 0 : SIZE_COUNT - 1;
    for (int i = start; i >= 0 && i < SIZE_COUNT; i += delta) {
        const long apart = k_sizes[i].width != width ? k_sizes[i].width - width : k_sizes[i].height - height;
        if (apart * delta > 0)
            return i;
    }
    return start;
}

/**
 * Writes a monitor or device name in the letters the menu font draws: capitals, with a question mark for a character
 * outside ASCII and three dots for a name cut short.
 * @param out Destination text.
 * @param capacity Byte capacity of out, more than OUTPUT_SHOWN.
 * @param name The name.
 */
static void output_label(char *out, size_t capacity, const char *name) {
    size_t at = 0;
    for (; *name && at < OUTPUT_SHOWN && at + 1 < capacity; ++name) {
        const unsigned char c = (unsigned char)*name;
        if (((unsigned)c & 0xC0u) == 0x80u)
            continue; /* the rest of a character already written */
        char glyph = '?';
        if (c >= 'a' && c <= 'z')
            glyph = (char)(c - 'a' + 'A');
        else if (c >= ' ' && c < 127)
            glyph = (char)c;
        out[at++] = glyph;
    }
    out[at] = 0;
    if (*name && at > 3)
        memcpy(out + at - 3, "...", 3);
}

/**
 * Writes the value text of an output row.
 * @param row Output row.
 * @param set Text of its cvar.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a setting that cannot be read.
 */
static int output_value(const OptRow *row, const char *set, char *out, size_t capacity) {
    char name[OUTPUT_SHOWN + 1];
    const int index = output_index(row, set);
    long number, height;
    switch (row->kind) {
    case OPT_ROW_RESOLUTION:
        if (!windowed()) {
            if (s_outputs.display_w && s_outputs.display_h)
                snprintf(out, capacity, "AUTO %uX%u", s_outputs.display_w, s_outputs.display_h);
            else
                snprintf(out, capacity, "AUTO");
            return MOTECH_OK;
        }
        if (!parse_whole(set, &number) || !cvar_whole(SYS_CVAR_WINDOW_HEIGHT, &height))
            return MOTECH_ERR_INVALID;
        if (!number && !height) {
            snprintf(out, capacity, "AUTO");
            return MOTECH_OK;
        }
        snprintf(out, capacity, "%ldX%ld", number, height);
        return MOTECH_OK;
    case OPT_ROW_SYNC:
        if (index < 0)
            return MOTECH_ERR_INVALID; /* to follow a variable display without waiting for it is no setting */
        snprintf(out, capacity, "%s", k_syncs[index].label);
        return MOTECH_OK;
    case OPT_ROW_FRAME_LIMIT:
        if (index >= 0)
            snprintf(out, capacity, "%s", k_limits[index]);
        else
            snprintf(out, capacity, "%s FPS", set); /* a cap set outside the menu */
        return MOTECH_OK;
    default:
        if (!parse_whole(set, &number))
            return MOTECH_ERR_INVALID;
        if (!s_outputs.monitor_count) {
            snprintf(out, capacity, "NONE");
            return MOTECH_OK;
        }
        output_label(name, sizeof name, index < 0 ? "NOT CONNECTED" : s_outputs.monitor[index]);
        snprintf(out, capacity, "%ld: %s", number + 1, name);
        return MOTECH_OK;
    }
}

/**
 * Writes the value text of an audio row.
 * @param row Audio row.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @return MOTECH_OK, or the status of the table.
 */
static int audio_value(const OptRow *row, char *out, size_t capacity) {
    MoTechAudioOptions *table;
    const MoTechAudioOptionDesc *option = row_option(row, &table);
    if (!option) {
        snprintf(out, capacity, "NO AUDIO");
        return MOTECH_OK;
    }
    if (option->kind == MOTECH_AUDIO_OPTION_CHOICE) {
        const size_t index = option->choice.get(option->user);
        const char *words = nullptr;
        if (index < option->choice.count(option->user)) {
            words = option->choice.label(option->user, index);
        } else {
            const MoTechCvar *var = row_cvar(row); /* an absent device still shows the name it saved */
            words = var ? var->string : nullptr;
        }
        if (!words)
            return MOTECH_ERR_NOT_FOUND;
        output_label(out, capacity, words);
        return MOTECH_OK;
    }
    float value = 0.0f;
    const int status = motech_audio_options_value(table, row->cvar, &value);
    if (status != MOTECH_OK)
        return status;
    if (option->kind == MOTECH_AUDIO_OPTION_TOGGLE)
        snprintf(out, capacity, "%s", value != 0.0f ? "ON" : "OFF");
    else
        snprintf(out, capacity, "%d%%", (int)(value * 100.0f + 0.5f));
    return MOTECH_OK;
}

/**
 * Sets an audio row straight to a level of its control.
 * @param row Audio row.
 * @param level A level from 0 to 1.
 * @return MOTECH_OK, MOTECH_ERR_UNSUPPORTED while no audio is open, or the status of the table.
 */
static int audio_set_level(const OptRow *row, float level) {
    MoTechAudioOptions *table;
    const MoTechAudioOptionDesc *option = row_option(row, &table);
    if (!option)
        return MOTECH_ERR_UNSUPPORTED;
    float value;
    if (option->kind == MOTECH_AUDIO_OPTION_SLIDER) {
        const MoTechAudioSlider *slider = &option->slider;
        const float steps = level * (slider->max - slider->min) / slider->step;
        value = slider->min + (float)(int)(steps + 0.5f) * slider->step;
        value = value > slider->max ? slider->max : value;
    } else if (option->kind == MOTECH_AUDIO_OPTION_TOGGLE) {
        value = level >= 0.5f ? 1.0f : 0.0f;
    } else {
        const size_t count = option->choice.count(option->user);
        if (!count)
            return MOTECH_ERR_NOT_FOUND;
        value = (float)(int)(level * (float)(count - 1) + 0.5f);
    }
    return motech_audio_options_set(table, row->cvar, value);
}

int Options_RowValue(const OptRow *row, char *out, size_t capacity) {
    if (!row || !out || !capacity)
        return MOTECH_ERR_INVALID;
    out[0] = 0;
    if (row->kind == OPT_ROW_CREDIT) {
        if (!s_bound)
            return MOTECH_ERR_NOT_FOUND;
        /* The cartridge pads its headings with spaces to the middle. A label is centred, so the words alone are shown. */
        const char *line = s_bind.credits_line(s_credits_top + row->target);
        if (line)
            snprintf(out, capacity, "%s", line + strspn(line, " "));
        return MOTECH_OK;
    }
    if (row->kind == OPT_ROW_CHEAT) {
        if (!s_bound)
            return MOTECH_ERR_NOT_FOUND;
        snprintf(out, capacity, "%s", s_bind.cheat_is_on(row->target) ? "ON" : "OFF");
        return MOTECH_OK;
    }
    if (!row->cvar)
        return MOTECH_OK;
    if (is_audio(row))
        return audio_value(row, out, capacity);
    const MoTechCvar *var = row_cvar(row);
    if (!var)
        return MOTECH_ERR_NOT_FOUND;
    if (is_output(row))
        return output_value(row, var->string, out, capacity);
    if (row->kind == OPT_ROW_RANGE) {
        long number;
        if (!parse_whole(var->string, &number))
            return MOTECH_ERR_INVALID;
        snprintf(out, capacity, row->percent ? "%ld%%" : "%ld", number);
    } else if (!var->string[0]) {
        /* A choice the player never made reads as unset, the first turn picks the first label. */
        snprintf(out, capacity, "UNSET");
    } else {
        int index = choice_index(row, var->string);
        if (index < 0)
            return MOTECH_ERR_INVALID;
        snprintf(out, capacity, "%s", row->labels[index]);
    }
    return MOTECH_OK;
}

/**
 * Counts the labels of a choice row.
 * @param row Toggle or choice row.
 * @return The count.
 */
static int choice_count(const OptRow *row) {
    int count = 0;
    while (row->labels[count])
        ++count;
    return count;
}

float Options_RowLevel(const OptRow *row) {
    if (row->kind == OPT_ROW_AUDIO_LEVEL) {
        MoTechAudioOptions *table;
        const MoTechAudioOptionDesc *option = row_option(row, &table);
        float value = 0.0f;
        if (!option || motech_audio_options_value(table, row->cvar, &value) != MOTECH_OK)
            return 0.0f;
        return (value - option->slider.min) / (option->slider.max - option->slider.min);
    }
    const MoTechCvar *var = row_cvar(row);
    if (!var)
        return 0.0f;
    if (row->bar) {
        const int index = choice_index(row, var->string), last = choice_count(row) - 1;
        return index > 0 && last > 0 ? (float)index / (float)last : 0.0f;
    }
    long number;
    if (row->kind != OPT_ROW_RANGE || row->max <= row->min || !parse_whole(var->string, &number))
        return 0.0f;
    return (float)(number - row->min) / (float)(row->max - row->min);
}

/**
 * Stores a cvar through the registry.
 * @param row Row table entry.
 * @param text New cvar text.
 * @return MOTECH_OK or the refusal status.
 */
static int row_store(const OptRow *row, const char *text) {
    return motech_cvar_set(s_bind.cvars, row->cvar, text);
}

/**
 * Writes every setting of a preset. None is written unless all of them are registered.
 * @param preset Settings, ended by a nullptr cvar.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a missing cvar or the refusal of the registry.
 */
static int preset_apply(const OptPresetValue *preset) {
    for (const OptPresetValue *at = preset; at->cvar; ++at)
        if (!motech_cvar_find(s_bind.cvars, at->cvar))
            return MOTECH_ERR_NOT_FOUND;
    for (const OptPresetValue *at = preset; at->cvar; ++at) {
        const int status = motech_cvar_set(s_bind.cvars, at->cvar, at->value);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

int Options_RowAdjust(const OptRow *row, int delta) {
    char text[OPT_VALUE_BYTES];
    if (!row || !s_bound)
        return MOTECH_ERR_INVALID;
    if (delta != -1 && delta != 1)
        return MOTECH_ERR_INVALID;
    if (row->kind == OPT_ROW_CHEAT) {
        s_bind.cheat_set(row->target, s_bind.cheat_is_on(row->target) ? 0 : 1);
        return MOTECH_OK;
    }
    if (row->preset)
        return preset_apply(row->preset);
    if (is_audio(row)) {
        MoTechAudioOptions *table;
        if (!row_option(row, &table))
            return MOTECH_ERR_UNSUPPORTED;
        return motech_audio_options_nudge(table, row->cvar, delta);
    }
    const MoTechCvar *var = row_cvar(row);
    if (!var)
        return MOTECH_ERR_NOT_FOUND;
    if (is_output(row)) {
        outputs_read();
        if (row_disabled(row))
            return MOTECH_ERR_UNSUPPORTED;
        const int entries = output_count(row);
        const int at = output_index(row, var->string);
        /* A setting that is no entry, such as a device unplugged since, turns to the first one. */
        int next;
        if (row->kind == OPT_ROW_RESOLUTION)
            next = size_next(delta);
        else
            next = at < 0 ? 0 : (at + delta + entries) % entries;
        return next < 0 ? MOTECH_ERR_INVALID : output_store(row, next);
    }
    if (row->kind == OPT_ROW_RANGE) {
        long number;
        if (!parse_whole(var->string, &number))
            return MOTECH_ERR_INVALID;
        number += (long)delta * row->step;
        if (number < row->min)
            number = row->min;
        else if (number > row->max)
            number = row->max;
        snprintf(text, sizeof text, "%ld", number);
        return row_store(row, text);
    }
    if (row->kind != OPT_ROW_TOGGLE && row->kind != OPT_ROW_CHOICE)
        return MOTECH_ERR_INVALID;
    const int count = choice_count(row);
    if (!count)
        return MOTECH_ERR_INVALID;
    int index = choice_index(row, var->string);
    /* A choice cvar that holds no choice yet starts at its first label. */
    if (index < 0)
        index = 0;
    else if (row->bar) {
        index += delta;
        if (index < 0)
            index = 0;
        else if (index >= count)
            index = count - 1;
    } else
        index = (index + delta + count) % count;
    if (row->values)
        return row_store(row, row->values[index]);
    snprintf(text, sizeof text, "%d", index);
    return row_store(row, text);
}

int Options_RowIndex(const OptRow *row) {
    if (!row || (row->kind != OPT_ROW_TOGGLE && row->kind != OPT_ROW_CHOICE))
        return -1;
    const MoTechCvar *var = row_cvar(row);
    return var ? choice_index(row, var->string) : -1;
}

int Options_RowSetLevel(const OptRow *row, float level) {
    char text[OPT_VALUE_BYTES];
    if (!row || !s_bound || !(level >= 0.0f && level <= 1.0f))
        return MOTECH_ERR_INVALID;
    if (row->kind == OPT_ROW_CHEAT) {
        s_bind.cheat_set(row->target, level >= 0.5f ? 1 : 0);
        return MOTECH_OK;
    }
    if (is_audio(row))
        return audio_set_level(row, level);
    if (row->preset || (row->kind != OPT_ROW_RANGE && row->kind != OPT_ROW_TOGGLE && row->kind != OPT_ROW_CHOICE &&
                        !is_output(row)))
        return MOTECH_ERR_INVALID;
    if (!row_cvar(row))
        return MOTECH_ERR_NOT_FOUND;
    if (is_output(row)) {
        outputs_read();
        if (row_disabled(row))
            return MOTECH_ERR_UNSUPPORTED;
        return output_store(row, (int)(level * (float)(output_count(row) - 1) + 0.5f));
    }
    if (row->kind == OPT_ROW_RANGE) {
        if (row->step <= 0 || row->max <= row->min)
            return MOTECH_ERR_INVALID;
        long number = row->min + (long)(level * (float)(row->max - row->min) / (float)row->step + 0.5f) * row->step;
        number = number > row->max ? row->max : number;
        snprintf(text, sizeof text, "%ld", number);
        return row_store(row, text);
    }
    const int count = choice_count(row);
    if (!count)
        return MOTECH_ERR_INVALID;
    const int index = (int)(level * (float)(count - 1) + 0.5f);
    if (row->values)
        return row_store(row, row->values[index]);
    snprintf(text, sizeof text, "%d", index);
    return row_store(row, text);
}

int Options_Save(void) {
    if (!s_bound)
        return MOTECH_ERR_INVALID;
    return motech_config_save(s_bind.config, SYS_CONFIG_FILE);
}

void Options_CreditsReset(void) { s_credits_top = s_credits_ticks = 0; }

void Options_CreditsTick(void) {
    if (!s_bound || ++s_credits_ticks < OPT_CREDITS_TICKS)
        return;
    s_credits_ticks = 0;
    if (s_bind.credits_line(s_credits_top + OPT_CREDITS_SHOWN))
        ++s_credits_top;
}

const char *Options_RowCaption(const OptRow *row) {
    if (!row || (row->caption.rom_id && row->caption.text))
        return nullptr; /* a caption names one source */
    return row->caption.rom_id ? RomText(row->caption.rom_id) : row->caption.text;
}

const MwuiNode *Options_PageBuild(const OptPage *page, int *focus_id) {
    if (!page || page->count > OPT_MAX_ROWS)
        return nullptr;
    const ptrdiff_t slot = page - k_pages;
    if (slot < 0 || slot >= Options_PageCount())
        return nullptr;
    OptBuilt *built = &s_built[slot];
    const int active_tab = page->tab_count > 0 ? s_tab[slot] % page->tab_count : 0;
    const int kept = focus_id ? *focus_id : 0;
    int written = 0;
    int first = 0;
    int last = 0;
    bool keep = kept == OPT_TAB_ID && page->tab_count > 0;
    built->page = page;
    for (int i = 0; i < page->count; ++i)
        if (is_output(&page->rows[i])) {
            outputs_read();
            break;
        }
    if (page->tab_count > 0) {
        built->kids[written++] = (MwuiNode){.kind = MWUI_TABS, .id = OPT_TAB_ID, .text_key = page->tabs[active_tab]};
    }
    for (int i = 0; i < page->count; ++i) {
        const OptRow *row = &page->rows[i];
        if (page->tab_count > 0 && row->section >= 0 && row->section != active_tab)
            continue;
        if (i == page->count - 1 && page->back_gap > 0.0f)
            built->kids[written++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = page->back_gap};
        MwuiNode *node = &built->kids[written++];
        snprintf(built->vkey[i], sizeof built->vkey[i], "v%d", i);
        /* A credits line is a label of the text the roll gives it, any other row has words of its own. */
        const char *words = row->kind == OPT_ROW_CREDIT ? built->vkey[i] : Options_RowCaption(row);
        if (!words)
            return nullptr;
        *node = (MwuiNode){.id = i + 1, .text_key = words, .min_h = page->row_h, .letters = page->letters,
                           .disabled = row_disabled(row)};
        switch (row->kind) {
        case OPT_ROW_LABEL:
        case OPT_ROW_CREDIT:
            node->kind = MWUI_LABEL;
            node->id = 0;
            break;
        case OPT_ROW_RANGE:
        case OPT_ROW_AUDIO_LEVEL:
            node->kind = MWUI_SLIDER;
            node->value_key = built->vkey[i];
            break;
        case OPT_ROW_TOGGLE:
        case OPT_ROW_CHOICE:
        case OPT_ROW_CHEAT:
        case OPT_ROW_RESOLUTION:
        case OPT_ROW_FRAME_LIMIT:
        case OPT_ROW_SYNC:
        case OPT_ROW_MONITOR:
        case OPT_ROW_AUDIO:
            if (row->preset)
                node->kind = MWUI_BUTTON;
            else
                node->kind = row->bar ? MWUI_SLIDER : MWUI_CHOICE;
            node->value_key = row->preset ? nullptr : built->vkey[i];
            break;
        default:
            node->kind = MWUI_BUTTON;
            break;
        }
        if (!node->id || node->disabled)
            continue;
        first = first ? first : node->id;
        last = node->id;
        keep = keep || node->id == kept;
    }
    built->root = (MwuiNode){.kind = MWUI_PANEL, .min_w = page->min_w, .children = built->kids, .child_count = written};
    if (focus_id) {
        if (keep)
            *focus_id = kept;
        else if (page->start_on_back)
            *focus_id = last;
        else if (first)
            *focus_id = first;
        else
            *focus_id = page->tab_count > 0 ? OPT_TAB_ID : 0;
    }
    return &built->root;
}
