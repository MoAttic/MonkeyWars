/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The options page tables (matching v1.0.40 hierarchy and tabs) and the builder and adjuster that serve them.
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
static const char *const k_two_player[] = {"SIDE BY SIDE", "STACKED", nullptr};
static const char *const k_three_player[] = {"QUARTERS", "THIRDS", nullptr};
static const char *const k_window[] = {"WINDOWED", "BORDERLESS", "FULLSCREEN", nullptr};
static const char *const k_aspect[] = {"AUTO", "4:3", "16:9", "16:10", "21:9", nullptr};
static const char *const k_filter[] = {"N64 3-POINT", "SMOOTH (BILINEAR)", "SHARP (NEAREST)", nullptr};
static const char *const k_msaa[] = {"OFF", "2X", "4X", "8X", nullptr};
static const char *const k_msaa_values[] = {"0", "2", "4", "8", nullptr};
static const char *const k_renderer[] = {"AUTO", "OPENGL", "VULKAN", "SOFTWARE", nullptr};
static const char *const k_renderer_values[] = {"auto", "opengl", "vulkan", "software", nullptr};
static const char *const k_fov[] = {"ORIGINAL", "70", "75", "80", "85", "90", "95", "100", "105", "110", nullptr};
static const char *const k_fov_values[] = {"0", "70", "75", "80", "85", "90", "95", "100", "105", "110", nullptr};
static const char *const k_lighting[] = {"OFF", "VERTEX", "FULL", nullptr};
static const char *const k_fog[] = {"OFF", "ON", "VOLUMETRIC", nullptr};
static const char *const k_shadow[] = {"OFF", "LOW", "MEDIUM", "HIGH", nullptr};
static const char *const k_weapons[] = {"HIGH", "ORIGINAL", "LOW", nullptr};
static const char *const k_channels[] = {"AUTO", "MONO", "STEREO", "5.1", "7.1", nullptr};
static const char *const k_channel_values[] = {"auto", "mono", "stereo", "5.1", "7.1", nullptr};
static const char *const k_spatial[] = {"OFF", "HRTF", "SURROUND", nullptr};
static const char *const k_spatial_values[] = {"off", "hrtf", "surround", nullptr};
/* Tab names of the Video options (20002) and Game options (20005) pages: port words, the cartridge has no tab strings. */
static const char *const k_video_tabs[] = {"DISPLAY", "GRAPHICS", "INTERFACE"};
static const char *const k_game_tabs[] = {"MATCH", "GENERAL", "N64"};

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
#define FRACTION(text, name) {.kind = OPT_ROW_FRACTION, .caption = {text}, .cvar = (name), .section = -1}
#define OPT_CHOICE(text, name, list) \
    {.kind = OPT_ROW_CHOICE, .caption = {text}, .cvar = (name), .labels = (list), .section = -1}
