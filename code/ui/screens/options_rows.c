/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The thirteen options page tables and the one builder and adjuster that serve them.
 */
#include "ui/screens/options_rows.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/audio.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"

/* Shared choice labels. */
static const char *const k_onoff[] = {"OFF", "ON", nullptr};
static const char *const k_blood[] = {"RED", "GREEN", "NONE", nullptr};
static const char *const k_two_player[] = {"SIDE BY SIDE", "STACKED", nullptr};
static const char *const k_three_player[] = {"QUARTERS", "THIRDS", nullptr};
static const char *const k_window[] = {"WINDOWED", "BORDERLESS", "FULLSCREEN", nullptr};
static const char *const k_aspect[] = {"AUTO", "4:3", "16:9", "16:10", "21:9", nullptr};
static const char *const k_filter[] = {"NEAREST", "LINEAR", "SMOOTH", nullptr};
static const char *const k_lighting[] = {"OFF", "VERTEX", "FULL", nullptr};
static const char *const k_shadow[] = {"OFF", "LOW", "MEDIUM", "HIGH", nullptr};
static const char *const k_weapons[] = {"ORIGINAL", "ENHANCED", "REMASTERED", nullptr};
static const char *const k_channels[] = {"AUTO", "MONO", "STEREO", "5.1", "7.1", nullptr};
static const char *const k_channel_values[] = {"auto", "mono", "stereo", "5.1", "7.1", nullptr};
static const char *const k_spatial[] = {"OFF", "HRTF", "SURROUND", nullptr};
static const char *const k_spatial_values[] = {"off", "hrtf", "surround", nullptr};

#define LABEL(text) {.kind = OPT_ROW_LABEL, .caption = (text)}
#define OPT_TOGGLE(text, name) {.kind = OPT_ROW_TOGGLE, .caption = (text), .cvar = (name), .labels = k_onoff}
#define OPT_RANGE(text, name, lo, hi, by) \
    {.kind = OPT_ROW_RANGE, .caption = (text), .cvar = (name), .min = (lo), .max = (hi), .step = (by)}
#define FRACTION(text, name) {.kind = OPT_ROW_FRACTION, .caption = (text), .cvar = (name)}
#define OPT_CHOICE(text, name, list) {.kind = OPT_ROW_CHOICE, .caption = (text), .cvar = (name), .labels = (list)}
#define CHOICE_TEXT(text, name, list, texts) \
    {.kind = OPT_ROW_CHOICE, .caption = (text), .cvar = (name), .labels = (list), .values = (texts)}
#define CHEAT(text, index) {.kind = OPT_ROW_CHEAT, .caption = (text), .target = (index), .labels = k_onoff}
#define LINK(text, owner) {.kind = OPT_ROW_LINK, .caption = (text), .target = (owner)}
#define SAVE(text) {.kind = OPT_ROW_SAVE, .caption = (text)}
#define BACK {.kind = OPT_ROW_BACK, .caption = "BACK"}

