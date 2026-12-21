/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_UI_MESH_H
#define N64C_NATIVE_UI_MESH_H

#include "renderer/r_native.h"
#include "ui/mwui_menu.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The engine's submission of a declarative menu (code/ui/mwui_menu.h). It knows trees, skins and the target and nothing
 * about any screen: a game mod hands it a solved tree and the engine hands the renderer the nine cells of every skinned
 * box as owned draws, one draw a box. The mod's screens live in code/ui and the engine never names one. */

/* The material of a skin and the pixel size of its image, or R_MATERIAL_NONE when the skin has none to draw. The host
 * registers the skin's pixels with the renderer behind this call. */
typedef R_MaterialHandle (*N64cUiSkinMaterial)(void *user, MwuiSkin skin, int *width, int *height);

/* Hands the sink each owned draw (it takes ownership, true when it did). The cells are in the target's pixels. */
typedef bool (*N64cUiSink)(void *user, R_NativeDraw *draw);

/* Emits every skinned box of the tree in tree order. A skin whose material is none is left out and counted in
 * *skipped when that is not NULL, never drawn from another skin. The focused button wears the focus skin. Returns false
 * for a missing argument, a target with no size or a sink that refused a draw. */
bool n64c_native_ui_mesh_emit(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, int focus_id,
                              float target_w, float target_h, N64cUiSkinMaterial skin_material, void *skin_user,
                              N64cUiSink sink, void *sink_user, int *skipped);

#ifdef __cplusplus
}
#endif

#endif
