/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The options page tables (the native hierarchy and tabs) and the builder and adjuster that serve them.
 */
#include "ui/screens/options_rows.h"

#include <math.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio/s_mixer.h"
#include "motech/audio.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"
#include "sys/sys_cvars.h"
#include "ui/mwui_theme.h"
#include "ui/screens/headcount.h"
#include "ui/screens/rom_text.h"

/* Shared choice labels. */
static const char *const k_onoff[] = {"OFF", "ON", nullptr};
static const char *const k_blood_color[] = {"RED", "GREEN", "NONE", nullptr};
static const char *const k_blood[] = {"OFF", "ORIGINAL", "HIGH", nullptr};
static const char *const k_bodies[] = {"ORIGINAL", "10 SECONDS", "30 SECONDS", "1 MINUTE", "5 MINUTES", "10 MINUTES",
                                       "ALWAYS", nullptr};
static const char *const k_bodies_values[] = {"0", "10", "30", "60", "300", "600", "-1", nullptr};
/* In the order of the values of g_meleeBattleCries. */
static const char *const k_battle_cries[] = {"IMPACT ONLY", "ORIGINAL", "OFF", nullptr};
static const char *const k_gibs[] = {"OFF", "ORIGINAL", "HIGH", "EXTREME", nullptr};
/* A horizontal split puts one view over the other, a vertical one puts them side by side. */
static const char *const k_two_player[] = {"HORIZONTAL", "VERTICAL", nullptr};
static const char *const k_orientation[] = {"AUTO ROTATE", "SYSTEM", "LANDSCAPE", "0", "90", "180", "270", nullptr};
static const char *const k_orientation_values[] = {"auto", "system", "landscape", "0", "90", "180", "270", nullptr};
static const char *const k_two_player_values[] = {"1", "0", nullptr};
static const char *const k_three_player[] = {"LEFT", "CENTER", "RIGHT", nullptr};
/* The most warriors of a match on offer. Each label is its cvar text, so a number set in the console shows as it is. */
static const char *const k_max_players[] = {"4", "8", "16", nullptr};
static const char *const k_window[] = {"WINDOWED", "BORDERLESS", "FULLSCREEN", nullptr};
static const char *const k_aspect[] = {"NATIVE", "4:3 (N64)", "16:9", "16:10", "21:9", nullptr};
static const char *const k_filter[] = {"N64 3-POINT", "BILINEAR", "NEAREST", nullptr};
/* In the order of Sys_OledCare. */
static const char *const k_oled_care[] = {"OFF", "GENTLE", "STRONG", nullptr};
static const char *const k_samples[] = {"2X", "4X", "8X", nullptr};
static const char *const k_samples_values[] = {"2", "4", "8", nullptr};
static const char *const k_lines[] = {"NATIVE", "240P (N64)", "480P", "720P", "1080P", nullptr};
static const char *const k_lines_values[] = {"0", "240", "480", "720", "1080", nullptr};
static const char *const k_renderer[] = {"SYSTEM DEFAULT", "VULKAN DEFAULT", "OPENGL", "SOFTWARE", nullptr};
static const char *const k_renderer_values[] = {"auto", "vulkan", "opengl", "software", nullptr};
static const char *const k_lighting[] = {"OFF (N64)", "ON", nullptr};
static const char *const k_fog[] = {"OFF", "ORIGINAL", "ENHANCED", nullptr};
static const char *const k_particles[] = {"ORIGINAL", "ENHANCED", nullptr};
static const char *const k_texture_motion[] = {"ORIGINAL", "SMOOTH", nullptr};
static const char *const k_shadow[] = {"OFF", "LOW", "MEDIUM", "HIGH", nullptr};
static const char *const k_weapons[] = {"HIGH", "ORIGINAL", "LOW", nullptr};
static const char *const k_latency[] = {"LOW", "BALANCED", "SAFE", nullptr};
static const char *const k_latency_values[] = {"low", "balanced", "safe", nullptr};
/* In the order of UiCursorStyle. */
static const char *const k_cursor[] = {"VARIANT 1", "VARIANT 2", "OFF", nullptr};
/* Tab names of the Video (20002) and Game (20005) pages: port words, the cartridge has no tab strings. */
static const char *const k_video_tabs[] = {"DISPLAY", "GRAPHICS", "DETAIL", "HUD"};
static const char *const k_game_tabs[] = {"GENERAL", "MULTIPLAYER", "N64 OPTIONS"};
/* The first tab of the Cheats page. A tab for each mod follows it. */
#define BASE_TAB "TUROK RAGE WARS"
/* What goes with it for every seat: no field of view of its own. */
static const OptPresetValue k_seat_preset[] = {{"r_fov", "0"}, {nullptr, nullptr}};
/* The settings of the original console over every options page. The audio rows and the pointer have no original of their own
 * and go back to their defaults. The binds and the input tuning are reset through the binding's own hook. */
static const OptPresetValue k_n64_preset[] = {
    {SYS_CVAR_FULLSCREEN, "1"},
    {SYS_CVAR_WINDOW_WIDTH, "0"},
    {SYS_CVAR_WINDOW_HEIGHT, "0"},
    {"r_renderLines", "240"},
    {SYS_CVAR_ASPECT_RATIO, "1"},
    {"r_fov", "75"},
    {SYS_CVAR_FPS_UNLOCK, "1"},
    {SYS_CVAR_FPS_CAP, "30"},
    {SYS_CVAR_VSYNC, "1"},
    {SYS_CVAR_VRR, "0"},
    {SYS_CVAR_DISPLAY, "0"},
    {SYS_CVAR_ORIENTATION, SYS_ORIENTATION_DEFAULT},
    {SYS_CVAR_RENDERER, "auto"},
    {"r_brightness", "50"},
    {"r_levelDynamicLighting", "0"},
    {"r_weaponDynamicLighting", "0"},
    {"r_propDynamicLighting", "0"},
    {"r_bumpMaps", "0"},
    {"r_shadowQuality", "0"},
    {"r_fog", "1"},
    {"r_particles", "0"},
    {"r_texAnimInterp", "0"},
    {"g_weaponModels", "1"},
    {"r_aaMethod", "0"},
    {"r_msaa", "0"},
    {"r_textureFilter", "0"},
    {"r_oledCare", "0"},
    {"r_crt", "0"},
    {"r_renderScaleSmooth", "1"},
    {SYS_CVAR_SMP, "0"},
    {"r_showFps", "0"},
    {"r_hudCorners", "1"},
    {"ui_cursorStyle", "0"},
    {MOTECH_CVAR_S_VOLUME, S_MIXER_DEFAULT_VOLUME},
    {MOTECH_CVAR_S_SFXVOLUME, S_MIXER_DEFAULT_SFX_VOLUME},
    {MOTECH_CVAR_S_MUSICVOLUME, S_MIXER_DEFAULT_MUSIC_VOLUME},
    {MOTECH_CVAR_S_VOICEVOLUME, S_MIXER_DEFAULT_VOICE_VOLUME},
    {MOTECH_CVAR_S_DEVICE, "auto"},
    {MOTECH_CVAR_S_SPEAKERS, "auto"},
    {MOTECH_CVAR_S_SPATIAL, "1"},
    {MOTECH_CVAR_S_MUTEUNFOCUSED, "1"},
    {MOTECH_CVAR_S_LATENCY, "balanced"},
    {"g_bloodColor", "0"},
    {"g_blood", "1"},
    {"g_twoPlayerLayout", "0"},
    {"g_threePlayerLayout", "1"},
    {"g_allyBotSplit", "0"},
    {HEADCOUNT_MOST_CVAR, "4"},
    {"g_ragdoll", "0"},
    {"g_gibs", "1"},
    {"g_corpsefade", "0"},
    {"g_skipIntro", "0"},
    {"g_fragTagBug", "1"},
    {"g_meleeBattleCries", "1"},
    {"g_flyoverRun", "1"},
    {"g_botRapidSwap", "1"},
    {"g_censoredModels", "0"},
    {nullptr, nullptr},
};
/* The pictures a second the cartridge drew at most. The frame limit choices always hold it. */
enum { CONSOLE_HZ = 30 };
/* The VERTICAL SYNC entries: how a picture waits for the display. Each writes both cvars, so no pair the display refuses is
 * ever set. */
static const struct {
    const char *label, *vsync, *vrr;
} k_syncs[] = {{"OFF", "0", "0"}, {"ON (VSYNC)", "1", "0"}, {"ADAPTIVE (VRR)", "1", "1"}};
enum { SYNC_COUNT = sizeof k_syncs / sizeof k_syncs[0] };
/* The ANTIALIASING entries. The last two draw the samples of the AA SAMPLES row. */
static const struct {
    const char *label, *method;
} k_antialias[] = {{"OFF", "0"}, {"FXAA", "fxaa"}, {"MSAA", "msaa"}, {"SUPERSAMPLE", "ssaa"}};
enum { ANTIALIAS_COUNT = sizeof k_antialias / sizeof k_antialias[0], ANTIALIAS_OFF = 0, ANTIALIAS_SAMPLED = 2 };
/* The samples a sampled method starts with. */
#define FIRST_SAMPLES "4"
/* The steps of a volume slider from silent to full, the ones the audio options table takes. */
enum { VOLUME_STEPS = 20 };
/** Most characters of a monitor, audio device or mod name a page shows. A longer name ends in three dots. */
enum { OUTPUT_SHOWN = 20 };