static const OptRow k_archive_rows[] = {
    OPT_CHOICE("BLOOD COLOR", "g_bloodColor", k_blood),
    OPT_CHOICE("TWO PLAYER SCREEN", "g_twoPlayerLayout", k_two_player),
    OPT_RANGE("GAMMA", "r_brightness", 0, 100, 5),
    OPT_TOGGLE("EXPANSION PAK", SYS_CVAR_EXPANSION_PAK),
    BACK,
};
static const OptRow k_volume_rows[] = {
    FRACTION("EFFECTS", MOTECH_CVAR_S_VOLUME),
    FRACTION("MUSIC", MOTECH_CVAR_S_MUSICVOLUME),
    BACK,
};
static const OptRow k_popup_rows[] = {
    FRACTION("EFFECTS", MOTECH_CVAR_S_VOLUME),
    FRACTION("MUSIC", MOTECH_CVAR_S_MUSICVOLUME),
    SAVE("APPLY"),
    BACK,
};
static const OptRow k_cheat_rows[] = {
    CHEAT("CHEAT ONE", 0),
    CHEAT("CHEAT TWO", 1),
    CHEAT("CHEAT THREE", 2),
    CHEAT("CHEAT FOUR", 3),
    BACK,
};
static const OptRow k_options_rows[] = {
    LINK("VIDEO", 20002),
    LINK("SOUND", 20028),
    LINK("PLAYER OPTIONS", 20004),
    LINK("GAME", 20005),
    LINK("CHEATS", 20032),
    LINK("CREDITS", 20033),
    BACK,
};
static const OptRow k_video_rows[] = {
    OPT_CHOICE("WINDOW MODE", SYS_CVAR_FULLSCREEN, k_window),
    OPT_RANGE("RENDER SCALE", SYS_CVAR_RENDER_SCALE, 1, 200, 5),
    OPT_CHOICE("ASPECT RATIO", SYS_CVAR_ASPECT_RATIO, k_aspect),
    OPT_TOGGLE("FRAME INTERPOLATION", SYS_CVAR_FPS_UNLOCK),
    OPT_TOGGLE("VSYNC", SYS_CVAR_VSYNC),
    OPT_TOGGLE("VARIABLE REFRESH", SYS_CVAR_VRR),
    OPT_RANGE("BRIGHTNESS", "r_brightness", 0, 100, 5),
    OPT_RANGE("ANTIALIASING", "r_msaa", 0, 8, 2),
    LINK("ADVANCED VIDEO", 20007),
    BACK,
};
static const OptRow k_game_rows[] = {
    OPT_TOGGLE("SKIP INTRO", "g_skipIntro"),
    OPT_TOGGLE("FLYOVER RUN", "g_flyoverRun"),
    OPT_TOGGLE("FRAG TAG BUG", "g_fragTagBug"),
    OPT_TOGGLE("CENSORED MODELS", "g_censoredModels"),
    OPT_CHOICE("WEAPON MODELS", "g_weaponModels", k_weapons),
    OPT_CHOICE("THREE PLAYER LAYOUT", "g_threePlayerLayout", k_three_player),
    OPT_TOGGLE("ENHANCED MENUS", "ui_enhancedMenus"),
    BACK,
};
static const OptRow k_advanced_rows[] = {
    OPT_CHOICE("TEXTURE FILTER", "r_textureFilter", k_filter),
    OPT_TOGGLE("DYNAMIC LIGHTING", "r_dynamicLighting"),
    OPT_CHOICE("LIGHTING MODE", "r_lightingMode", k_lighting),
    OPT_CHOICE("SHADOW QUALITY", "r_shadowQuality", k_shadow),
    OPT_TOGGLE("SHOW FPS", "r_showFps"),
    OPT_TOGGLE("HUD CORNERS", "r_hudCorners"),
    OPT_TOGGLE("SMOOTH MENU FILTER", "ui_smoothFilter"),
    LABEL("ENHANCED OPTIONS"),
    {.kind = OPT_ROW_TOGGLE, .caption = "THREADED PRESENT (EXPERIMENTAL)", .cvar = SYS_CVAR_SMP,
     .labels = k_onoff, .experimental = true},
    BACK,
};
static const OptRow k_sound_rows[] = {
    FRACTION("EFFECTS", MOTECH_CVAR_S_VOLUME),
    FRACTION("MUSIC", MOTECH_CVAR_S_MUSICVOLUME),
    CHOICE_TEXT("SPEAKERS", SYS_CVAR_AUDIO_CHANNELS, k_channels, k_channel_values),
    CHOICE_TEXT("SPATIAL", SYS_CVAR_AUDIO_SPATIAL, k_spatial, k_spatial_values),
    BACK,
};
static const OptRow k_cheats_rows[] = {
    CHEAT("CHEAT ONE", 0),
    CHEAT("CHEAT TWO", 1),
    CHEAT("CHEAT THREE", 2),
    CHEAT("CHEAT FOUR", 3),
    OPT_TOGGLE("ENABLE ALL CHEATS", "g_enableAllCheats"),
    OPT_TOGGLE("ENABLE ALL UNLOCKS", "g_enableAllUnlocks"),
    LINK("CREDITS", 20033),
    BACK,
};
static const OptRow k_credits_rows[] = {
    LABEL("MONKEYWARS"),
    LABEL("BUILT ON MOTECH"),
    BACK,
};

#define PAGE(id, label, title, rows) {id, label, title, rows, (int)(sizeof(rows) / sizeof((rows)[0]))}

static const OptPage k_pages[] = {
    PAGE(4, "Archive options", "OPTIONS", k_archive_rows),
    PAGE(6, "Volume options", "VOLUME", k_volume_rows),
    PAGE(13, "Volume sliders", "VOLUME", k_popup_rows),
    PAGE(28, "Cheats archive", "CHEATS", k_cheat_rows),
    PAGE(20001, "Options", "OPTIONS", k_options_rows),
    PAGE(20002, "Video options", "VIDEO", k_video_rows),
    PAGE(20005, "Game options", "GAME", k_game_rows),
    PAGE(20007, "Advanced video", "ADVANCED VIDEO", k_advanced_rows),
    PAGE(20028, "Sound options", "SOUND", k_sound_rows),
    PAGE(20029, "Sound apply confirmation", "APPLY SOUND CHANGES", k_popup_rows),
    PAGE(20030, "Apply changes confirmation", "APPLY CHANGES", k_popup_rows),
    PAGE(20032, "Cheats", "CHEATS", k_cheats_rows),
    PAGE(20033, "Credits", "CREDITS", k_credits_rows),
};

/** The live node storage of one page. */
typedef struct OptBuilt {
    const OptPage *page;
    MwuiNode root;
    MwuiNode kids[OPT_MAX_ROWS + 1];
    char vkey[OPT_MAX_ROWS][8];
} OptBuilt;

static OptBinding s_bind;
static bool s_bound;
static OptBuilt s_built[sizeof k_pages / sizeof k_pages[0]];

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
        snprintf(out, capacity, "%ld", number);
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

int Options_Save(void) {
    if (!s_bound)
        return MOTECH_ERR_INVALID;
    return motech_config_save(s_bind.config, SYS_CONFIG_FILE);
}

const MwuiNode *Options_PageBuild(const OptPage *page, int *focus_id) {
    if (!page || page->count > OPT_MAX_ROWS)
        return nullptr;
    OptBuilt *built = &s_built[page - k_pages];
    int first = 0;
    built->page = page;
    built->kids[0] = (MwuiNode){.kind = MWUI_LABEL, .text_key = page->title};
    for (int i = 0; i < page->count; ++i) {
        const OptRow *row = &page->rows[i];
        MwuiNode *node = &built->kids[i + 1];
        snprintf(built->vkey[i], sizeof built->vkey[i], "v%d", i);
        *node = (MwuiNode){.id = i + 1, .text_key = row->caption};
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
    built->root = (MwuiNode){.kind = MWUI_PANEL, .children = built->kids, .child_count = page->count + 1};
    if (focus_id)
        *focus_id = first;
    return &built->root;
}