#define CHOICE_TEXT(text, name, list, texts) \
    {.kind = OPT_ROW_CHOICE, .caption = {text}, .cvar = (name), .labels = (list), .values = (texts), .section = -1}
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
#define CHEAT(text, index) {.kind = OPT_ROW_CHEAT, .caption = {text}, .target = (index), .labels = k_onoff, .section = -1}
#define LINK(text, owner) {.kind = OPT_ROW_LINK, .caption = {text}, .target = (owner), .section = -1}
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
    OPT_TOGGLE("EXPANSION PAK:", SYS_CVAR_EXPANSION_PAK),
    BACK,
};
static const OptRow k_volume_rows[] = {
    FRACTION("SOUND:", MOTECH_CVAR_S_VOLUME),
    FRACTION("MUSIC:", MOTECH_CVAR_S_MUSICVOLUME),
    BACK,
};
static const OptRow k_popup_rows[] = {
    FRACTION("SOUND:", MOTECH_CVAR_S_VOLUME),
    FRACTION("MUSIC:", MOTECH_CVAR_S_MUSICVOLUME),
    SAVE("APPLY"),
    BACK,
};
static const OptRow k_cheat_rows[] = {
    CHEAT(ROM(ROM_TEXT_ALL_WEAPONS), 0),
    CHEAT(ROM(ROM_TEXT_UNLIMITED_AMMO), 1),
    CHEAT(ROM(ROM_TEXT_ALL_CHARACTERS), 2),
    CHEAT(ROM(ROM_TEXT_EXTRA_MODES), 3),
    BACK,
};
static const OptRow k_options_rows[] = {
    LINK("VIDEO OPTIONS", 20002),
    LINK(ROM(ROM_TEXT_SOUND_OPTIONS), 20028),
    LINK(ROM(ROM_TEXT_PLAYER_OPTIONS), 20004),
    LINK("GAME OPTIONS", 20005),
    LINK(ROM(ROM_TEXT_CHEATS), 20032),
    LINK("EXPANSIONS", 20035),
    BACK,
};
static const OptRow k_video_rows[] = {
    /* Tab 0: DISPLAY */
    SEC_CHOICE(0, "DISPLAY MODE:", SYS_CVAR_FULLSCREEN, k_window),
    SEC_RANGE(0, "RENDER SCALE:", SYS_CVAR_RENDER_SCALE, 1, 200, 5, true),
    SEC_CHOICE(0, "ASPECT RATIO:", SYS_CVAR_ASPECT_RATIO, k_aspect),
    SEC_TOGGLE(0, "VSYNC:", SYS_CVAR_VSYNC),
    SEC_TOGGLE(0, "VARIABLE REFRESH:", SYS_CVAR_VRR),
    SEC_RANGE(0, "MONITOR:", SYS_CVAR_DISPLAY, 0, SYS_DISPLAY_MAX, 1, false),
    /* Tab 1: GRAPHICS */
    SEC_RANGE(1, ROM(ROM_TEXT_BRIGHTNESS), "r_brightness", 0, 100, 5, true),
    SEC_CHOICE(1, "TEXTURE FILTER:", "r_textureFilter", k_filter),
    SEC_CHOICE_TEXT(1, "ANTI-ALIASING:", "r_msaa", k_msaa, k_msaa_values),
    SEC_TOGGLE(1, "DYNAMIC LIGHTING:", "r_dynamicLighting"),
    SEC_CHOICE(1, "FOG:", "r_fog", k_fog),
    SEC_CHOICE(1, "WEAPON DETAIL:", "g_weaponModels", k_weapons),
    SEC_CHOICE_TEXT(1, "RENDERER:", SYS_CVAR_RENDERER, k_renderer, k_renderer_values),
    SEC_CHOICE_TEXT(1, "FIELD OF VIEW:", "r_fov", k_fov, k_fov_values),
    SEC_LABEL(1, "ENHANCED OPTIONS"),
    {.kind = OPT_ROW_TOGGLE, .caption = {"THREADED PRESENT (EXPERIMENTAL)"}, .cvar = SYS_CVAR_SMP,
     .labels = k_onoff, .section = 1, .experimental = true},
    /* Tab 2: INTERFACE */
    SEC_TOGGLE(2, "FPS COUNTER:", "r_showFps"),
    SEC_TOGGLE(2, "HUD CORNERS:", "r_hudCorners"),
    SEC_TOGGLE(2, "MENU CURSOR:", "ui_menuCursor"),
    SEC_TOGGLE(2, "SMOOTH MENU FILTER:", "ui_smoothFilter"),
    BACK,
};
static const OptRow k_game_rows[] = {
    /* Tab 0: MATCH */
    SEC_CHOICE(0, ROM(ROM_TEXT_BLOOD_COLOR), "g_bloodColor", k_blood),
    SEC_CHOICE(0, ROM(ROM_TEXT_LAYOUT_2P), "g_twoPlayerLayout", k_two_player),
    SEC_CHOICE(0, "3 PLAYER LAYOUT:", "g_threePlayerLayout", k_three_player),
    SEC_TOGGLE(0, "FRAG TAG BUG:", "g_fragTagBug"),
    /* Tab 1: GENERAL */
    SEC_TOGGLE(1, "SKIP INTRO:", "g_skipIntro"),
    SEC_TOGGLE(1, "FLYOVER RUN:", "g_flyoverRun"),
    SEC_TOGGLE(1, "CENSORED MODELS:", "g_censoredModels"),
    SEC_CHOICE(1, "WEAPON MODELS:", "g_weaponModels", k_weapons),
    SEC_TOGGLE(1, "ENHANCED MENUS:", "ui_enhancedMenus"),
    /* Tab 2: the console hardware */
    SEC_TOGGLE(2, "EXPANSION PAK:", SYS_CVAR_EXPANSION_PAK),
    BACK,
};
static const OptRow k_advanced_rows[] = {
    OPT_CHOICE("TEXTURE FILTER:", "r_textureFilter", k_filter),
    OPT_TOGGLE("DYNAMIC LIGHTING:", "r_dynamicLighting"),
    OPT_CHOICE("FOG:", "r_fog", k_fog),
    OPT_CHOICE("LIGHTING MODE:", "r_lightingMode", k_lighting),
    OPT_CHOICE("SHADOW QUALITY:", "r_shadowQuality", k_shadow),
    OPT_TOGGLE("SHOW FPS:", "r_showFps"),
    OPT_TOGGLE("HUD CORNERS:", "r_hudCorners"),
    OPT_TOGGLE("SMOOTH MENU FILTER:", "ui_smoothFilter"),
    BACK,
};
static const OptRow k_sound_rows[] = {
    FRACTION("MUSIC:", MOTECH_CVAR_S_MUSICVOLUME),
    FRACTION("SOUND:", MOTECH_CVAR_S_VOLUME),
    LINK("AUDIO OUTPUT >", 20034),
    BACK,
};
static const OptRow k_sound_output_rows[] = {
    CHOICE_TEXT("SPEAKER LAYOUT:", SYS_CVAR_AUDIO_CHANNELS, k_channels, k_channel_values),
    CHOICE_TEXT("SPATIAL AUDIO:", SYS_CVAR_AUDIO_SPATIAL, k_spatial, k_spatial_values),
    BACK,
};
static const OptRow k_cheats_rows[] = {
    CHEAT(ROM(ROM_TEXT_ALL_WEAPONS), 0),
    CHEAT(ROM(ROM_TEXT_UNLIMITED_AMMO), 1),
    CHEAT(ROM(ROM_TEXT_ALL_CHARACTERS), 2),
    CHEAT(ROM(ROM_TEXT_EXTRA_MODES), 3),
    OPT_TOGGLE("ENABLE ALL CHEATS:", "g_enableAllCheats"),
    OPT_TOGGLE("ENABLE ALL UNLOCKS:", "g_enableAllUnlocks"),
    BACK,
};

