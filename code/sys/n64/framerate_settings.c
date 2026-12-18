/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "framerate_settings.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool parse_unlock(const char *text, int *unlock) {
    if (!text || (strcmp(text, "0") && strcmp(text, "1")))
        return false;
    *unlock = text[0] - '0';
    return true;
}

static bool validate_unlock(void *context, const char *value) {
    (void)context;
    int unlock;
    return parse_unlock(value, &unlock);
}

bool CL_FramerateRead(const Com_Cvars *vars, int *unlock) {
    const Com_Cvar *var = Com_CvarFind(vars, CL_FPS_UNLOCK);
    return var && unlock && parse_unlock(var->value, unlock);
}

static bool read_option(const char *name, const char *value, N64cPresentationSettings *p) {
    if (!strcmp(name, CL_VSYNC))
        return parse_unlock(value, &p->vsync);
    if (!strcmp(name, CL_VRR))
        return parse_unlock(value, &p->vrr);
    if (!value || !*value || strcmp(name, CL_FPS_CAP))
        return false;
    if (!strcmp(value, "auto") || !strcmp(value, "max")) {
        p->cap_policy = !strcmp(value, "auto") ? N64C_CAP_AUTO : N64C_CAP_MAX;
        p->cap_hz = 0;
        return true;
    }
    if (value[strspn(value, "0123456789")])
        return false;
    const unsigned long hz = strtoul(value, NULL, 10);
    if (hz < N64C_CAP_HZ_MIN || hz > N64C_CAP_HZ_MAX)
        return false;
    p->cap_policy = N64C_CAP_FIXED;
    p->cap_hz = (u32)hz;
    return true;
}

static bool validate_option(void *context, const char *value) {
    N64cPresentationSettings presentation = {0};
    return read_option(context, value, &presentation);
}

bool CL_FramerateInitDisplay(Com_Cvars *vars) {
    const char *names[] = {CL_FPS_CAP, CL_VSYNC, CL_VRR};
    const char *defaults[] = {"auto", "1", "0"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        Com_Cvar *var = Com_CvarRegister(vars, names[i], defaults[i], COM_CVAR_ARCHIVE);
        if (!var || (var->flags & COM_CVAR_READONLY) ||
            !Com_CvarSetValidator(vars, names[i], validate_option, (void *)names[i]))
            return false;
        var->flags |= COM_CVAR_ARCHIVE;
    }
    return true;
}

bool CL_FramerateReadDisplay(const Com_Cvars *vars, N64cPresentationSettings *presentation) {
    const Com_Cvar *cap = Com_CvarFind(vars, CL_FPS_CAP);
    const Com_Cvar *vsync = Com_CvarFind(vars, CL_VSYNC);
    const Com_Cvar *vrr = Com_CvarFind(vars, CL_VRR);
    N64cPresentationSettings out = {0};
    if (!cap || !vsync || !vrr || !CL_FramerateRead(vars, &out.unlock) ||
        !read_option(CL_FPS_CAP, cap->value, &out) ||
        !read_option(CL_VSYNC, vsync->value, &out) ||
        !read_option(CL_VRR, vrr->value, &out))
        return false;
    *presentation = out;
    return true;
}

void CL_FramerateFormatCap(const N64cPresentationSettings *p, char *value, size_t capacity) {
    if (p->cap_policy == N64C_CAP_FIXED)
        snprintf(value, capacity, "%u", p->cap_hz);
    else
        snprintf(value, capacity, "%s", p->cap_policy == N64C_CAP_MAX ? "max" : "auto");
}

static CL_FramerateResult refuse(CL_FramerateSettings *settings, CL_FramerateResult result,
                                 const char *message) {
    settings->result = result;
    snprintf(settings->error, sizeof(settings->error), "%s", message);
    return result;
}

static void restore_archive(CL_FramerateSettings *settings) {
    /* Init guarantees this writable entry exists throughout the borrowed lifetime. */
    (void)Com_CvarSet(&settings->common->cvars, CL_FPS_UNLOCK, settings->committed);
}

static CL_FramerateResult restore_native(CL_FramerateSettings *settings,
                                         CL_FramerateResult failure, const char *reason) {
    int effective = -1;
    char error[COM_COMMAND_TEXT] = {0};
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
                      "fps: effective unlock unknown; native readback required");
    if (menu_unlock) {
        requested = *menu_unlock;
    } else if (!CL_FramerateRead(&settings->common->cvars, &requested)) {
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
                      "fps: runtime presentation and atomic archive hooks are required");
    }
    int effective = -1;
    char error[COM_COMMAND_TEXT] = {0};
    bool applied = settings->apply(settings->context, requested, &effective, error, sizeof(error));
    error[sizeof(error) - 1] = '\0';
    if (!applied) {
        restore_archive(settings);
        return refuse(settings, CL_FPS_APPLY_FAILED, error[0] ? error : "fps: presentation refused");
    }
    if (effective != 0 && effective != 1)
        return restore_native(settings, CL_FPS_APPLY_FAILED, "fps: invalid native effective unlock");
    (void)Com_CvarSet(&settings->common->cvars, CL_FPS_UNLOCK, effective ? "1" : "0");
    error[0] = '\0';
    bool saved = settings->save(settings->context, settings->common, error, sizeof(error));
    error[sizeof(error) - 1] = '\0';
    if (!saved)
        return restore_native(settings, CL_FPS_SAVE_FAILED,
                              error[0] ? error : "fps: archive save refused");
    settings->effective = effective;
    snprintf(settings->committed, sizeof(settings->committed), "%d", effective);
    settings->error[0] = '\0';
    settings->result = CL_FPS_OK;
    return CL_FPS_OK;
}

