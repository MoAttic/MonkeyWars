/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CL_RESOLUTION_H
#define CL_RESOLUTION_H
#include "qcommon/com_public.h"

#define CL_ASPECT_RATIO "r_aspectRatio"

typedef struct {
    int width, height;
    int fullscreen; /* 0 windowed, 1 borderless desktop, 2 desktop fullscreen */
    int render_scale; /* integer percent, or 0 for the fixed original world target */
    int aspect_ratio; /* N64C_ASPECT_*: 0 AUTO, 1 4:3, 2 16:9, 3 16:10, 4 21:9 */
} CL_Resolution;

/* The window owner applies all fields together. On failure it leaves the working display intact
 * and supplies a visible reason. Success returns actual dimensions, mode and scale.
 * Fullscreen dimensions may be normalized to a supported desktop/exclusive mode. */
typedef bool (*CL_ResolutionApplyFn)(void *context, const CL_Resolution *requested,
                                     CL_Resolution *effective, char *error, size_t capacity);
typedef struct {
    Com_Context *common;
    CL_Resolution working;
    bool working_valid; /* False before startup confirmation or after failed restoration. */
    CL_ResolutionApplyFn apply;
    void *context;
    char error[COM_COMMAND_TEXT]; /* Visible reason for the existing menu on a refused request. */
} CL_ResolutionSettings;

/* Register before executing startup configs; keep settings alive for the runtime command. */
bool CL_ResolutionInit(CL_ResolutionSettings *settings, Com_Context *common,
                       CL_ResolutionApplyFn apply, void *context);
/* Read validated startup values without touching a window that has not been created yet. */
bool CL_ResolutionRead(CL_ResolutionSettings *settings, CL_Resolution *requested);
/* Confirm the actual startup display, including CLI overrides, after window creation.
 * This records rollback state without changing archived startup preferences. */
bool CL_ResolutionConfirm(CL_ResolutionSettings *settings, const CL_Resolution *effective);
/* For the cvar owner's pre-set validation hook. Unrelated cvars are accepted. */
bool CL_ResolutionValidate(const char *name, const char *value);
/* Native adapter for Init: one n64c_display_apply call, with effective readback.
 * No nested settings/menu callback; invoke only on the window owner thread. */
bool CL_ResolutionNativeApply(void *context, const CL_Resolution *requested,
                              CL_Resolution *effective, char *error, size_t capacity);
/* Menu and vid_apply share apply + atomic Com_WriteConfig(COM_CONFIG).
 * NULL reads archived cvars. Success archives actual drawable dimensions/scale;
 * failure restores the confirmed display and preferences. A failed restoration
 * invalidates working state and visibly refuses further transactions; preferences
 * retain the last confirmed values even when the display cannot be restored.
 * Native apply and Sys_WriteFile must preserve their prior state on false. */
bool CL_ResolutionApply(CL_ResolutionSettings *settings, const CL_Resolution *requested);
#endif
