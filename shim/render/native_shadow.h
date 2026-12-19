/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_SHADOW_H
#define N64C_NATIVE_SHADOW_H

#include "gfx/n64c_dl.h"
#include "native_present.h"
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The native present run beside the interpreter, for a harness run: each graphics task the interpreter draws is also
 * translated (n64c_dl_translate, which is not Fast3D and only reads game memory), walked for its native tags and drawn by
 * the standalone backend (native_present.h). The interpreter still draws the picture the run shows and hashes. The native
 * picture is written next to each shot the harness takes, and a line a few hundred frames long counts what the native
 * renderer drew and what it left to guest commands. That count is the measure of how far a scene has moved off the
 * interpreter, and the two pictures diff for the owners that have moved.
 *
 * The host installs it before the run (N64C_NATIVE_SHADOW=1 in game_entry.c). With none installed every call is a no-op. */
typedef struct {
    N64cPresentBackend present;
    /* Opens the backend's window or offscreen target and says its size. Called once, on the first graphics task. */
    bool (*open)(void *user, uint32_t *width, uint32_t *height);
} N64cShadowHost;

void n64c_native_shadow_install(const N64cShadowHost *host);
bool n64c_native_shadow_active(void);

/* The task at dl in mem, drawn natively. Silent and cheap when nothing is installed or the host failed to open. */
void n64c_native_shadow_task(const N64cGfxMem *mem, uint32_t dl);

/* What the last task drew. False before the first. */
bool n64c_native_shadow_last(N64cPresentStats *stats);

/* The last native picture to the path of a shot with ".native.ppm" in place of its ".ppm", or after its name when it has
 * no such ending. False when nothing is installed or the backend could not capture. */
bool n64c_native_shadow_capture_beside(const char *shot_path);

/* Releases the arena and the present. The install stays. */
void n64c_native_shadow_reset(void);

#ifdef __cplusplus
}
#endif

#endif