static void settings_command(void *context, const Com_Command *command) {
    CL_FramerateSettings *settings = context;
    if (command->argc != 1) {
        refuse(settings, CL_FPS_INVALID, "fps_settings: no arguments expected");
        Com_Print(settings->common, settings->error);
        return;
    }
    const Com_Cvar *var = Com_CvarFind(&settings->common->cvars, CL_FPS_UNLOCK);
    char line[COM_COMMAND_TEXT];
    const Com_Cvar *cap = Com_CvarFind(&settings->common->cvars, CL_FPS_CAP);
    const Com_Cvar *vsync = Com_CvarFind(&settings->common->cvars, CL_VSYNC);
    snprintf(line, sizeof(line), "fps: requested unlock=%s effective unlock=%s cap=%.16s vsync=%.16s",
             var->value, settings->effective_known ? (settings->effective ? "1" : "0") : "unknown",
             cap ? cap->value : "unsupported", vsync ? vsync->value : "unsupported");
    Com_Print(settings->common, line);
}

static void apply_command(void *context, const Com_Command *command) {
    CL_FramerateSettings *settings = context;
    if (command->argc >= 2 &&
        (!strcmp(command->argv[1], "cap") || !strcmp(command->argv[1], "vsync"))) {
        refuse(settings, CL_FPS_UNSUPPORTED, "fps: renderer has no public cap/vsync apply or readback");
    } else if (command->argc != 1) {
        refuse(settings, CL_FPS_INVALID, "fps_apply: no arguments expected; set r_fpsUnlock then apply");
    } else {
        (void)CL_FramerateApply(settings, NULL);
    }
    Com_Print(settings->common, settings->result == CL_FPS_OK ? "fps: applied and archived" : settings->error);
}

bool CL_FramerateInit(CL_FramerateSettings *settings, Com_Context *common,
                      int observed_unlock, const int *native_unlock, CL_FramerateApplyFn apply,
                      CL_FramerateSaveFn save, void *context) {
    if (!settings || !common || (observed_unlock != 0 && observed_unlock != 1) ||
        (native_unlock && *native_unlock != 0 && *native_unlock != 1))
        return false;
    const Com_Cvar *old = Com_CvarFind(&common->cvars, CL_FPS_UNLOCK);
    int requested;
    if ((old && ((old->flags & COM_CVAR_READONLY) || old->validate ||
                 !parse_unlock(old->value, &requested))) ||
        (!old && common->cvars.count == COM_CVARS) || common->commands.count > COM_COMMANDS - 2) {
        return false;
    }
    for (size_t i = 0; i < common->commands.count; ++i) {
        const char *name = common->commands.entries[i].name;
        if (!strcmp(name, "fps_apply") || !strcmp(name, "fps_settings")) {
            return false;
        }
    }
    /* Use the common write boundary for set, seta, exec and direct callers.
     * The stateless validator never borrows the settings adapter's lifetime. */
    const char *initial = native_unlock ? (*native_unlock ? "1" : "0") :
                          old ? old->value : (observed_unlock ? "1" : "0");
    char selected[2] = {initial[0], '\0'};
    Com_Cvar *var = Com_CvarRegister(&common->cvars, CL_FPS_UNLOCK, selected, COM_CVAR_ARCHIVE);
    if (!var || !Com_CvarSetValidator(&common->cvars, CL_FPS_UNLOCK, validate_unlock, NULL))
        return false;
    (void)Com_CvarSet(&common->cvars, CL_FPS_UNLOCK, selected);
    var->flags |= COM_CVAR_ARCHIVE;
    *settings = (CL_FramerateSettings){.common = common, .apply = apply, .save = save,
                                      .context = context, .effective = observed_unlock,
                                      .effective_known = true};
    snprintf(settings->committed, sizeof(settings->committed), "%s", var->value);
    /* Preflight above guarantees registration; no partial command/cvar installation. */
    (void)Com_CommandRegister(&common->commands, "fps_apply", apply_command, settings);
    (void)Com_CommandRegister(&common->commands, "fps_settings", settings_command, settings);
    return true;
}
