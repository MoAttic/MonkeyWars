#include "COMMON/TEXTURE.H"
#include "FRONTEND/LAYOUT.H"
extern int Frontend_GetImagePixelByteCount(void *);
#include "abi.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include <stdlib.h>
#include "COMMON/HUD_REFERENCE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RECTANGLE_DRAW.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "MENU/GFX/RECT.H"
#include "ONSCRN/HUD_DRAW.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"

extern s32 Frontend_GetImagePixelType(u8 *);

void Combine_BindImageTexture(OwnedImage *tex) {
    ((g_combineBoundImage) = (tex));
    g_combineBoundImageWidth = tex ? tex->width : 0;
    g_combineBoundImageHeight = tex ? tex->height : 0;
    g_combineBoundImageMaskComponent = tex && Frontend_HasImageFormatMaskComponent(&tex->stream);
    g_combineImageRequiresChunks = tex && Frontend_GetImagePixelByteCount(tex) > (tex->paletteCount > 0 ? 2048 : 4096);
    if (tex)
        g_combineBoundImagePixelType = Frontend_GetImagePixelType(&tex->stream);
}

/* Draws the bound menu image into a rectangle of the open view. The rectangle is in the menu's virtual screen
 * (HUD_REF_W by HUD_REF_H, the space MENU_MEASUREMENUTEXT scales by) and is scaled onto the reference viewport the HUD
 * pass is open over. A bound image the renderer cannot take is fatal in Hud_Image. */
static int combine_native_image_rect(f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    const f32 scaleX = (f32)g_hudReferenceViewportWidth * HUD_PER_REF_W;
    const f32 scaleY = (f32)g_hudReferenceViewportHeight * HUD_PER_REF_H;
    const u32 alpha = g_combineRenderSwitches.pad0 != 0 ? color >> 24u & 0xffu : 255u;
    OwnedImage *tex;
    uint8_t *rgba;
    /* The row fix (Image_SwizzleImage) is applied to the images that need the chunked load, while it is enabled. */
    const bool swizzled = g_combineImageRequiresChunks != 0 && g_imageSwizzleEnabled != 0;

    if (((uintptr_t)(g_combineBoundImage)) == 0) {
        return 0;
    }
    tex = ((OwnedImage *)(g_combineBoundImage));
    if (tex->pixels == 0) {
        return 0;
    }
    rgba = Hud_ImageDecode(((const u8 *)(uintptr_t)(tex->pixels)), ((const u8 *)(tex->palette)),
                           g_combineBoundImagePixelType, tex->width, tex->height, tex->stride,
                           g_combineBoundImageMaskComponent != 0, swizzled);
    Hud_Image(rgba, tex->width, tex->height, x0 * scaleX, y0 * scaleY, x1 * scaleX, y1 * scaleY, u0, v0, u1, v1,
              (color >> 16u & 0xffu) << 24u | (color >> 8u & 0xffu) << 16u | (color & 0xffu) << 8u | alpha);
    free(rgba);
    return 1;
}

void Combine_DrawClippedImageRectangle(f32 x, f32 y, f32 unusedDepth, f32 width, f32 height,
                                       f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    (void)unusedDepth;
    if (g_combineRenderSwitches.x)
        return;
    if (!g_combineRenderSwitches.z || !g_combineRenderSwitches.y) {
        Combine_DrawClippedGradientQuad(x, y, width, height, color, color, color, color);
        return;
    }

    s32 left, top, right, bottom;
    ENG_GetClipBounds(&left, &top, &right, &bottom);
    f32 endX = x + width, endY = y + height;
    if (!Rect_ClipAxis(&x, &endX, &u0, &u1, left, right + 1) ||
        !Rect_ClipAxis(&y, &endY, &v0, &v1, top, bottom + 1))
        return;
    if (!combine_native_image_rect(x, y, endX, endY, u0, v0, u1, v1, color))
        abort();
}