/* The text argument of a row macro is either a string literal, a port word the cartridge has no string for, or ROM(id) for
 * a cartridge string of rom_text.h. The ON and OFF choice labels stay literal: the cartridge numbers OFF (126) but has no
 * ON string, and the two read as one pair. */
#define ROM(id) .rom_id = (id)

/* A literal caption sets .text positionally and leaves rom_id zero on purpose. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-field-initializers"

#define LEVEL(text, id) {.kind = OPT_ROW_AUDIO_LEVEL, .caption = {text}, .cvar = (id), .section = -1}
/* The audio rows show the options of MoTech's table, so their values and refusals are the table's own. With no audio open a
 * row with labels turns its saved setting, and a row with none names hardware and is greyed. */
#define AUDIO(text, id, list, texts) \
    {.kind = OPT_ROW_AUDIO, .caption = {text}, .cvar = (id), .labels = (list), .values = (texts), .section = -1}
#define SEC_TOGGLE(sec, text, name) \
    {.kind = OPT_ROW_TOGGLE, .caption = {text}, .cvar = (name), .labels = k_onoff, .section = (sec)}
#define SEC_RANGE(sec, text, name, lo, hi, by, pct) \
    {.kind = OPT_ROW_RANGE, .caption = {text}, .cvar = (name), .min = (lo), .max = (hi), .step = (by), \
     .section = (sec), .percent = (pct)}
#define SEC_CHOICE(sec, text, name, list) \
    {.kind = OPT_ROW_CHOICE, .caption = {text}, .cvar = (name), .labels = (list), .section = (sec)}
#define SEC_CHOICE_TEXT(sec, text, name, list, texts) \
    {.kind = OPT_ROW_CHOICE, .caption = {text}, .cvar = (name), .labels = (list), .values = (texts), .section = (sec)}
/* A row that reads OFF and is greyed while the setting it hangs on is off. */
#define SEC_NEEDS(sec, what, text, name, list, texts) \
    {.kind = OPT_ROW_CHOICE, .caption = {text}, .cvar = (name), .labels = (list), .values = (texts), .section = (sec), \
     .needs = (what)}
#define PRESET(text, list, seats) \
    {.kind = OPT_ROW_PRESET, .caption = {text}, .preset = (list), .seat_preset = (seats), .section = -1}
#define HEADING(text) {.kind = OPT_ROW_LABEL, .caption = {text}, .section = -1}
#define SEC_CHEAT(sec, text, index) \
    {.kind = OPT_ROW_CHEAT, .caption = {text}, .target = (index), .labels = k_onoff, .section = (sec)}
/* Unlock All of a list of the mod whose tab shows. A mod without that switch has no such row. */
#define MOD_UNLOCK(text, list) \
    {.kind = OPT_ROW_MOD_UNLOCK, .caption = {text}, .target = (list), .labels = k_onoff, .section = -1}
#define LINK(text, owner) {.kind = OPT_ROW_LINK, .caption = {text}, .target = (owner), .section = -1}
#define SEC_LINK(sec, text, owner) {.kind = OPT_ROW_LINK, .caption = {text}, .target = (owner), .section = (sec)}
/* A link of one tab in the group at the foot of its page, right above GO BACK. */
#define FOOT_LINK(sec, text, owner) \
    {.kind = OPT_ROW_LINK, .caption = {text}, .target = (owner), .section = (sec), .foot = true}
#define SEC_OUTPUT(sec, what, text, name) {.kind = (what), .caption = {text}, .cvar = (name), .section = (sec)}
#define CREDIT(line) {.kind = OPT_ROW_CREDIT, .target = (line), .section = -1}
#define BACK {.kind = OPT_ROW_BACK, .caption = {ROM(ROM_TEXT_GO_BACK)}, .section = -1, .foot = true}

/* Rows with a literal caption are port words: the cartridge has no string for them. Options (20001) and the pages under it are
 * the port's own native pages, and the main menu and the pause bay open the same ones. */