#define PAGE(id, label, width, rows) \
    {id, label, nullptr, 0, (width), rows, (int)(sizeof(rows) / sizeof((rows)[0]))}
#define TAB_PAGE(id, label, tabs_arr, width, rows) \
    {id, label, (tabs_arr), (int)(sizeof(tabs_arr) / sizeof((tabs_arr)[0])), (width), rows, \
     (int)(sizeof(rows) / sizeof((rows)[0]))}

static const OptPage k_pages[] = {
    PAGE(4, "Archive options", 280.0f, k_archive_rows),
    PAGE(6, "Volume options", 260.0f, k_volume_rows),
    PAGE(13, "Volume sliders", 260.0f, k_popup_rows),
    PAGE(28, "Cheats archive", 240.0f, k_cheat_rows),
    PAGE(20001, "Options", 180.0f, k_options_rows),
    TAB_PAGE(20002, "Video options", k_video_tabs, 300.0f, k_video_rows),
    TAB_PAGE(20005, "Game options", k_game_tabs, 290.0f, k_game_rows),
    PAGE(20007, "Advanced video", 290.0f, k_advanced_rows),
    PAGE(20028, "Sound options", 260.0f, k_sound_rows),
    PAGE(20029, "Sound apply confirmation", 260.0f, k_popup_rows),
    PAGE(20030, "Apply changes confirmation", 260.0f, k_popup_rows),
    PAGE(20032, "Cheats", 260.0f, k_cheats_rows),
    PAGE(20034, "Audio output", 280.0f, k_sound_output_rows),
};

