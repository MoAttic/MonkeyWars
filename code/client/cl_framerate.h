/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RWE_FRAMERATE_SETTINGS_H
#define RWE_FRAMERATE_SETTINGS_H
#include <stddef.h>
#include <stdint.h>

#include "motech/engine.h"

#define CL_FPS_UNLOCK "r_fpsUnlock"
#define CL_FPS_CAP "r_fpsCap"
#define CL_VSYNC "r_vsync"
#define CL_VRR "r_vrr" /* 0/1: with vsync, adaptive swap and pacing on real frame times (variable refresh display) */

/* The presentation half: how the window shows pictures. CL_CAP_AUTO is the display refresh rate, CL_CAP_MAX no limit,
 * CL_CAP_FIXED cap_hz pictures a second (CL_CAP_HZ_MIN to CL_CAP_HZ_MAX). */
enum { CL_CAP_AUTO, CL_CAP_MAX, CL_CAP_FIXED };
enum { CL_CAP_HZ_MIN = 2, CL_CAP_HZ_MAX = 100000 };
typedef struct {
    int unlock;     /* 0/1: draw extra pictures between game frames */
    int vsync;      /* 0/1: the window's buffer swap waits for the display */
    int vrr;        /* 0/1: with vsync, the display is variable refresh */
    int cap_policy; /* CL_CAP_* */
    uint32_t cap_hz;
} CL_Presentation;

enum { CL_FRAMERATE_MESSAGE = 256, CL_FRAMERATE_VALUE = 16 };

typedef enum {
    CL_FPS_OK,
    CL_FPS_INVALID,
    CL_FPS_UNSUPPORTED,
    CL_FPS_APPLY_FAILED,
    CL_FPS_SAVE_FAILED,
    CL_FPS_ROLLBACK_FAILED
} CL_FramerateResult;

/* Apply is synchronous at a presentation boundary, reports the actual effective unlock, and leaves the display
 * unchanged on false. Save writes config.cfg through motech_config_save; false preserves the disk.
 * A nullptr hook refuses every request. */
typedef bool (*CL_FramerateApplyFn)(void *context, int requested, int *effective,
                                   char *error, size_t capacity);
typedef bool (*CL_FramerateSaveFn)(void *context, MoTechConfig *config,
                                  char *error, size_t capacity);
typedef struct {
    MoTechCvarRegistry *cvars;
    MoTechConsole *console;
    MoTechConfig *config;
    CL_FramerateApplyFn apply;
    CL_FramerateSaveFn save;
    void *context;
    int effective;
    bool effective_known;
    char committed[CL_FRAMERATE_VALUE];
    CL_FramerateResult result;
    char error[CL_FRAMERATE_MESSAGE];
} CL_FramerateSettings;

/* Initialize once before config.cfg runs; observed_unlock is the actual display state, not a requested cvar.
 * cl_unlock is nullptr when no explicit option was selected; otherwise its resolved 0/1 wins over the archive,
 * including an explicit 0. The caller resolves command line, environment and options precedence once and passes
 * that result; this module never reads those stores. Without an override the archive stays, or observed_unlock
 * is used when the archive is absent. Selection only stages the initial request; it never applies or saves.
 * Installs the cvar validator: only the literal "0" and "1" may be written. A read only cvar and a duplicate
 * command refuse before any registration changes. Settings must outlive the commands. */
bool CL_FramerateInit(CL_FramerateSettings *settings, MoTechEngine *engine,
                      int observed_unlock, const int *cl_unlock, CL_FramerateApplyFn apply,
                      CL_FramerateSaveFn save, void *context);
/* Register the cap, vsync and vrr archives before config.cfg runs. r_fpsCap defaults to max: no
 * limit but the vsync of the display. r_vrr defaults to 0, so an archive written before it existed reads as plain vsync. */
bool CL_FramerateInitDisplay(MoTechCvarRegistry *cvars);
bool CL_FramerateReadDisplay(const MoTechCvarRegistry *cvars, CL_Presentation *presentation);
/* The r_fpsCap text of a presentation: auto, max or the rate. False, with an empty value when there is room for one, for
 * an unknown policy, a fixed rate outside CL_CAP_HZ_MIN..CL_CAP_HZ_MAX or a buffer too small for the whole text. */
bool CL_FramerateFormatCap(const CL_Presentation *presentation, char *value, size_t capacity);
/* Strict read for startup and the shared menu transaction; no apply and no save. */
bool CL_FramerateRead(const MoTechCvarRegistry *cvars, int *unlock);
/* The menu passes its 0/1 candidate; nullptr commits the staged cvar for fps_apply.
 * Both paths apply once and save once, archiving the effective readback.
 * A refusal preserves the committed archive and display or reports the failed restoration.
 * Shared display transactions must use Read instead of nesting this call. */
CL_FramerateResult CL_FramerateApply(CL_FramerateSettings *settings, const int *menu_unlock);
#endif