static const OptRow k_options_rows[] = {
    LINK("VIDEO OPTIONS", 20002),
    LINK("AUDIO OPTIONS", 20028),
    LINK("CONTROL OPTIONS", 5),
    LINK("GAME OPTIONS", 20005),
    LINK("CONTENT OPTIONS", 20035),
    LINK(ROM(ROM_TEXT_CHEATS), 20032),
    BACK,
};
static const OptRow k_video_rows[] = {
    /* Tab 0: DISPLAY */
    SEC_CHOICE(0, "DISPLAY MODE", SYS_CVAR_FULLSCREEN, k_window),
    SEC_OUTPUT(0, OPT_ROW_RESOLUTION, ROM(ROM_TEXT_RESOLUTION), SYS_CVAR_WINDOW_WIDTH),
    SEC_CHOICE_TEXT(0, "INTERNAL RESOLUTION", "r_renderLines", k_lines, k_lines_values),
    SEC_CHOICE(0, "ASPECT RATIO", SYS_CVAR_ASPECT_RATIO, k_aspect),
    SEC_RANGE(0, "FIELD OF VIEW", "r_fov", SYS_FOV_MIN, SYS_FOV_MAX, 1, false),
    SEC_OUTPUT(0, OPT_ROW_FRAME_LIMIT, "FRAME LIMIT", SYS_CVAR_FPS_CAP),
    SEC_OUTPUT(0, OPT_ROW_SYNC, "VERTICAL SYNC", SYS_CVAR_VSYNC),
    SEC_OUTPUT(0, OPT_ROW_MONITOR, "DISPLAY", SYS_CVAR_DISPLAY),
    SEC_CHOICE_TEXT(0, "GRAPHICS API", SYS_CVAR_RENDERER, k_renderer, k_renderer_values),
    /* Tab 1: GRAPHICS */
    SEC_RANGE(1, ROM(ROM_TEXT_BRIGHTNESS), "r_brightness", 0, 100, 5, true),
    SEC_CHOICE(1, "DYNAMIC LIGHTING", "r_levelDynamicLighting", k_lighting),
    SEC_NEEDS(1, OPT_NEEDS_LIGHTING, "WEAPON LIGHTS", "r_weaponDynamicLighting", k_onoff, nullptr),
    SEC_NEEDS(1, OPT_NEEDS_LIGHTING, "PROP LIGHTS", "r_propDynamicLighting", k_onoff, nullptr),
    SEC_TOGGLE(1, "BUMP MAPPING", "r_bumpMaps"),
    SEC_NEEDS(1, OPT_NEEDS_LIGHTING, "SHADOW DETAIL", "r_shadowQuality", k_shadow, nullptr),
    SEC_CHOICE(1, "FOG", "r_fog", k_fog),
    SEC_CHOICE(1, "PARTICLES", "r_particles", k_particles),
    /* The DISPLAY tab holds as many rows as the glass of the console takes. */
    SEC_CHOICE_TEXT(1, "SCREEN ORIENTATION", SYS_CVAR_ORIENTATION, k_orientation, k_orientation_values),
    /* Tab 2: DETAIL */
    SEC_CHOICE(2, "MODEL DETAIL", "g_weaponModels", k_weapons),
    SEC_OUTPUT(2, OPT_ROW_ANTIALIAS, "ANTIALIASING", "r_aaMethod"),
    SEC_NEEDS(2, OPT_NEEDS_SAMPLES, "AA SAMPLES", "r_msaa", k_samples, k_samples_values),
    SEC_CHOICE(2, "TEXTURE FILTERING", "r_textureFilter", k_filter),
    SEC_CHOICE(2, "TEXTURE ANIMATION", "r_texAnimInterp", k_texture_motion),
    SEC_TOGGLE(2, "N64 SCREEN BLUR", "r_renderScaleSmooth"),
    SEC_TOGGLE(2, "CRT SCANLINES", "r_crt"),
    SEC_CHOICE(2, "OLED CARE", "r_oledCare", k_oled_care),
    SEC_TOGGLE(2, "THREADED RENDERING", SYS_CVAR_SMP),
    /* Tab 3: HUD */
    SEC_TOGGLE(3, "SHOW FPS", "r_showFps"),
    SEC_TOGGLE(3, "HUD STYLE", "r_hudCorners"),
    SEC_CHOICE(3, "CURSOR STYLE", "ui_cursorStyle", k_cursor),
    BACK,
};
static const OptRow k_game_rows[] = {
    /* Tab 0: GENERAL */
    SEC_CHOICE(0, ROM(ROM_TEXT_BLOOD_COLOR), "g_bloodColor", k_blood_color),
    SEC_CHOICE(0, "BLOOD", "g_blood", k_blood),
    SEC_TOGGLE(0, "RAGDOLLS", "g_ragdoll"),
    SEC_CHOICE(0, "GIBS", "g_gibs", k_gibs),
    SEC_CHOICE_TEXT(0, "CORPSE DURATION", "g_corpsefade", k_bodies, k_bodies_values),
    SEC_TOGGLE(0, "SKIP INTRO", "g_skipIntro"),
    /* Tab 1: MULTIPLAYER */
    SEC_CHOICE_TEXT(1, "2P SPLIT SCREEN", "g_twoPlayerLayout", k_two_player, k_two_player_values),
    SEC_CHOICE(1, "3P SPLIT POSITION", "g_threePlayerLayout", k_three_player),
    SEC_TOGGLE(1, "ALLY BOT SPLIT SCREEN", "g_allyBotSplit"),
    SEC_CHOICE_TEXT(1, "MAX PLAYERS", HEADCOUNT_MOST_CVAR, k_max_players, k_max_players),
    /* Tab 2: N64 OPTIONS */
    SEC_TOGGLE(2, "ORIGINAL FRAG TAG BUG", "g_fragTagBug"),
    SEC_CHOICE(2, "MELEE BATTLE CRIES", "g_meleeBattleCries", k_battle_cries),
    SEC_TOGGLE(2, "FLYOVER RUN IN PLACE BUG", "g_flyoverRun"),
    SEC_TOGGLE(2, "CLASSIC BOT WEAPON SWAP", "g_botRapidSwap"),
    SEC_TOGGLE(2, "CENSORED MODELS", "g_censoredModels"),
    FOOT_LINK(2, "RESET TO N64 EXPERIENCE", OPT_PAGE_N64_RESET),
    BACK,
};
static const OptRow k_n64_reset_rows[] = {
    HEADING("ARE YOU SURE?"),
    PRESET("YES, RESET TO N64", k_n64_preset, k_seat_preset),
    {.kind = OPT_ROW_BACK, .caption = {"CANCEL"}, .section = -1},
};
static const OptRow k_audio_rows[] = {
    LEVEL("MASTER VOLUME", MOTECH_CVAR_S_VOLUME),
    LEVEL("SOUND EFFECTS", MOTECH_CVAR_S_SFXVOLUME),
    LEVEL("MUSIC VOLUME", MOTECH_CVAR_S_MUSICVOLUME),
    LEVEL("VOICE VOLUME", MOTECH_CVAR_S_VOICEVOLUME),
    AUDIO("OUTPUT DEVICE", MOTECH_CVAR_S_DEVICE, nullptr, nullptr),
    AUDIO("SPEAKER CONFIG", MOTECH_CVAR_S_SPEAKERS, nullptr, nullptr),
    AUDIO("SPATIAL AUDIO", MOTECH_CVAR_S_SPATIAL, k_onoff, nullptr),
    AUDIO("MUTE WHEN UNFOCUSED", MOTECH_CVAR_S_MUTEUNFOCUSED, k_onoff, nullptr),
    AUDIO("AUDIO LATENCY", MOTECH_CVAR_S_LATENCY, k_latency, k_latency_values),
    BACK,
};
static const OptRow k_cheats_rows[] = {
    /* The game, in the order of the settings bits in MENU_CHEATS.c */
    SEC_CHEAT(0, ROM(ROM_TEXT_ALL_CHARACTERS), 0),
    SEC_CHEAT(0, ROM(ROM_TEXT_ALL_WEAPONS), 1),
    SEC_CHEAT(0, ROM(ROM_TEXT_UNLIMITED_AMMO), 2),
    SEC_CHEAT(0, ROM(ROM_TEXT_EXTRA_MODES), 3),
    SEC_TOGGLE(0, "UNLOCK ALL CHEATS", "g_enableAllCheats"),
    SEC_TOGGLE(0, "UNLOCK ALL CHARACTERS", "g_unlockAllCharacters"),
    SEC_TOGGLE(0, "UNLOCK ALL WEAPONS", "g_unlockAllWeapons"),
    SEC_TOGGLE(0, "UNLOCK ALL TRIALS", "g_unlockAllTrials"),
    /* The mod whose tab shows */
    MOD_UNLOCK("UNLOCK ALL CHARACTERS", PACK_LIST_CHARACTERS),
    MOD_UNLOCK("UNLOCK ALL WEAPONS", PACK_LIST_WEAPONS),
    SEC_LINK(0, "CREDITS", OPT_PAGE_CREDITS),
    BACK,
};
static const OptRow k_credits_rows[] = {
    CREDIT(0), CREDIT(1), CREDIT(2), CREDIT(3), CREDIT(4), CREDIT(5), CREDIT(6), CREDIT(7), CREDIT(8), CREDIT(9),
    BACK,
};
static_assert(sizeof k_credits_rows / sizeof k_credits_rows[0] == OPT_CREDITS_SHOWN + 1, "a row for each line shown");

/* The number of entries of a table. */
#define ENTRIES(table) ((int)(sizeof(table) / sizeof((table)[0])))
/* The first page of the options: a pane 1060 by 736 pixels large at 1080 lines, with larger words. */
#define ROOT_PAGE(id, label, table)                                                                      \
    {.owner = (id), .name = (label), .min_w = 235.6f, .rows = (table), .count = ENTRIES(table), .row_h = 17.6f, \
     .letters = 1.15f}
/* What every page under the first one shares: its rows and the one width of the sub pages. */
#define SUB_ROWS(id, label, table) \
    .owner = (id), .name = (label), .min_w = MWUI_SUBPAGE_W, .rows = (table), .count = ENTRIES(table)

static const OptPage k_pages[] = {
    ROOT_PAGE(20001, "Options", k_options_rows),
    {SUB_ROWS(20002, "Video options", k_video_rows), .tabs = k_video_tabs, .tab_count = ENTRIES(k_video_tabs)},
    {SUB_ROWS(20005, "Game options", k_game_rows), .tabs = k_game_tabs, .tab_count = ENTRIES(k_game_tabs)},
    {SUB_ROWS(20028, "Audio options", k_audio_rows)},
    /* A tab for the game and one for each mod. The cursor opens on GO BACK. */
    {SUB_ROWS(20032, "Cheats", k_cheats_rows), .by_mod = true, .start_on_back = true},
    {SUB_ROWS(OPT_PAGE_CREDITS, "Credits", k_credits_rows), .start_on_back = true},
    /* A question whose cursor opens on its last answer. It has no group at its foot. */
    {SUB_ROWS(OPT_PAGE_N64_RESET, "N64 reset confirmation", k_n64_reset_rows), .start_on_back = true},
};

#pragma clang diagnostic pop

/** The live node storage of one page. */
typedef struct OptBuilt {
    const OptPage *page;
    MwuiNode root;
    MwuiNode kids[OPT_MAX_ROWS + 3]; /* and the tab strip, the room under it and the room above the foot */
    char vkey[OPT_MAX_ROWS][8];
} OptBuilt;

static OptBinding s_bind;
static bool s_bound;
static OptBuilt s_built[sizeof k_pages / sizeof k_pages[0]];
static int s_tab[sizeof k_pages / sizeof k_pages[0]];
/* The name of the last mod tab asked for. */
static char s_mod_tab[OUTPUT_SHOWN + 1];
/* The monitors and playback devices of the machine, read again at every build and turn that shows them. */
static OptOutputs s_outputs;
/* The choices of RESOLUTION (first the automatic size, 0 by 0) and of FRAME LIMIT on the display of s_outputs. */
static MoTechDisplaySize s_sizes[OPT_MODE_MAX + 1];
static MoTechFrameLimit s_limits[OPT_MODE_MAX + MOTECH_DISPLAY_MODE_LIMITS_EXTRA];
static int s_size_count, s_limit_count;
/* The credits roll: the line at the top and the ticks it has stood there. */
static int s_credits_top;
static double s_credits_seconds; /* since the roll moved on to its top line */

