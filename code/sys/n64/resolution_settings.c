/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "resolution_settings.h"
#include "frame.h"
#include "gfx/n64c_world_scale.h"
#include "ui/n64c_menu.h"
#include "core/n64c_ranges.h"
#include <limits.h>
#include <stdio.h>
#include <string.h>

static const char *const names[] = {
    "r_windowWidth", "r_windowHeight", "r_fullscreen", "r_renderScale", CL_WIDESCREEN
};
/* The display fields, in the order of names. */
enum { FIELD_WIDTH, FIELD_HEIGHT, FIELD_FULLSCREEN, FIELD_RENDER_SCALE, FIELD_WIDESCREEN, DISPLAY_FIELDS };
_Static_assert(DISPLAY_FIELDS == sizeof names / sizeof names[0], "a name for each display field");
#if RAGE_NATIVE_SETTINGS
static const int minimum[DISPLAY_FIELDS] = {[FIELD_WIDTH] = 1, [FIELD_HEIGHT] = 1, [FIELD_FULLSCREEN] = N64C_WIN_WINDOWED,
                                            [FIELD_RENDER_SCALE] = 0, [FIELD_WIDESCREEN] = 0};
static const int maximum[DISPLAY_FIELDS] = {[FIELD_WIDTH] = INT_MAX, [FIELD_HEIGHT] = INT_MAX,
                                            [FIELD_FULLSCREEN] = N64C_WIN_FULLSCREEN,
                                            [FIELD_RENDER_SCALE] = N64C_RANGE_RENDER_SCALE_MAX, [FIELD_WIDESCREEN] = 1};
#else
static const int minimum[DISPLAY_FIELDS] = {[FIELD_WIDTH] = 1, [FIELD_HEIGHT] = 1, [FIELD_FULLSCREEN] = N64C_WIN_WINDOWED,
                                            [FIELD_RENDER_SCALE] = 25, [FIELD_WIDESCREEN] = 0};
static const int maximum[DISPLAY_FIELDS] = {[FIELD_WIDTH] = INT_MAX, [FIELD_HEIGHT] = INT_MAX,
                                            [FIELD_FULLSCREEN] = N64C_WIN_FULLSCREEN,
                                            [FIELD_RENDER_SCALE] = 100, [FIELD_WIDESCREEN] = 1};
#endif

/* Decimal integers only: no whitespace, signs, trailing text, NaN or overflow. */
static bool integer(const char *text, size_t field, int *result) {
    if (!text || !*text)
        return false;
    int value = 0;
    for (const char *p = text; *p; ++p) {
        if (*p < '0' || *p > '9' || value > (maximum[field] - (*p - '0')) / 10)
            return false;
        value = value * 10 + (*p - '0');
    }
    if (value < minimum[field] || value > maximum[field])
        return false;
#if RAGE_NATIVE_SETTINGS
    /* An older profile may hold 25 or 0 (Original): it loads as the nearest choice. */
    if (field == FIELD_RENDER_SCALE && !n64c_world_scale_valid(value) && !n64c_world_scale_legacy(value))
        return false;
    if (field == FIELD_RENDER_SCALE)
        value = n64c_world_scale_migrate(value);
#endif
    *result = value;
    return true;
}

bool CL_ResolutionValidate(const char *name, const char *value) {
    if (!name)
        return false;
    for (size_t i = 0; i < DISPLAY_FIELDS; ++i)
        if (!strcmp(name, names[i])) {
            int parsed;
            return integer(value, i, &parsed);
        }
    return true;
}
static bool validate_cvar(void *context, const char *value) {
    return CL_ResolutionValidate(context, value);
}

static bool valid(const CL_Resolution *value) {
    if (!value)
        return false;
    const int fields[] = {value->width, value->height, value->fullscreen, value->render_scale, value->widescreen};
    for (size_t i = 0; i < DISPLAY_FIELDS; ++i)
        if (fields[i] < minimum[i] || fields[i] > maximum[i])
            return false;
#if RAGE_NATIVE_SETTINGS
    return n64c_world_scale_valid(value->render_scale);
#else
    return true;
#endif
}

/* Mode is a semantic choice; drawable dimensions and scale are host readbacks. */
static bool realized(const CL_Resolution *requested, const CL_Resolution *effective) {
    return valid(effective) && effective->fullscreen == requested->fullscreen &&
           effective->widescreen == requested->widescreen;
}

static bool restored_display(const CL_Resolution *prior, const CL_Resolution *actual) {
    return realized(prior, actual) && actual->render_scale == prior->render_scale &&
           (prior->fullscreen != N64C_WIN_WINDOWED ||
            (actual->width == prior->width && actual->height == prior->height));
}

bool CL_ResolutionNativeApply(void *context, const CL_Resolution *requested,
                              CL_Resolution *effective, char *error, size_t capacity) {
    (void)context;
    if (!valid(requested) || !effective) {
        snprintf(error, capacity, "resolution: invalid native display request");
        return false;
    }
    const N64cDisplaySettings native = {.width = (u32)requested->width,
        .height = (u32)requested->height, .fullscreen = requested->fullscreen,
        .render_scale = requested->render_scale, .widescreen = requested->widescreen};
    N64cDisplaySettings actual = {0};
    if (!n64c_display_apply(&native, &actual, error, capacity))
        return false;
    /* A successful host call changed the window. Invalid readback must reach the
     * controller as success so it restores the prior display rather than assuming
     * the failed-call contract (unchanged window). */
    *effective = (CL_Resolution){actual.width <= INT_MAX ? (int)actual.width : 0,
        actual.height <= INT_MAX ? (int)actual.height : 0,
        actual.fullscreen, actual.render_scale, actual.widescreen};
    return true;
}

