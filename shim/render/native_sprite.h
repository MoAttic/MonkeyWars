/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_SPRITE_H
#define N64C_NATIVE_SPRITE_H

/* The textured rectangle of a native draw and the hook that places it on the target. This header needs nothing from the
 * renderer, so the interpreter's translation unit can include it to register the placement. */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* One textured rectangle of a draw, in the guest's reference space (N64C_NATIVE_REF_WIDTH by N64C_NATIVE_REF_HEIGHT). The
 * texture area u0,v0 to u1,v1 is in texels of the registered texture and is drawn modulated by the colour. */
typedef struct {
    uint32_t texture;
    float left, top, right, bottom;
    float u0, v0, u1, v1;
    uint8_t r, g, b, a;
    bool linear;
    int32_t ref_width;
    int32_t ref_height;
} N64cNativeSprite;

/* The placement of a textured rectangle on the target. When one is set, the sprite builder hands it a copy of the sprite
 * and the viewport before it builds. The function rewrites the edges and the texture area into viewport pixels (and sets
 * ref_width and ref_height to the viewport) and returns false when nothing of the sprite is left to draw. With none set
 * the sprite's edges are taken as the reference space scaled to the viewport. The renderer's own code sets it, since
 * only it knows the live HUD, panel and zoom of the list being drawn. */
typedef bool (*N64cNativePlaceFn)(N64cNativeSprite *sprite, uint32_t viewport_width, uint32_t viewport_height);
void n64c_native_render_set_place(N64cNativePlaceFn place);

#ifdef __cplusplus
}
#endif
#endif