int Options_Bind(const OptBinding *binding) {
    if (!binding || !binding->cvars || !binding->config)
        return MOTECH_ERR_INVALID;
    const bool cheats = binding->cheat_is_on && binding->cheat_set && binding->cheat_is_locked;
    const bool machine = binding->outputs && binding->audio && binding->controls_reset;
    const bool mods_read = binding->mods.count && binding->mods.title && binding->mods.state;
    if (!cheats || !machine || !binding->credits_line)
        return MOTECH_ERR_INVALID;
    if (!mods_read || !binding->mods.set)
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

const OptRow *Options_RowFind(const char *cvar) {
    for (int p = 0; cvar && p < Options_PageCount(); ++p)
        for (int i = 0; i < k_pages[p].count; ++i)
            if (k_pages[p].rows[i].cvar && !strcmp(k_pages[p].rows[i].cvar, cvar))
                return &k_pages[p].rows[i];
    return nullptr;
}

int Options_TabCount(const OptPage *page) {
    if (!page)
        return 0;
    if (!page->by_mod)
        return page->tab_count;
    const int mods = s_bound ? s_bind.mods.count() : 0;
    return mods > 0 ? 1 + mods : 0;
}

/**
 * Finds the active tab of a page. A mod that is gone since takes its tab with it.
 * @param page One of the pages.
 * @return The tab index, 0 for a page with no tabs.
 */
static int active_tab_of(const OptPage *page) {
    const int count = Options_TabCount(page);
    return count > 0 ? s_tab[page - k_pages] % count : 0;
}

/**
 * Finds the mod whose tab shows.
 * @return The mod, or -1 while the tab of the game shows.
 */
static int shown_mod(void) {
    for (size_t i = 0; i < sizeof k_pages / sizeof k_pages[0]; ++i)
        if (k_pages[i].by_mod)
            return active_tab_of(&k_pages[i]) - 1;
    return -1;
}

/**
 * Reads the switch of a mod row.
 * @param row Mod row.
 * @return The switch, PACK_SWITCH_NONE while the tab of the game shows.
 */
static Pack_Switch mod_switch(const OptRow *row) {
    const int mod = s_bound ? shown_mod() : -1;
    return mod < 0 ? PACK_SWITCH_NONE : s_bind.mods.state(mod, (Pack_List)row->target);
}

/**
 * Turns the switch of a mod row.
 * @param row Mod row.
 * @param on The new state.
 * @return MOTECH_OK, MOTECH_ERR_UNSUPPORTED for a row with nothing to turn or the refusal of the mods.
 */
static int mod_switch_set(const OptRow *row, bool on) {
    const Pack_Switch now = mod_switch(row);
    if (now != PACK_SWITCH_ON && now != PACK_SWITCH_OFF)
        return MOTECH_ERR_UNSUPPORTED;
    return s_bind.mods.set(shown_mod(), (Pack_List)row->target, on);
}

/**
 * Tells whether a tab of a page shows a row.
 * @param page One of the pages.
 * @param row Row of the page.
 * @param tab Tab index, 0 for a page with no tabs.
 * @return True for a row of the tab or of every tab.
 */
static bool tab_shows(const OptPage *page, const OptRow *row, int tab) {
    if (row->kind == OPT_ROW_MOD_UNLOCK)
        return s_bound && tab > 0 && s_bind.mods.state(tab - 1, (Pack_List)row->target) != PACK_SWITCH_NONE;
    if (Options_TabCount(page) <= 0 || row->section < 0)
        return true;
    return row->section == tab;
}

int Options_TabAdjust(const OptPage *page, int delta) {
    const int tabs = Options_TabCount(page);
    if (tabs <= 0)
        return MOTECH_ERR_INVALID;
    if (delta != -1 && delta != 1)
        return MOTECH_ERR_INVALID;
    const ptrdiff_t slot = page - k_pages;
    if (slot < 0 || slot >= Options_PageCount())
        return MOTECH_ERR_INVALID;
    s_tab[slot] = (active_tab_of(page) + delta + tabs) % tabs;
    return MOTECH_OK;
}

int Options_TabSet(const OptPage *page, int index) {
    if (index < 0 || index >= Options_TabCount(page))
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
 * Finds the choice index of a cvar text. A toggle is on at every number from 1, so one that counts reads ON whatever its count.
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
    if (row->kind == OPT_ROW_TOGGLE)
        return number > 0;
    for (int i = 0; row->labels[i]; ++i)
        if (i == number)
            return i;
    return -1;
}

/**
 * Tells whether a row steps through a list the machine or the port gives, not through labels of its table.
 * @param row Row table entry.
 * @return True for the resolution, frame limit, sync, monitor and antialiasing rows.
 */
static bool is_output(const OptRow *row) {
    switch ((int)row->kind) {
    case OPT_ROW_RESOLUTION:
    case OPT_ROW_FRAME_LIMIT:
    case OPT_ROW_SYNC:
    case OPT_ROW_MONITOR:
    case OPT_ROW_ANTIALIAS:
        return true;
    default:
        return false;
    }
}

/**
 * Tells whether a row picks one label of a list the table names.
 * @param row Row table entry.
 * @return True for the toggles and the choices.
 */
static bool is_choice(const OptRow *row) {
    return row->kind == OPT_ROW_TOGGLE || row->kind == OPT_ROW_CHOICE;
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
 * @param row Row table entry.
 * @param table Receives the table when the option is found.
 * @return The option, or nullptr for any other row and while no audio is open.
 */
static const MoTechAudioOptionDesc *row_option(const OptRow *row, MoTechAudioOptions **table) {
    *table = s_bound && is_audio(row) ? s_bind.audio() : nullptr;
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

/**
 * Tells whether the frame rate unlock is off, so no cap holds and the display paces the pictures.
 * @return True for an unlock that reads 0.
 */
static bool cap_locked(void) {
    long unlock;
    return cvar_whole(SYS_CVAR_FPS_UNLOCK, &unlock) && unlock == 0;
}

/**
 * Finds the antialiasing the picture has. A sampled method with no samples draws none, so it is off.
 * @param method Text of the method cvar.
 * @return The entry, or -1 for a method that is none of them.
 */
static int antialias_index(const char *method) {
    long samples;
    for (int i = 0; i < ANTIALIAS_COUNT; ++i) {
        if (strcmp(method, k_antialias[i].method) != 0)
            continue;
        const bool sampled = cvar_whole("r_msaa", &samples) && samples > 1;
        return i < ANTIALIAS_SAMPLED || sampled ? i : ANTIALIAS_OFF;
    }
    return -1;
}

/**
 * Tells whether the setting a row hangs on is off. Such a row reads OFF, is greyed and takes no change.
 * @param row Row table entry.
 * @return True for a row that has nothing to act on.
 */
static bool needs_missing(const OptRow *row) {
    long level;
    switch (row->needs) {
    case OPT_NEEDS_LIGHTING:
        return cvar_whole("r_levelDynamicLighting", &level) && level == 0;
    case OPT_NEEDS_SAMPLES: {
        const MoTechCvar *method = motech_cvar_find(s_bind.cvars, "r_aaMethod");
        return !method || antialias_index(method->string) < ANTIALIAS_SAMPLED;
    }
    case OPT_NEEDS_NOTHING:
        break;
    }
    return false;
}

/**
 * Reads what the machine offers now, so an output plugged in since the last read shows, and lists the resolution and frame
 * limit choices of its display.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a mode count out of range or the refusal of MoTech.
 */
static int outputs_read(void) {
    s_outputs = (OptOutputs){0};
    s_size_count = s_limit_count = 0;
    if (s_bound)
        s_bind.outputs(&s_outputs);
    if (s_outputs.mode_count < 0 || s_outputs.mode_count > OPT_MODE_MAX)
        return MOTECH_ERR_INVALID;
    size_t sizes = 0;
    size_t limits = 0;
    s_sizes[0] = (MoTechDisplaySize){0, 0};
    int status = motech_display_mode_sizes(s_outputs.mode, (size_t)s_outputs.mode_count, s_sizes + 1, OPT_MODE_MAX, &sizes);
    if (status != MOTECH_OK)
        return status;
    const MoTechDisplayMonitor monitor = {.modes = s_outputs.mode,
                                          .mode_count = (size_t)s_outputs.mode_count,
                                          .current_mhz = s_outputs.current_mhz,
                                          .console_hz = CONSOLE_HZ};
    status = motech_display_mode_frame_limits(&monitor, s_limits, sizeof s_limits / sizeof s_limits[0], &limits);
    if (status != MOTECH_OK)
        return status;
    s_size_count = (int)sizes + 1;
    s_limit_count = (int)limits;
    return MOTECH_OK;
}

/**
 * Tells whether a row is greyed: a cheat the profiles have not earned, a mod list that is open as a whole, the resolution
 * outside a window, whose size is then the display's own, the monitor in a window or with no second one to move to, the audio
 * hardware with no audio open and a row whose needed setting is off. A greyed setting keeps its value.
 * @param row Row table entry.
 * @return True for a greyed row.
 */
static bool row_disabled(const OptRow *row) {
    if (!s_bound)
        return false;
    if (needs_missing(row))
        return true;
    switch ((int)row->kind) {
    case OPT_ROW_CHEAT:
        return s_bind.cheat_is_locked(row->target) != 0;
    case OPT_ROW_MOD_UNLOCK:
        return mod_switch(row) == PACK_SWITCH_OPEN;
    case OPT_ROW_RESOLUTION:
        return !windowed();
    case OPT_ROW_MONITOR:
        return windowed() || s_outputs.monitor_count < 2;
    case OPT_ROW_AUDIO: {
        MoTechAudioOptions *table;
        return !row->labels && !row_option(row, &table);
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
    switch ((int)row->kind) {
    case OPT_ROW_RESOLUTION:
        return s_size_count;
    case OPT_ROW_FRAME_LIMIT:
        return s_limit_count;
    case OPT_ROW_SYNC:
        return SYNC_COUNT;
    case OPT_ROW_ANTIALIAS:
        return ANTIALIAS_COUNT;
    default:
        return s_outputs.monitor_count;
    }
}

/**
 * Reads the frame limit in force. With the unlock off the display paces the pictures, which is Auto.
 * @param text Text of the cap cvar.
 * @param out Receives the limit.
 * @return False for a text that is no cap.
 */
static bool limit_held(const char *text, MoTechFrameLimit *out) {
    long number;
    if (cap_locked() || !strcmp(text, "auto")) {
        *out = (MoTechFrameLimit){MOTECH_FRAME_LIMIT_AUTO, 0};
        return true;
    }
    if (!strcmp(text, "max") || !strcmp(text, "0")) {
        *out = (MoTechFrameLimit){MOTECH_FRAME_LIMIT_UNLIMITED, 0};
        return true;
    }
    if (!parse_whole(text, &number) || number < 1 || number > (long)SYS_FPS_CAP_HZ_MAX)
        return false;
    *out = (MoTechFrameLimit){MOTECH_FRAME_LIMIT_FIXED, (uint32_t)number};
    return true;
}

/**
 * Finds the listed window size in force.
 * @param text Text of the width cvar.
 * @return The entry, or -1 for a size that is none of them.
 */
static int size_index(const char *text) {
    long number, height;
    if (!parse_whole(text, &number) || !cvar_whole(SYS_CVAR_WINDOW_HEIGHT, &height))
        return -1;
    for (int i = 0; i < s_size_count; ++i)
        if ((long)s_sizes[i].width == number && (long)s_sizes[i].height == height)
            return i;
    return -1;
}

/**
 * Finds the VERTICAL SYNC entry in force.
 * @param text Text of the sync cvar.
 * @return The entry, or -1 for a pair that is none of them.
 */
static int sync_index(const char *text) {
    const MoTechCvar *vrr = motech_cvar_find(s_bind.cvars, SYS_CVAR_VRR);
    for (int i = 0; vrr && i < SYNC_COUNT; ++i)
        if (!strcmp(text, k_syncs[i].vsync) && !strcmp(vrr->string, k_syncs[i].vrr))
            return i;
    return -1;
}

/**
 * Finds the listed frame limit in force.
 * @param text Text of the cap cvar.
 * @return The entry, or -1 for a limit that is none of them.
 */
static int limit_index(const char *text) {
    MoTechFrameLimit held;
    if (!limit_held(text, &held))
        return -1;
    for (int i = 0; i < s_limit_count; ++i)
        if (s_limits[i].kind == held.kind && s_limits[i].hz == held.hz)
            return i;
    return -1;
}

/**
 * Finds the entry an output row stands on.
 * @param row Output row.
 * @param text Text of its cvar.
 * @return The entry, or -1 for a setting that is none of them.
 */
static int output_index(const OptRow *row, const char *text) {
    long number;
    switch ((int)row->kind) {
    case OPT_ROW_RESOLUTION:
        return size_index(text);
    case OPT_ROW_SYNC:
        return sync_index(text);
    case OPT_ROW_ANTIALIAS:
        return antialias_index(text);
    case OPT_ROW_FRAME_LIMIT:
        return limit_index(text);
    default:
        return parse_whole(text, &number) && number >= 0 && number < s_outputs.monitor_count ? (int)number : -1;
    }
}

/**
 * Writes the value text of a row. A text longer than its room is cut.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @param format A printf format.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID with an empty text for one that cannot be written.
 */
[[gnu::format(printf, 3, 4)]] static int value_text(char *out, size_t capacity, const char *format, ...) {
    va_list args;
    va_start(args, format);
    const int length = vsnprintf(out, capacity, format, args);
    va_end(args);
    if (length >= 0)
        return MOTECH_OK;
    out[0] = 0;
    return MOTECH_ERR_INVALID;
}

/**
 * Sets a cvar to a whole number.
 * @param name Cvar name.
 * @param number The number.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a number that does not fit its text, or the refusal of the registry.
 */
static int cvar_store(const char *name, long number) {
    char text[OPT_VALUE_BYTES];
    return Com_Format(text, sizeof text, "%ld", number) ? motech_cvar_set(s_bind.cvars, name, text) : MOTECH_ERR_INVALID;
}

/**
 * Stores one entry of an output row.
 * @param row Output row.
 * @param index Entry below output_count.
 * @return MOTECH_OK or the refusal of the registry.
 */
static int output_store(const OptRow *row, int index) {
    int status;
    switch ((int)row->kind) {
    case OPT_ROW_RESOLUTION:
        status = cvar_store(SYS_CVAR_WINDOW_WIDTH, (long)s_sizes[index].width);
        return status != MOTECH_OK ? status : cvar_store(SYS_CVAR_WINDOW_HEIGHT, (long)s_sizes[index].height);
    case OPT_ROW_SYNC:
        status = motech_cvar_set(s_bind.cvars, SYS_CVAR_VSYNC, k_syncs[index].vsync);
        return status != MOTECH_OK ? status : motech_cvar_set(s_bind.cvars, SYS_CVAR_VRR, k_syncs[index].vrr);
    case OPT_ROW_ANTIALIAS: {
        long samples;
        if (index >= ANTIALIAS_SAMPLED && cvar_whole("r_msaa", &samples) && samples <= 1) {
            status = motech_cvar_set(s_bind.cvars, "r_msaa", FIRST_SAMPLES);
            if (status != MOTECH_OK)
                return status;
        }
        return motech_cvar_set(s_bind.cvars, "r_aaMethod", k_antialias[index].method);
    }
    case OPT_ROW_FRAME_LIMIT:
        status = motech_cvar_set(s_bind.cvars, SYS_CVAR_FPS_UNLOCK, "1"); /* a cap holds only with the unlock on */
        if (status != MOTECH_OK)
            return status;
        if (s_limits[index].kind == MOTECH_FRAME_LIMIT_FIXED)
            return cvar_store(SYS_CVAR_FPS_CAP, (long)s_limits[index].hz);
        return motech_cvar_set(s_bind.cvars, SYS_CVAR_FPS_CAP,
                               s_limits[index].kind == MOTECH_FRAME_LIMIT_AUTO ? "auto" : "max");
    default:
        return cvar_store(SYS_CVAR_DISPLAY, index);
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
    const int start = delta > 0 ? 0 : s_size_count - 1;
    for (int i = start; i >= 0 && i < s_size_count; i += delta) {
        const long apart = (long)s_sizes[i].width != width ? (long)s_sizes[i].width - width
                                                           : (long)s_sizes[i].height - height;
        if (apart * delta > 0)
            return i;
    }
    return start;
}

/**
 * Finds the frame limit next to the one in force. A cap set outside the menu can lie between two entries.
 * @param text Text of the cap cvar.
 * @param delta Minus one or one.
 * @param row The frame limit row.
 * @return The entry, or -1 when the cap cannot be read.
 */
static int limit_next(const OptRow *row, const char *text, int delta) {
    const int at = output_index(row, text);
    if (at >= 0)
        return (at + delta + s_limit_count) % s_limit_count;
    MoTechFrameLimit held;
    if (!limit_held(text, &held))
        return -1;
    if (delta > 0) {
        for (int i = 0; i < s_limit_count; ++i)
            if (s_limits[i].kind == MOTECH_FRAME_LIMIT_FIXED && s_limits[i].hz > held.hz)
                return i;
        return s_limit_count - 1; /* Unlimited */
    }
    for (int i = s_limit_count - 1; i >= 0; --i)
        if (s_limits[i].kind == MOTECH_FRAME_LIMIT_FIXED && s_limits[i].hz < held.hz)
            return i;
    return 0; /* Auto */
}

/**
 * Writes the name of a monitor, a device or a mod in the letters the menu font draws: capitals, with a question mark for a
 * character outside ASCII and three dots for a name cut short.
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

const char *Options_TabName(const OptPage *page, int index) {
    if (index < 0 || index >= Options_TabCount(page))
        return nullptr;
    if (!page->by_mod)
        return page->tabs[index];
    if (index == 0)
        return BASE_TAB;
    output_label(s_mod_tab, sizeof s_mod_tab, s_bind.mods.title(index - 1));
    return s_mod_tab;
}

/**
 * Writes the size of the desktop, which the automatic window size follows.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @return The status of the text.
 */
static int desktop_label(char *out, size_t capacity) {
    if (s_outputs.display_w && s_outputs.display_h)
        return value_text(out, capacity, "DESKTOP %uX%u", s_outputs.display_w, s_outputs.display_h);
    return value_text(out, capacity, "DESKTOP");
}

/**
 * Writes the value text of the resolution row.
 * @param set Text of the width cvar.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a size that cannot be read.
 */
static int resolution_value(const char *set, char *out, size_t capacity) {
    long number, height;
    if (!windowed())
        return desktop_label(out, capacity);
    if (!parse_whole(set, &number) || !cvar_whole(SYS_CVAR_WINDOW_HEIGHT, &height))
        return MOTECH_ERR_INVALID;
    if (!number && !height)
        return value_text(out, capacity, "AUTO");
    return value_text(out, capacity, "%ldX%ld", number, height);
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
    long number;
    switch ((int)row->kind) {
    case OPT_ROW_RESOLUTION:
        return resolution_value(set, out, capacity);
    case OPT_ROW_SYNC:
        if (index < 0)
            return MOTECH_ERR_INVALID; /* to follow a variable display without waiting for it is no setting */
        return value_text(out, capacity, "%s", k_syncs[index].label);
    case OPT_ROW_ANTIALIAS:
        if (index < 0)
            return MOTECH_ERR_INVALID;
        return value_text(out, capacity, "%s", k_antialias[index].label);
    case OPT_ROW_FRAME_LIMIT: {
        MoTechFrameLimit held;
        char label[MOTECH_FRAME_LIMIT_TEXT_MAX];
        if (!limit_held(set, &held))
            return MOTECH_ERR_INVALID;
        const int status = motech_frame_limit_label(held, label, sizeof label);
        if (status == MOTECH_OK)
            output_label(out, capacity, label); /* the shared words in the capitals of the menu */
        return status;
    }
    default:
        if (!parse_whole(set, &number))
            return MOTECH_ERR_INVALID;
        if (!s_outputs.monitor_count)
            return value_text(out, capacity, "NONE");
        output_label(name, sizeof name, index < 0 ? "NOT CONNECTED" : s_outputs.monitor[index]);
        return value_text(out, capacity, "%ld %s", number + 1, name);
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
    if (!option)
        return value_text(out, capacity, "NO AUDIO DEVICE");
    if (option->kind == MOTECH_AUDIO_OPTION_CHOICE) {
        const size_t index = option->choice.get(option->user);
        const char *words = nullptr;
        if (index < option->choice.count(option->user)) {
            const char *key = option->choice.key(option->user, index);
            words = key && !strcmp(key, "auto") ? "SYSTEM DEFAULT" : option->choice.label(option->user, index);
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
        return value_text(out, capacity, "%s", value != 0.0f ? "ON" : "OFF");
    return value_text(out, capacity, "%d%%", (int)(value * 100.0f + 0.5f));
}

/**
 * Reads the saved volume of a level row, which holds with no audio open.
 * @param row Level row.
 * @return A volume from 0 to 1.
 */
static float volume_saved(const OptRow *row) {
    const MoTechCvar *var = row_cvar(row);
    if (!var || !(var->value > 0.0f))
        return 0.0f;
    return var->value < 1.0f ? var->value : 1.0f;
}

/**
 * Saves the volume of a level row with no audio open. The audio takes it once it opens.
 * @param row Level row.
 * @param steps Steps up from silence, cut to the range of the slider.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a missing cvar or the refusal of the registry.
 */
static int volume_save(const OptRow *row, int steps) {
    char text[OPT_VALUE_BYTES];
    if (!row_cvar(row))
        return MOTECH_ERR_NOT_FOUND;
    if (steps < 0)
        steps = 0;
    else if (steps > VOLUME_STEPS)
        steps = VOLUME_STEPS;
    if (!Com_Format(text, sizeof text, "%.6g", (double)steps / (double)VOLUME_STEPS))
        return MOTECH_ERR_INVALID;
    return motech_cvar_set(s_bind.cvars, row->cvar, text);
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

/**
 * Writes the switch of a mod row.
 * @param row Mod row.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND while no mod shows or the status of the write.
 */
static int mod_value(const OptRow *row, char *out, size_t capacity) {
    const Pack_Switch now = mod_switch(row);
    if (now == PACK_SWITCH_NONE)
        return MOTECH_ERR_NOT_FOUND;
    return value_text(out, capacity, "%s", now == PACK_SWITCH_OFF ? "OFF" : "ON");
}

/**
 * Writes the line of a credits row.
 * @param row Credits row.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND unbound or the status of the text.
 */
static int credit_value(const OptRow *row, char *out, size_t capacity) {
    if (!s_bound)
        return MOTECH_ERR_NOT_FOUND;
    /* The cartridge pads its headings with spaces to the middle. A label is centred, so the words alone are shown. */
    const char *line = s_bind.credits_line(s_credits_top + row->target);
    return line ? value_text(out, capacity, "%s", line + strspn(line, " ")) : MOTECH_OK;
}

/**
 * Writes the switch of a cheat row.
 * @param row Cheat row.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND unbound or the status of the text.
 */
static int cheat_value(const OptRow *row, char *out, size_t capacity) {
    if (!s_bound)
        return MOTECH_ERR_NOT_FOUND;
    return value_text(out, capacity, "%s", s_bind.cheat_is_on(row->target) ? "ON" : "OFF");
}

/**
 * Writes the value text of a row that shows its saved setting.
 * @param row Row with a registered cvar.
 * @param var That cvar.
 * @param out Destination text.
 * @param capacity Byte capacity of out.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a setting that cannot be read.
 */
static int setting_value(const OptRow *row, const MoTechCvar *var, char *out, size_t capacity) {
    if (row->kind == OPT_ROW_AUDIO_LEVEL) {
        return value_text(out, capacity, "%d%%", (int)(volume_saved(row) * 100.0f + 0.5f));
    }
    if (needs_missing(row))
        return value_text(out, capacity, "OFF");
    if (is_output(row))
        return output_value(row, var->string, out, capacity);
    if (row->kind == OPT_ROW_RANGE) {
        long number;
        if (!parse_whole(var->string, &number))
            return MOTECH_ERR_INVALID;
        return value_text(out, capacity, "%ld%s", number, row->percent ? "%" : "");
    }
    const int index = choice_index(row, var->string);
    if (index >= 0)
        return value_text(out, capacity, "%s", row->labels[index]);
    /* A row whose labels are its cvar texts shows a number it does not offer as it is. */
    long number;
    if (row->labels == row->values && parse_whole(var->string, &number))
        return value_text(out, capacity, "%ld", number);
    return MOTECH_ERR_INVALID;
}

int Options_RowValue(const OptRow *row, char *out, size_t capacity) {
    if (!row || !out || !capacity)
        return MOTECH_ERR_INVALID;
    out[0] = 0;
    if (row->kind == OPT_ROW_CREDIT)
        return credit_value(row, out, capacity);
    if (row->kind == OPT_ROW_CHEAT)
        return cheat_value(row, out, capacity);
    if (row->kind == OPT_ROW_MOD_UNLOCK)
        return mod_value(row, out, capacity);
    if (!row->cvar)
        return MOTECH_OK;
    MoTechAudioOptions *table;
    const bool hardware = row->kind == OPT_ROW_AUDIO && !row->labels;
    if (hardware || row_option(row, &table))
        return audio_value(row, out, capacity);
    const MoTechCvar *var = row_cvar(row);
    if (!var)
        return MOTECH_ERR_NOT_FOUND;
    return setting_value(row, var, out, capacity);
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
        if (!option)
            return volume_saved(row);
        if (motech_audio_options_value(table, row->cvar, &value) != MOTECH_OK)
            return 0.0f;
        return (value - option->slider.min) / (option->slider.max - option->slider.min);
    }
    const MoTechCvar *var = row_cvar(row);
    if (!var)
        return 0.0f;
    long number;
    if (row->kind != OPT_ROW_RANGE || row->max <= row->min || !parse_whole(var->string, &number))
        return 0.0f;
    return (float)(number - row->min) / (float)(row->max - row->min);
}

/** What DYNAMIC LIGHTING turns with it: off with the light off, and on at their best with it on. */
static const struct {
    const char *cvar, *on;
} k_light_layers[] = {{"r_weaponDynamicLighting", "1"}, {"r_propDynamicLighting", "1"}, {"r_shadowQuality", "3"}};

/**
 * Stores a cvar through the registry. A turn of DYNAMIC LIGHTING turns the weapon lights, the prop lights and the shadows
 * with it.
 * @param row Row table entry.
 * @param text New cvar text.
 * @return MOTECH_OK or the refusal status.
 */
static int row_store(const OptRow *row, const char *text) {
    long before = 0, after = 0;
    const bool lighting = !strcmp(row->cvar, "r_levelDynamicLighting") && cvar_whole(row->cvar, &before);
    int status = motech_cvar_set(s_bind.cvars, row->cvar, text);
    if (status != MOTECH_OK || !lighting)
        return status;
    if (!cvar_whole(row->cvar, &after) || after == before)
        return status;
    for (size_t i = 0; status == MOTECH_OK && i < sizeof k_light_layers / sizeof k_light_layers[0]; ++i)
        status = motech_cvar_set(s_bind.cvars, k_light_layers[i].cvar, after ? k_light_layers[i].on : "0");
    return status;
}

/**
 * Looks for the settings a preset has for every seat, or writes them.
 * @param preset Settings named without the number, ended by a nullptr cvar, or nullptr for none.
 * @param write True to write them.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a missing cvar or the refusal of the registry.
 */
static int seats_apply(const OptPresetValue *preset, bool write) {
    int status = MOTECH_OK;
    for (const OptPresetValue *at = preset; at && at->cvar; ++at)
        for (int seat = 0; status == MOTECH_OK && seat < COM_SEAT_MAX; ++seat) {
            char name[SYS_SEAT_CVAR_BYTES];
            const bool named = Com_SeatCvarName(at->cvar, seat, name, sizeof name) == COM_SEAT_OK;
            if (!named || !motech_cvar_find(s_bind.cvars, name))
                return MOTECH_ERR_NOT_FOUND;
            status = write ? motech_cvar_set(s_bind.cvars, name, at->value) : MOTECH_OK;
        }
    return status;
}

/**
 * Resets the controls and writes every setting of a preset. Nothing is changed unless all of them are registered.
 * @param row Preset row.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a missing cvar, MOTECH_ERR_CONTRACT for controls that were not reset or the
 *         refusal of the registry.
 */
static int preset_apply(const OptRow *row) {
    for (const OptPresetValue *at = row->preset; at->cvar; ++at)
        if (!motech_cvar_find(s_bind.cvars, at->cvar))
            return MOTECH_ERR_NOT_FOUND;
    const int seats = seats_apply(row->seat_preset, false);
    if (seats != MOTECH_OK)
        return seats;
    if (!s_bind.controls_reset())
        return MOTECH_ERR_CONTRACT;
    for (const OptPresetValue *at = row->preset; at->cvar; ++at) {
        const int status = motech_cvar_set(s_bind.cvars, at->cvar, at->value);
        if (status != MOTECH_OK)
            return status;
    }
    return seats_apply(row->seat_preset, true);
}

/**
 * Turns an output row to its next entry.
 * @param row Output row.
 * @param set Text of its cvar.
 * @param delta Minus one or one.
 * @return MOTECH_OK or the refusal.
 */
static int output_adjust(const OptRow *row, const char *set, int delta) {
    const int read = outputs_read();
    if (read != MOTECH_OK)
        return read;
    if (row_disabled(row))
        return MOTECH_ERR_UNSUPPORTED;
    const int entries = output_count(row);
    const int at = output_index(row, set);
    /* A setting that is no entry, such as a device unplugged since, turns to the first one. */
    int next;
    if (row->kind == OPT_ROW_RESOLUTION)
        next = size_next(delta);
    else if (row->kind == OPT_ROW_FRAME_LIMIT)
        next = limit_next(row, set, delta);
    else
        next = at < 0 ? 0 : (at + delta + entries) % entries;
    return next < 0 ? MOTECH_ERR_INVALID : output_store(row, next);
}

/**
 * Turns a slider of a cvar by one step.
 * @param row Range row.
 * @param set Text of its cvar.
 * @param delta Minus one or one.
 * @return MOTECH_OK or the refusal.
 */
static int range_adjust(const OptRow *row, const char *set, int delta) {
    char text[OPT_VALUE_BYTES];
    long number;
    if (!parse_whole(set, &number))
        return MOTECH_ERR_INVALID;
    number += (long)delta * row->step;
    if (number < row->min)
        number = row->min;
    else if (number > row->max)
        number = row->max;
    return Com_Format(text, sizeof text, "%ld", number) ? row_store(row, text) : MOTECH_ERR_INVALID;
}

/**
 * Turns a row of labels by one.
 * @param row Row table entry.
 * @param set Text of its cvar.
 * @param delta Minus one or one.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a row with no labels to turn.
 */
static int label_adjust(const OptRow *row, const char *set, int delta) {
    char text[OPT_VALUE_BYTES];
    if (row->kind != OPT_ROW_TOGGLE && row->kind != OPT_ROW_CHOICE && row->kind != OPT_ROW_AUDIO)
        return MOTECH_ERR_INVALID;
    const int count = choice_count(row);
    if (!count)
        return MOTECH_ERR_INVALID;
    int index = choice_index(row, set);
    /* A choice cvar that holds no choice yet starts at its first label. */
    index = index < 0 ? 0 : (index + delta + count) % count;
    if (row->values)
        return row_store(row, row->values[index]);
    return Com_Format(text, sizeof text, "%d", index) ? row_store(row, text) : MOTECH_ERR_INVALID;
}

/**
 * Turns a row that keeps its setting in a cvar.
 * @param row Row table entry.
 * @param delta Minus one or one.
 * @return MOTECH_OK or the refusal.
 */
static int setting_adjust(const OptRow *row, int delta) {
    if (!is_output(row) && row_disabled(row))
        return MOTECH_ERR_UNSUPPORTED;
    const MoTechCvar *var = row_cvar(row);
    if (!var)
        return MOTECH_ERR_NOT_FOUND;
    if (is_output(row))
        return output_adjust(row, var->string, delta);
    if (row->kind == OPT_ROW_RANGE)
        return range_adjust(row, var->string, delta);
    return label_adjust(row, var->string, delta);
}

int Options_RowAdjust(const OptRow *row, int delta) {
    if (!row || !s_bound)
        return MOTECH_ERR_INVALID;
    if (delta != -1 && delta != 1)
        return MOTECH_ERR_INVALID;
    if (row->kind == OPT_ROW_CHEAT) {
        s_bind.cheat_set(row->target, s_bind.cheat_is_on(row->target) ? 0 : 1);
        return MOTECH_OK;
    }
    if (row->kind == OPT_ROW_MOD_UNLOCK)
        return mod_switch_set(row, mod_switch(row) == PACK_SWITCH_OFF);
    if (row->kind == OPT_ROW_PRESET)
        return preset_apply(row);
    MoTechAudioOptions *table;
    if (row_option(row, &table))
        return motech_audio_options_nudge(table, row->cvar, delta);
    if (row->kind == OPT_ROW_AUDIO_LEVEL)
        return volume_save(row, (int)(volume_saved(row) * (float)VOLUME_STEPS + 0.5f) + delta);
    return setting_adjust(row, delta);
}

int Options_RowIndex(const OptRow *row) {
    if (!row || !is_choice(row))
        return -1;
    const MoTechCvar *var = row_cvar(row);
    return var ? choice_index(row, var->string) : -1;
}

/**
 * Sets an output row straight to a level of its list.
 * @param row Output row.
 * @param level A level from 0 to 1.
 * @return MOTECH_OK or the refusal.
 */
static int output_set_level(const OptRow *row, float level) {
    const int read = outputs_read();
    if (read != MOTECH_OK)
        return read;
    if (row_disabled(row))
        return MOTECH_ERR_UNSUPPORTED;
    return output_store(row, (int)(level * (float)(output_count(row) - 1) + 0.5f));
}

/**
 * Sets a slider of a cvar to a level of its range, on a step.
 * @param row Range row.
 * @param level A level from 0 to 1.
 * @return MOTECH_OK or the refusal.
 */
static int range_set_level(const OptRow *row, float level) {
    char text[OPT_VALUE_BYTES];
    if (row->step <= 0 || row->max <= row->min)
        return MOTECH_ERR_INVALID;
    long number = row->min + (long)(level * (float)(row->max - row->min) / (float)row->step + 0.5f) * row->step;
    number = number > row->max ? row->max : number;
    return Com_Format(text, sizeof text, "%ld", number) ? row_store(row, text) : MOTECH_ERR_INVALID;
}

/**
 * Sets a row of labels to the label a level stands on.
 * @param row Row table entry.
 * @param level A level from 0 to 1.
 * @return MOTECH_OK or the refusal.
 */
static int label_set_level(const OptRow *row, float level) {
    char text[OPT_VALUE_BYTES];
    const int count = choice_count(row);
    if (!count)
        return MOTECH_ERR_INVALID;
    const int index = (int)(level * (float)(count - 1) + 0.5f);
    if (row->values)
        return row_store(row, row->values[index]);
    return Com_Format(text, sizeof text, "%d", index) ? row_store(row, text) : MOTECH_ERR_INVALID;
}

/**
 * Sets a row that keeps its setting in a cvar.
 * @param row Row table entry.
 * @param level A level from 0 to 1.
 * @return MOTECH_OK or the refusal.
 */
static int setting_set_level(const OptRow *row, float level) {
    const bool levelled = row->kind == OPT_ROW_RANGE || row->kind == OPT_ROW_AUDIO || is_choice(row);
    if (!levelled && !is_output(row))
        return MOTECH_ERR_INVALID;
    if (!is_output(row) && row_disabled(row))
        return MOTECH_ERR_UNSUPPORTED;
    if (!row_cvar(row))
        return MOTECH_ERR_NOT_FOUND;
    if (is_output(row))
        return output_set_level(row, level);
    if (row->kind == OPT_ROW_RANGE)
        return range_set_level(row, level);
    return label_set_level(row, level);
}

int Options_RowSetLevel(const OptRow *row, float level) {
    const bool inside = level >= 0.0f && level <= 1.0f; /* false for a level that is no number */
    if (!row || !s_bound || !inside)
        return MOTECH_ERR_INVALID;
    if (row->kind == OPT_ROW_CHEAT) {
        s_bind.cheat_set(row->target, level >= 0.5f ? 1 : 0);
        return MOTECH_OK;
    }
    if (row->kind == OPT_ROW_MOD_UNLOCK)
        return mod_switch_set(row, level >= 0.5f);
    MoTechAudioOptions *table;
    if (row_option(row, &table))
        return audio_set_level(row, level);
    if (row->kind == OPT_ROW_AUDIO_LEVEL)
        return volume_save(row, (int)(level * (float)VOLUME_STEPS + 0.5f));
    return setting_set_level(row, level);
}

int Options_Save(void) {
    if (!s_bound)
        return MOTECH_ERR_INVALID;
    return motech_config_save(s_bind.config, SYS_CONFIG_FILE);
}

void Options_CreditsReset(void) {
    s_credits_top = 0;
    s_credits_seconds = 0.0;
}

void Options_CreditsStep(double seconds) {
    if (!s_bound)
        return;
    s_credits_seconds += seconds;
    if (s_credits_seconds < OPT_CREDITS_SECONDS - 1e-6)
        return;
    s_credits_seconds = fmax(s_credits_seconds - OPT_CREDITS_SECONDS, 0.0);
    if (s_bind.credits_line(s_credits_top + OPT_CREDITS_SHOWN))
        ++s_credits_top;
}

const char *Options_RowCaption(const OptRow *row) {
    if (!row)
        return nullptr;
    if (row->caption.rom_id && row->caption.text)
        return nullptr; /* a caption names one source */
    return row->caption.rom_id ? RomText(row->caption.rom_id) : row->caption.text;
}

/**
 * Counts the rows a tab of a page shows.
 * @param page Page table.
 * @param tab Tab index. A page with no tabs shows every row.
 * @return The count.
 */
static int tab_rows(const OptPage *page, int tab) {
    int count = 0;
    for (int i = 0; i < page->count; ++i)
        count += tab_shows(page, &page->rows[i], tab);
    return count;
}

/**
 * Gives the room above the group at the foot of a page: that of every menu and, on a tab with fewer rows than the longest one, the room
 * of the missing rows, so the box is as tall on every tab.
 * @param page Page table.
 * @param tab The tab that shows.
 * @return The room in design units.
 */
static float foot_room(const OptPage *page, int tab) {
    const MwuiSpacing *spacing = &mwui_theme_shared()->spacing;
    int longest = tab_rows(page, tab);
    const int shown = longest;
    for (int i = 0; i < Options_TabCount(page); ++i) {
        const int rows = tab_rows(page, i);
        longest = rows > longest ? rows : longest;
    }
    const float row_h = page->row_h > 0.0f ? page->row_h : spacing->compact_h;
    return MWUI_ACTIONS_GAP + (float)(longest - shown) * (row_h + spacing->gap);
}

/**
 * Tells whether a turn of a slider is heard: a volume of the effects is, a turn of the music is heard in the music itself.
 * @param row The row.
 * @return True for a volume of the effects.
 */
static bool is_heard(const OptRow *row) {
    static const char *const effects[] = {MOTECH_CVAR_S_VOLUME, MOTECH_CVAR_S_SFXVOLUME, MOTECH_CVAR_S_VOICEVOLUME};
    for (size_t i = 0; row->cvar && i < sizeof effects / sizeof effects[0]; i++) {
        if (strcmp(row->cvar, effects[i]) == 0)
            return true;
    }
    return false;
}

/**
 * Tells whether the cursor steps a row through values it shows.
 * @param row Row table entry.
 * @return True for the rows drawn as a choice.
 */
static bool is_stepped(const OptRow *row) {
    switch ((int)row->kind) {
    case OPT_ROW_TOGGLE:
    case OPT_ROW_CHOICE:
    case OPT_ROW_CHEAT:
    case OPT_ROW_MOD_UNLOCK:
    case OPT_ROW_RESOLUTION:
    case OPT_ROW_FRAME_LIMIT:
    case OPT_ROW_SYNC:
    case OPT_ROW_MONITOR:
    case OPT_ROW_ANTIALIAS:
    case OPT_ROW_AUDIO:
        return true;
    default:
        return false;
    }
}

/**
 * Gives the node of a row its kind and the key of its value.
 * @param row Row table entry.
 * @param value The key of its value.
 * @param node Receives them. A row the cursor passes over loses its id.
 */
static void row_shape(const OptRow *row, const char *value, MwuiNode *node) {
    switch ((int)row->kind) {
    case OPT_ROW_LABEL:
    case OPT_ROW_CREDIT:
        node->kind = MWUI_LABEL;
        node->id = 0;
        break;
    case OPT_ROW_RANGE:
    case OPT_ROW_AUDIO_LEVEL:
        node->kind = MWUI_SLIDER;
        node->say = is_heard(row) ? MWUI_SAY_LEVEL : MWUI_SAY_KIND;
        node->value_key = value;
        break;
    default:
        node->kind = MWUI_BUTTON;
        if (is_stepped(row)) {
            node->kind = MWUI_CHOICE;
            node->value_key = value;
        }
        break;
    }
}

/**
 * Reads the outputs of the machine for a page that shows one.
 * @param page Page table.
 * @return False for a page whose outputs cannot be read.
 */
static bool outputs_ready(const OptPage *page) {
    for (int i = 0; i < page->count; ++i)
        if (is_output(&page->rows[i]))
            return outputs_read() == MOTECH_OK;
    return true;
}

/**
 * Makes the node of one row.
 * @param built Storage of the page.
 * @param page Page table.
 * @param i Index of the row.
 * @param node Receives the node.
 * @return False for a row with no words.
 */
static bool row_node(OptBuilt *built, const OptPage *page, int i, MwuiNode *node) {
    const OptRow *row = &page->rows[i];
    if (!Com_Format(built->vkey[i], sizeof built->vkey[i], "v%d", i))
        return false;
    /* A credits line is a label of the text the roll gives it, any other row has words of its own. */
    const char *words = row->kind == OPT_ROW_CREDIT ? built->vkey[i] : Options_RowCaption(row);
    if (!words)
        return false;
    *node = (MwuiNode){.id = i + 1, .text_key = words, .min_h = page->row_h, .letters = page->letters,
                       .disabled = row_disabled(row)};
    row_shape(row, built->vkey[i], node);
    return true;
}

/** What the nodes of a page hold, as its rows are added. */
typedef struct OptAdded {
    int written; /* nodes so far */
    int first;   /* the first row the cursor stops on, 0 for none */
    int last;    /* the last one */
    bool keep;   /* whether the row the cursor was on is still there */
} OptAdded;

/**
 * Adds the node of every row a tab shows, with the room above the group at the foot.
 * @param built Storage of the page.
 * @param page Page table.
 * @param tab The tab that shows.
 * @param kept The row the cursor was on.
 * @param added What the page holds, updated.
 * @return False for a row with no words.
 */
static bool add_rows(OptBuilt *built, const OptPage *page, int tab, int kept, OptAdded *added) {
    bool footed = false;
    for (int i = 0; i < page->count; ++i) {
        const OptRow *row = &page->rows[i];
        if (!tab_shows(page, row, tab))
            continue;
        if (row->foot && !footed) {
            built->kids[added->written++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = foot_room(page, tab)};
            footed = true;
        }
        MwuiNode *node = &built->kids[added->written++];
        if (!row_node(built, page, i, node))
            return false;
        if (!node->id || node->disabled)
            continue;
        added->first = added->first ? added->first : node->id;
        added->last = node->id;
        added->keep = added->keep || node->id == kept;
    }
    return true;
}

/**
 * Picks the row a built page focuses.
 * @param page Page table.
 * @param added What the page holds.
 * @param kept The row the cursor was on.
 * @param tabs The tab count of the page.
 * @return The id to focus, 0 for none.
 */
static int page_focus(const OptPage *page, const OptAdded *added, int kept, int tabs) {
    if (added->keep)
        return kept;
    if (page->start_on_back)
        return added->last;
    if (added->first)
        return added->first;
    return tabs > 0 ? OPT_TAB_ID : 0;
}

const MwuiNode *Options_PageBuild(const OptPage *page, int *focus_id) {
    if (!page || page->count > OPT_MAX_ROWS)
        return nullptr;
    const ptrdiff_t slot = page - k_pages;
    if (slot < 0 || slot >= Options_PageCount())
        return nullptr;
    OptBuilt *built = &s_built[slot];
    const int tabs = Options_TabCount(page);
    const int active_tab = active_tab_of(page);
    const int kept = focus_id ? *focus_id : 0;
    OptAdded added = {.keep = kept == OPT_TAB_ID && tabs > 0};
    built->page = page;
    if (!outputs_ready(page))
        return nullptr;
    if (tabs > 0) {
        const char *name = Options_TabName(page, active_tab);
        built->kids[added.written++] = (MwuiNode){.kind = MWUI_TABS, .id = OPT_TAB_ID, .text_key = name};
        built->kids[added.written++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = MWUI_SUBPAGE_HEAD_GAP};
    }
    if (!add_rows(built, page, active_tab, kept, &added))
        return nullptr;
    built->root = (MwuiNode){.kind = MWUI_PANEL, .min_w = page->min_w, .children = built->kids,
                             .child_count = added.written,
                             .compact = page->row_h <= 0.0f}; /* the first page keeps its larger rows */
    if (focus_id)
        *focus_id = page_focus(page, &added, kept, tabs);
    return &built->root;
}
