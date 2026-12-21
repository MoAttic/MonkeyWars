/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The engine's submission of a declarative menu. See native_ui_mesh.h. */
#include "native_ui_mesh.h"
#include <string.h>

static MwuiSkin drawn_skin(const MwuiBox *box, int focus_id) {
    const MwuiSkin skin = mwui_node_skin(box->node);
    if (skin == MWUI_SKIN_BUTTON && focus_id != 0 && box->node->id == focus_id)
        return MWUI_SKIN_BUTTON_FOCUS;
    return skin;
}

bool n64c_native_ui_mesh_emit(const MwuiBox *boxes, int count, const MwuiTheme *theme, float scale, int focus_id,
                              float target_w, float target_h, N64cUiSkinMaterial skin_material, void *skin_user,
                              N64cUiSink sink, void *sink_user, int *skipped) {
    if (skipped)
        *skipped = 0;
    if (!boxes || count < 0 || !theme || !skin_material || !sink || !(target_w > 0.0f) || !(target_h > 0.0f))
        return false;
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    for (int i = 0; i < count; ++i) {
        const MwuiSkin skin = drawn_skin(&boxes[i], focus_id);
        if (!mwui_theme_skin(theme, skin))
            continue;
        int w = 0, h = 0;
        const R_MaterialHandle material = skin_material(skin_user, skin, &w, &h);
        if (material == R_MATERIAL_NONE || w <= 0 || h <= 0) {
            if (skipped)
                ++*skipped;
            continue;
        }
        /* The cells come from the skin the box is drawn in, so a focused button cuts like its focus skin. */
        const MwuiNode worn = {.kind = boxes[i].node->kind, .skin = skin};
        MwuiBox as_drawn = boxes[i];
        as_drawn.node = &worn;
        N64cNineSlice cells[N64C_NINE_CELLS];
        if (mwui_box_slices(&as_drawn, theme, scale, cells) == 0)
            continue;
        R_Quad quads[N64C_NINE_CELLS];
        size_t n = 0;
        for (int c = 0; c < N64C_NINE_CELLS; ++c) {
            if (n64c_rect_empty(cells[c].dst))
                continue;
            R_Quad *q = &quads[n++];
            memset(q, 0, sizeof *q);
            q->x = (float)cells[c].dst.x0;
            q->y = (float)cells[c].dst.y0;
            q->width = (float)(cells[c].dst.x1 - cells[c].dst.x0);
            q->height = (float)(cells[c].dst.y1 - cells[c].dst.y0);
            q->src_x = (float)(cells[c].src.x0 * w);
            q->src_y = (float)(cells[c].src.y0 * h);
            q->src_width = (float)((cells[c].src.x1 - cells[c].src.x0) * w);
            q->src_height = (float)((cells[c].src.y1 - cells[c].src.y0) * h);
            memcpy(q->color, white, sizeof q->color);
        }
        R_NativeDraw *draw = R_NativeDrawFromQuads(quads, n, material, target_w, target_h, NULL);
        if (!draw) {
            if (skipped)
                ++*skipped; /* a draw the renderer refuses is left out, not the frame */
            continue;
        }
        if (!sink(sink_user, draw))
            return false;
    }
    return true;
}
