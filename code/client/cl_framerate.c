/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cl_framerate.h"
#include "qcommon/com_format.h"
#include "qcommon/com_opaque.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool parse_unlock(const char *text, int *unlock) {
    if (!text)
        return false;
    if (strcmp(text, "0") != 0 && strcmp(text, "1") != 0)
        return false;
    *unlock = text[0] - '0';
    return true;
}

static bool validate_unlock(void *context, const char *value) {
    (void)context;
    int unlock;
    return parse_unlock(value, &unlock);
}

bool CL_FramerateRead(const MoTechCvarRegistry *cvars, int *unlock) {
    const MoTechCvar *var = motech_cvar_find(cvars, CL_FPS_UNLOCK);
    return var && unlock && parse_unlock(var->string, unlock);
}

static bool read_option(const char *name, const char *value, CL_Presentation *p) {
    if (strcmp(name, CL_VSYNC) == 0)
        return parse_unlock(value, &p->vsync);
    if (strcmp(name, CL_VRR) == 0)
        return parse_unlock(value, &p->vrr);
    if (!value || !*value || strcmp(name, CL_FPS_CAP) != 0)
        return false;
    const bool automatic = strcmp(value, "auto") == 0;
    if (automatic || strcmp(value, "max") == 0 || strcmp(value, "0") == 0) {
        p->cap_policy = automatic ? CL_CAP_AUTO : CL_CAP_MAX;
        p->cap_hz = 0;
        return true;
    }
    if (value[strspn(value, "0123456789")])
        return false;
    const unsigned long hz = strtoul(value, nullptr, 10);
    if (hz < CL_CAP_HZ_MIN || hz > CL_CAP_HZ_MAX)
        return false;
    p->cap_policy = CL_CAP_FIXED;
    p->cap_hz = (uint32_t)hz;
    return true;
}

static bool validate_option(void *context, const char *value) {
    CL_Presentation presentation = {0};
    return read_option(context, value, &presentation);
}

bool CL_FramerateInitDisplay(MoTechCvarRegistry *cvars) {
    static const char *const names[] = {CL_FPS_CAP, CL_VSYNC, CL_VRR};
    static const char *const defaults[] = {"max", "1", "0"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        const MoTechCvar *var = motech_cvar_register(cvars, names[i], defaults[i], MOTECH_CVAR_ARCHIVE);
        if (!var || (var->flags & MOTECH_CVAR_READONLY) ||
            motech_cvar_set_validator(cvars, names[i], validate_option, Com_Opaque(names[i])) < 0)
            return false;
    }
    return true;
}

bool CL_FramerateReadDisplay(const MoTechCvarRegistry *cvars, CL_Presentation *presentation) {
    const MoTechCvar *cap = motech_cvar_find(cvars, CL_FPS_CAP);
    const MoTechCvar *vsync = motech_cvar_find(cvars, CL_VSYNC);
    const MoTechCvar *vrr = motech_cvar_find(cvars, CL_VRR);
    CL_Presentation out = {0};
    const bool found = cap && vsync && vrr;
    if (!presentation || !found || !CL_FramerateRead(cvars, &out.unlock))
        return false;
    if (!read_option(CL_FPS_CAP, cap->string, &out) ||
        !read_option(CL_VSYNC, vsync->string, &out) ||
        !read_option(CL_VRR, vrr->string, &out))
        return false;
    *presentation = out;
    return true;
}

bool CL_FramerateFormatCap(const CL_Presentation *p, char *value, size_t capacity) {
    if (!p || !value || capacity == 0)
        return false;
    int length = -1;
    if (p->cap_policy == CL_CAP_AUTO || p->cap_policy == CL_CAP_MAX)
        length = snprintf(value, capacity, "%s", p->cap_policy == CL_CAP_MAX ? "max" : "auto");
    else if (p->cap_policy == CL_CAP_FIXED && p->cap_hz >= CL_CAP_HZ_MIN && p->cap_hz <= CL_CAP_HZ_MAX)
        length = snprintf(value, capacity, "%" PRIu32, p->cap_hz);
    if (length >= 0 && (size_t)length < capacity)
        return true;
    value[0] = '\0';
    return false;
}