static void failure(CL_ResolutionSettings *settings, const char *message) {
    snprintf(settings->error, sizeof settings->error, "%s", message);
    Com_Print(settings->common, settings->error);
}

static void archive(CL_ResolutionSettings *settings, const CL_Resolution *value) {
    const int fields[] = {value->width, value->height, value->fullscreen, value->render_scale, value->widescreen};
    for (size_t i = 0; i < DISPLAY_FIELDS; ++i) {
        char text[16];
        snprintf(text, sizeof text, "%d", fields[i]);
        (void)Com_CvarSet(&settings->common->cvars, names[i], text);
    }
}

bool CL_ResolutionRead(CL_ResolutionSettings *settings, CL_Resolution *requested) {
    int fields[DISPLAY_FIELDS];
    for (size_t i = 0; i < DISPLAY_FIELDS; ++i) {
        const Com_Cvar *var = Com_CvarFind(&settings->common->cvars, names[i]);
        if (!var || !integer(var->value, i, &fields[i])) {
            char error[COM_COMMAND_TEXT];
            snprintf(error, sizeof error, "resolution: %s requires an integer %d..%d; display unchanged",
                     names[i], minimum[i], maximum[i]);
            failure(settings, error);
            if (settings->working_valid)
                archive(settings, &settings->working);
            return false;
        }
    }
    *requested = (CL_Resolution){fields[0], fields[1], fields[2], fields[3], fields[4]};
    return true;
}

bool CL_ResolutionConfirm(CL_ResolutionSettings *settings, const CL_Resolution *effective) {
    if (!valid(effective)) {
        settings->working_valid = false;
        failure(settings, "resolution: invalid startup display; actual working state unknown");
        return false;
    }
    settings->working = *effective;
    settings->working_valid = true;
    settings->error[0] = '\0';
    return true;
}

bool CL_ResolutionApply(CL_ResolutionSettings *settings, const CL_Resolution *requested) {
    if (!settings->working_valid) {
        failure(settings, "resolution: actual working display is unconfirmed; confirm before applying or saving");
        return false;
    }
    CL_Resolution candidate;
    if (requested) {
        if (!valid(requested)) {
            failure(settings, "resolution: requested settings outside accepted ranges; display unchanged");
            archive(settings, &settings->working);
            return false;
        }
        candidate = *requested;
    } else if (!CL_ResolutionRead(settings, &candidate)) {
        return false;
    }
    CL_Resolution effective = {0};
    char error[COM_COMMAND_TEXT] = "window owner did not provide an apply callback";
    if (!settings->apply ||
        !settings->apply(settings->context, &candidate, &effective, error, sizeof error)) {
        error[sizeof error - 1] = '\0';
        failure(settings, error);
        archive(settings, &settings->working);
        return false;
    }
    const bool supported = realized(&candidate, &effective);
    if (supported)
        archive(settings, &effective);
    if (!supported || !Com_WriteConfig(settings->common, COM_CONFIG)) {
        /* Preferences remain the last confirmed values even if the host cannot
         * restore its display. A later writeconfig/quit must not save the rejected
         * candidate merely because display knowledge has been invalidated. */
        archive(settings, &settings->working);
        CL_Resolution restored = {0};
        if (!settings->apply(settings->context, &settings->working, &restored, error, sizeof error) ||
            !restored_display(&settings->working, &restored)) {
            settings->working_valid = false;
            failure(settings, "resolution: unrecoverable rollback failure; actual display unknown; do not save");
            return false;
        }
        settings->working = restored;
        archive(settings, &restored);
        failure(settings, supported
            ? "resolution: archive save failed; display and preferences restored"
            : "resolution: host reported unsupported effective settings; display restored");
        return false;
    }
    settings->working = effective;
    settings->error[0] = '\0';
    char message[COM_COMMAND_TEXT];
    snprintf(message, sizeof message, "resolution: applied window=%dx%d fullscreen=%d renderScale=%d",
             effective.width, effective.height, effective.fullscreen, effective.render_scale);
    Com_Print(settings->common, message);
    return true;
}

static void apply_command(void *context, const Com_Command *command) {
    CL_ResolutionSettings *settings = context;
    if (command->argc != 1) {
        Com_Print(settings->common, "vid_apply: takes no arguments");
        return;
    }
    (void)CL_ResolutionApply(settings, NULL);
}

bool CL_ResolutionInit(CL_ResolutionSettings *settings, Com_Context *common,
                       CL_ResolutionApplyFn apply, void *context) {
    *settings = (CL_ResolutionSettings){.common = common,
                                        .apply = apply, .context = context};
#if RAGE_NATIVE_SETTINGS
    static const char *const defaults[] = {"640", "480", "2", "100", "1"};
#else
    static const char *const defaults[] = {"640", "480", "0", "100", "1"};
#endif
    for (size_t i = 0; i < DISPLAY_FIELDS; ++i) {
        Com_Cvar *var = Com_CvarRegister(&common->cvars, names[i], defaults[i], COM_CVAR_ARCHIVE);
        if (!var || (var->flags & COM_CVAR_READONLY) ||
            !Com_CvarSetValidator(&common->cvars, names[i], validate_cvar, (void *)names[i]))
            return false;
        var->flags |= COM_CVAR_ARCHIVE;
    }
    return Com_CommandRegister(&common->commands, "vid_apply", apply_command, settings);
}