#pragma clang diagnostic pop

/** The live node storage of one page. */
typedef struct OptBuilt {
    const OptPage *page;
    MwuiNode root;
    MwuiNode kids[OPT_MAX_ROWS + 1]; /* one slot for the tab strip */
    char vkey[OPT_MAX_ROWS][8];
} OptBuilt;

static OptBinding s_bind;
static bool s_bound;
static OptBuilt s_built[sizeof k_pages / sizeof k_pages[0]];
static int s_tab[sizeof k_pages / sizeof k_pages[0]];

int Options_Bind(const OptBinding *binding) {
    if (!binding || !binding->cvars || !binding->config)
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
 * Parses a decimal fraction and refuses trailing text.
 * @param text Cvar text.
 * @param out Receives the number.
 * @return True when the text is a number.
 */
static bool parse_fraction(const char *text, double *out) {
    char *end = nullptr;
    errno = 0;
    double number = strtod(text, &end);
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

int Options_RowValue(const OptRow *row, char *out, size_t capacity) {
    if (!row || !out || !capacity)
        return MOTECH_ERR_INVALID;
    out[0] = 0;
    if (row->kind == OPT_ROW_CHEAT) {
        if (!s_bound || !s_bind.cheat_is_on)
            return MOTECH_ERR_NOT_FOUND;
        snprintf(out, capacity, "%s", s_bind.cheat_is_on(row->target) ? "ON" : "OFF");
        return MOTECH_OK;
    }
    if (!row->cvar)
        return MOTECH_OK;
    const MoTechCvar *var = row_cvar(row);
    if (!var)
        return MOTECH_ERR_NOT_FOUND;
    if (row->kind == OPT_ROW_RANGE) {
        long number;
        if (!parse_whole(var->string, &number))
            return MOTECH_ERR_INVALID;
        snprintf(out, capacity, row->percent ? "%ld%%" : "%ld", number);
    } else if (row->kind == OPT_ROW_FRACTION) {
        double number;
        if (!parse_fraction(var->string, &number))
            return MOTECH_ERR_INVALID;
        snprintf(out, capacity, "%d%%", (int)(number * 100.0 + 0.5));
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

float Options_RowLevel(const OptRow *row) {
    const MoTechCvar *var = row_cvar(row);
    if (!var)
        return 0.0f;
    if (row->kind == OPT_ROW_FRACTION) {
        double number;
        return parse_fraction(var->string, &number) ? (float)number : 0.0f;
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

int Options_RowAdjust(const OptRow *row, int delta) {
    char text[OPT_VALUE_BYTES];
    if (!row || !s_bound)
        return MOTECH_ERR_INVALID;
    if (delta != -1 && delta != 1)
        return MOTECH_ERR_INVALID;
    if (row->kind == OPT_ROW_CHEAT) {
        if (!s_bind.cheat_is_on || !s_bind.cheat_set)
            return MOTECH_ERR_NOT_FOUND;
        s_bind.cheat_set(row->target, s_bind.cheat_is_on(row->target) ? 0 : 1);
        return MOTECH_OK;
    }
    const MoTechCvar *var = row_cvar(row);
    if (!var)
        return MOTECH_ERR_NOT_FOUND;
    if (row->kind == OPT_ROW_RANGE) {
        long number;
        if (!parse_whole(var->string, &number))
            return MOTECH_ERR_INVALID;
        number += (long)delta * row->step;
        number = number < row->min ? row->min : number > row->max ? row->max : number;
        snprintf(text, sizeof text, "%ld", number);
        return row_store(row, text);
    }
    if (row->kind == OPT_ROW_FRACTION) {
        double number;
        if (!parse_fraction(var->string, &number))
            return MOTECH_ERR_INVALID;
        number += delta * 0.1;
        number = number < 0.0 ? 0.0 : number > 1.0 ? 1.0 : number;
        snprintf(text, sizeof text, "%.1f", number);
        return row_store(row, text);
    }
    if (row->kind != OPT_ROW_TOGGLE && row->kind != OPT_ROW_CHOICE)
        return MOTECH_ERR_INVALID;
    int count = 0;
    while (row->labels[count])
        ++count;
    int index = choice_index(row, var->string);
    /* A choice cvar that holds no choice yet starts at its first label. */
    index = index < 0 ? 0 : (index + delta + count) % count;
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
        if (!s_bind.cheat_set)
            return MOTECH_ERR_NOT_FOUND;
        s_bind.cheat_set(row->target, level >= 0.5f ? 1 : 0);
        return MOTECH_OK;
    }
    if (row->kind != OPT_ROW_RANGE && row->kind != OPT_ROW_FRACTION && row->kind != OPT_ROW_TOGGLE &&
        row->kind != OPT_ROW_CHOICE)
        return MOTECH_ERR_INVALID;
    if (!row_cvar(row))
        return MOTECH_ERR_NOT_FOUND;
    if (row->kind == OPT_ROW_RANGE) {
        if (row->step <= 0 || row->max <= row->min)
            return MOTECH_ERR_INVALID;
        long number = row->min + (long)(level * (float)(row->max - row->min) / (float)row->step + 0.5f) * row->step;
        number = number > row->max ? row->max : number;
        snprintf(text, sizeof text, "%ld", number);
        return row_store(row, text);
    }
    if (row->kind == OPT_ROW_FRACTION) {
        snprintf(text, sizeof text, "%.1f", (double)(int)(level * 10.0f + 0.5f) / 10.0);
        return row_store(row, text);
    }
    int count = 0;
    while (row->labels[count])
        ++count;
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
    int written = 0;
    int first = 0;
    built->page = page;
    if (page->tab_count > 0) {
        built->kids[written++] = (MwuiNode){.kind = MWUI_TABS, .id = OPT_TAB_ID, .text_key = page->tabs[active_tab]};
    }
    for (int i = 0; i < page->count; ++i) {
        const OptRow *row = &page->rows[i];
        if (page->tab_count > 0 && row->section >= 0 && row->section != active_tab)
            continue;
        MwuiNode *node = &built->kids[written++];
        snprintf(built->vkey[i], sizeof built->vkey[i], "v%d", i);
        const char *words = Options_RowCaption(row);
        if (!words)
            return nullptr;
        *node = (MwuiNode){.id = i + 1, .text_key = words};
        switch (row->kind) {
        case OPT_ROW_LABEL:
            node->kind = MWUI_LABEL;
            node->id = 0;
            break;
        case OPT_ROW_RANGE:
        case OPT_ROW_FRACTION:
            node->kind = MWUI_SLIDER;
            node->value_key = built->vkey[i];
            break;
        case OPT_ROW_TOGGLE:
        case OPT_ROW_CHOICE:
        case OPT_ROW_CHEAT:
            node->kind = MWUI_CHOICE;
            node->value_key = built->vkey[i];
            break;
        default:
            node->kind = MWUI_BUTTON;
            break;
        }
        if (!first && node->id)
            first = node->id;
    }
    built->root = (MwuiNode){.kind = MWUI_PANEL, .min_w = page->min_w, .children = built->kids, .child_count = written};
    if (focus_id)
        *focus_id = first ? first : (page->tab_count > 0 ? OPT_TAB_ID : 0);
    return &built->root;
}