static CL_FramerateResult refuse(CL_FramerateSettings *settings, CL_FramerateResult result,
                                 const char *message) {
    settings->result = result;
    Com_Text(settings->error, sizeof(settings->error), "%s", message);
    return result;
}

static void restore_archive(CL_FramerateSettings *settings) {
    /* Init guarantees this writable entry exists throughout the borrowed lifetime. */
    (void)motech_cvar_set_force(settings->cvars, CL_FPS_UNLOCK, settings->committed);
}

static CL_FramerateResult restore_native(CL_FramerateSettings *settings,
                                         CL_FramerateResult failure, const char *reason) {
    int effective = -1;
    char error[CL_FRAMERATE_MESSAGE] = {0};
    bool restored = settings->apply(settings->context, settings->effective, &effective,
                                    error, sizeof(error));
    restore_archive(settings);
    if (!restored || effective != settings->effective) {
        settings->effective_known = false;
        return refuse(settings, CL_FPS_ROLLBACK_FAILED,
                      "fps: unrecoverable presentation rollback failure; effective unlock unknown");
    }
    return refuse(settings, failure, reason);
}

CL_FramerateResult CL_FramerateApply(CL_FramerateSettings *settings, const int *menu_unlock) {
    int requested;
    if (!settings->effective_known)
        return refuse(settings, CL_FPS_ROLLBACK_FAILED,
                      "fps: effective unlock unknown; display readback required");
    if (menu_unlock) {
        requested = *menu_unlock;
    } else if (!CL_FramerateRead(settings->cvars, &requested)) {
        restore_archive(settings);
        return refuse(settings, CL_FPS_INVALID, "fps: r_fpsUnlock requires exactly 0 or 1");
    }
    if (requested != 0 && requested != 1) {
        restore_archive(settings);
        return refuse(settings, CL_FPS_INVALID, "fps: r_fpsUnlock requires exactly 0 or 1");
    }
    if (!settings->apply || !settings->save) {
        restore_archive(settings);
        return refuse(settings, CL_FPS_UNSUPPORTED,
                      "fps: runtime presentation and archive hooks are required");
    }
    int effective = -1;
    char error[CL_FRAMERATE_MESSAGE] = {0};
    bool applied = settings->apply(settings->context, requested, &effective, error, sizeof(error));
    error[sizeof(error) - 1] = '\0';
    if (!applied) {
        restore_archive(settings);
        return refuse(settings, CL_FPS_APPLY_FAILED, error[0] ? error : "fps: presentation refused");
    }
    if (effective != 0 && effective != 1)
        return restore_native(settings, CL_FPS_APPLY_FAILED, "fps: invalid effective unlock");
    (void)motech_cvar_set_force(settings->cvars, CL_FPS_UNLOCK, effective ? "1" : "0");
    error[0] = '\0';
    bool saved = settings->save(settings->context, settings->config, error, sizeof(error));
    error[sizeof(error) - 1] = '\0';
    if (!saved)
        return restore_native(settings, CL_FPS_SAVE_FAILED,
                              error[0] ? error : "fps: archive save refused");
    settings->effective = effective;
    Com_Text(settings->committed, sizeof(settings->committed), "%d", effective);
    settings->error[0] = '\0';
    settings->result = CL_FPS_OK;
    return CL_FPS_OK;
}

static void settings_command(MoTechConsole *console, void *context, int argc, const char *const *argv) {
    (void)argv;
    CL_FramerateSettings *settings = context;
    if (argc != 1) {
        (void)refuse(settings, CL_FPS_INVALID, "fps_settings: no arguments expected");
        motech_console_print(console, settings->error);
        return;
    }
    const MoTechCvar *var = motech_cvar_find(settings->cvars, CL_FPS_UNLOCK);
    char line[CL_FRAMERATE_MESSAGE];
    const MoTechCvar *cap = motech_cvar_find(settings->cvars, CL_FPS_CAP);
    const MoTechCvar *vsync = motech_cvar_find(settings->cvars, CL_VSYNC);
    const char *effective = "unknown";
    if (settings->effective_known)
        effective = settings->effective ? "1" : "0";
    const char *unlock_text = var ? var->string : "unsupported";
    const char *cap_text = cap ? cap->string : "unsupported";
    const char *vsync_text = vsync ? vsync->string : "unsupported";
    Com_Text(line, sizeof(line), "fps: requested unlock=%s effective unlock=%s cap=%.16s vsync=%.16s",
             unlock_text, effective, cap_text, vsync_text);
    motech_console_print(console, line);
}

