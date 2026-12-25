/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CL_RESOLUTION_H
#define CL_RESOLUTION_H
#include <stddef.h>

#include "motech/engine.h"

#define CL_ASPECT_RATIO "r_aspectRatio"

enum { CL_RESOLUTION_MESSAGE = 256 };

/* The window modes of r_fullscreen. */
enum { CL_WIN_WINDOWED, CL_WIN_BORDERLESS, CL_WIN_FULLSCREEN };

/* The aspect ratios of r_aspectRatio, in menu order. */
enum {
    CL_ASPECT_AUTO = 0,
    CL_ASPECT_4_3 = 1,
    CL_ASPECT_16_9 = 2,
    CL_ASPECT_16_10 = 3,
    CL_ASPECT_21_9 = 4,
    CL_ASPECT_MAX = CL_ASPECT_21_9
};

typedef struct {
    int width, height;
    int fullscreen; /* 0 windowed, 1 borderless desktop, 2 desktop fullscreen */
    int render_scale; /* integer percent of the window size, 1 to IN_RANGE_RENDER_SCALE_MAX */
    int aspect_ratio; /* CL_ASPECT_*: 0 AUTO, 1 4:3, 2 16:9, 3 16:10, 4 21:9 */
} CL_Resolution;

/* The window owner applies all fields together. On failure it leaves the working display intact
 * and supplies a visible reason. Success returns actual dimensions, mode and scale.
 * Fullscreen dimensions may be normalized to a supported desktop/exclusive mode. */
typedef bool (*CL_ResolutionApplyFn)(void *context, const CL_Resolution *requested,
                                     CL_Resolution *effective, char *error, size_t capacity);
typedef struct {
    MoTechCvarRegistry *cvars;
    MoTechConsole *console;
    MoTechConfig *config;
    CL_Resolution working;
    bool working_valid; /* False before startup confirmation or after failed restoration. */
    CL_ResolutionApplyFn apply;
    void *context;
    char error[CL_RESOLUTION_MESSAGE]; /* Visible reason for the existing menu on a refused request. */
} CL_ResolutionSettings;

/* Register before config.cfg runs; keep settings alive for the runtime command. The cvars, the console and the config
 * come from the engine. The apply callback of the window owner is mandatory: false, and nothing registered, without the
 * settings, the engine or the callback. */
bool CL_ResolutionInit(CL_ResolutionSettings *settings, MoTechEngine *engine,
                       CL_ResolutionApplyFn apply, void *context);
/* Read validated startup values without touching a window that has not been created yet. */
bool CL_ResolutionRead(CL_ResolutionSettings *settings, CL_Resolution *requested);
/* Confirm the actual startup display, including CLI overrides, after window creation.
 * This records rollback state without changing archived startup preferences. */
bool CL_ResolutionConfirm(CL_ResolutionSettings *settings, const CL_Resolution *effective);
/* For the cvar owner's pre-set validation hook. Unrelated cvars are accepted. */
bool CL_ResolutionValidate(const char *name, const char *value);
/* Menu and vid_apply share apply + motech_config_save of config.cfg.
 * NULL reads archived cvars. Success archives actual drawable dimensions/scale;
 * failure restores the confirmed display and preferences. A failed restoration
 * invalidates working state and visibly refuses further transactions; preferences
 * retain the last confirmed values even when the display cannot be restored.
 * The apply callback must preserve its prior state on false. */
bool CL_ResolutionApply(CL_ResolutionSettings *settings, const CL_Resolution *requested);
#endif
