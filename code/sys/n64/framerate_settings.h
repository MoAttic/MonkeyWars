/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef RWE_FRAMERATE_SETTINGS_H
#define RWE_FRAMERATE_SETTINGS_H
#include "qcommon/com_public.h"
#include "ui/n64c_menu.h"

#define CL_FPS_UNLOCK "r_fpsUnlock"
#define CL_FPS_CAP "r_fpsCap"
#define CL_VSYNC "r_vsync"
#define CL_VRR "r_vrr" /* 0/1: with vsync, adaptive swap and pacing on real frame times (variable refresh display) */
typedef enum {
    CL_FPS_OK,
    CL_FPS_INVALID,
    CL_FPS_UNSUPPORTED,
    CL_FPS_APPLY_FAILED,
    CL_FPS_SAVE_FAILED,
    CL_FPS_ROLLBACK_FAILED
} CL_FramerateResult;

/* Apply is synchronous at a presentation boundary, reports actual effective unlock,
 * and leaves native state unchanged on false. It must never change guest time.
 * Save uses the application's atomic monkeywars.cfg writer; false preserves disk.
 * NULL hooks explicitly refuse requests. No native implementation is implied. */
typedef bool (*CL_FramerateApplyFn)(void *context, int requested, int *effective,
                                   char *error, size_t capacity);
typedef bool (*CL_FramerateSaveFn)(void *context, Com_Context *common,
                                  char *error, size_t capacity);
typedef struct {
    Com_Context *common;
    CL_FramerateApplyFn apply;
    CL_FramerateSaveFn save;
    void *context;
    int effective;
    bool effective_known;
    char committed[COM_VALUE];
    CL_FramerateResult result;
    char error[COM_COMMAND_TEXT];
} CL_FramerateSettings;

/* Initialize once after executing startup configs; observed_unlock is actual
 * native state, not a requested cvar. native_unlock is NULL when no explicit
 * native option was selected; otherwise its resolved 0/1 wins over the archive,
 * including explicit 0. The native adapter resolves CLI/environment/options
 * precedence once and passes that result; this module never reads those stores.
 * Without an override retain the archive, or use observed_unlock if absent.
 * Selection only stages the initial request; it never applies or saves.
 * Installs the common pre-set validator: only literal "0" and "1" may be written.
 * Invalid/read-only values, existing validators and duplicate commands refuse
 * before changing registrations, settings or archive flags.
 * The stateless validator lasts as long as common; settings must outlive commands.
 * The current native default is 0. */
bool CL_FramerateInit(CL_FramerateSettings *settings, Com_Context *common,
                      int observed_unlock, const int *native_unlock, CL_FramerateApplyFn apply,
                      CL_FramerateSaveFn save, void *context);
/* Register the cap, vsync and vrr archives before executing startup configs. r_vrr defaults to 0, so an archive
 * written before it existed reads as plain vsync; the effective value the window honoured is what gets archived. */
bool CL_FramerateInitDisplay(Com_Cvars *vars);
bool CL_FramerateReadDisplay(const Com_Cvars *vars, N64cPresentationSettings *presentation);
void CL_FramerateFormatCap(const N64cPresentationSettings *presentation, char *value, size_t capacity);
/* Strict read for startup and the shared menu transaction; no application/save. */
bool CL_FramerateRead(const Com_Cvars *vars, int *unlock);
/* Menu passes its 0/1 candidate; NULL commits the staged cvar for fps_apply.
 * Both paths apply once and save once, archiving actual effective readback.
 * Refusal preserves committed archive/native state or reports restoration failure.
 * Shared display transactions must use Read instead of nesting this call. */
CL_FramerateResult CL_FramerateApply(CL_FramerateSettings *settings, const int *menu_unlock);
#endif