static bool names_display_option(const char *word) {
    return strcmp(word, "cap") == 0 || strcmp(word, "vsync") == 0;
}

static void apply_command(MoTechConsole *console, void *context, int argc, const char *const *argv) {
    CL_FramerateSettings *settings = context;
    if (argc >= 2 && names_display_option(argv[1])) {
        (void)refuse(settings, CL_FPS_UNSUPPORTED, "fps: renderer has no public cap/vsync apply or readback");
    } else if (argc != 1) {
        (void)refuse(settings, CL_FPS_INVALID, "fps_apply: no arguments expected; set r_fpsUnlock then apply");
    } else {
        (void)CL_FramerateApply(settings, nullptr);
    }
    motech_console_print(console, settings->result == CL_FPS_OK ? "fps: applied and archived" : settings->error);
}

/* The value the setting starts with: that of the command line, else the archived one, else what the game shows now. */
static char initial_unlock(const int *cl_unlock, const MoTechCvar *old, int observed_unlock) {
    if (cl_unlock)
        return *cl_unlock ? '1' : '0';
    if (old)
        return old->string[0];
    return observed_unlock ? '1' : '0';
}

/* True for a cvar that may take the setting: none yet, or a writable one with a sound value. */
static bool unlock_usable(const MoTechCvar *old) {
    if (!old)
        return true;
    int requested;
    return !(old->flags & MOTECH_CVAR_READONLY) && parse_unlock(old->string, &requested);
}

static bool is_switch(int value) { return value == 0 || value == 1; }

bool CL_FramerateInit(CL_FramerateSettings *settings, MoTechEngine *engine,
                      int observed_unlock, const int *cl_unlock, CL_FramerateApplyFn apply,
                      CL_FramerateSaveFn save, void *context) {
    if (!settings || !engine || !is_switch(observed_unlock))
        return false;
    if (cl_unlock && !is_switch(*cl_unlock))
        return false;
    MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    MoTechConsole *console = motech_engine_console(engine);
    const MoTechCvar *old = motech_cvar_find(cvars, CL_FPS_UNLOCK);
    if (!unlock_usable(old))
        return false;
    if (motech_console_has_command(console, "fps_apply") || motech_console_has_command(console, "fps_settings"))
        return false;
    char selected[2] = {initial_unlock(cl_unlock, old, observed_unlock), '\0'};
    const MoTechCvar *var = motech_cvar_register(cvars, CL_FPS_UNLOCK, selected, MOTECH_CVAR_ARCHIVE);
    if (!var || motech_cvar_set_validator(cvars, CL_FPS_UNLOCK, validate_unlock, nullptr) < 0)
        return false;
    (void)motech_cvar_set_force(cvars, CL_FPS_UNLOCK, selected);
    *settings = (CL_FramerateSettings){.cvars = cvars, .console = console, .config = motech_engine_config(engine),
                                      .apply = apply, .save = save,
                                      .context = context, .effective = observed_unlock,
                                      .effective_known = true};
    Com_Text(settings->committed, sizeof(settings->committed), "%s", var->string);
    if (motech_console_register(console, "fps_apply", apply_command, settings, "applies r_fpsUnlock and saves config.cfg") != MOTECH_OK)
        return false;
    if (motech_console_register(console, "fps_settings", settings_command, settings, "prints the frame rate settings") != MOTECH_OK) {
        (void)motech_console_unregister(console, "fps_apply");
        return false;
    }
    return true;
}
