#include "COMMON/TEXTURE.H"
#include "FRONTEND/LAYOUT.H"
extern int Frontend_GetImagePixelByteCount(void *);
#include "abi.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include <stdlib.h>
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RECTANGLE_DRAW.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "MENU/GFX/RECT.H"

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

#include "renderer/r_queue.h"
extern _Bool UI_ImageRect(const void *image, R_TexRect *out);
extern void UI_SetMedallionBar(const void *image);

/* The bound menu image and rectangle for the native seam; mirrors UI_Image in shim/render/ui_image.h. */
typedef struct {
    const u8 *pixels;
    const u8 *palette;
    int pixelType;
    int width, height, stride, rows;
    u8 maskComponent;
    u8 primAlpha;
    u8 swizzled;
    u32 color;
    f32 surfaceW, surfaceH;
    f32 x0, y0, x1, y1;
    f32 u0, v0, u1, v1;
    const void *under;
    int underX, underY;
    unsigned fadeEdges;
    unsigned role;
} NativeUiImage;

/* The edges (UI_EDGE_*) of the next bound image drawn natively that fade to black, 0 for none. */
static unsigned g_nativeFadeEdges;
/* Semantic menu role (MENU_ROLE_*) of the next bound image drawn natively, 0 for normal images. */
static unsigned g_nativeImageRole;

void Combine_SetNativeImageEdgeFade(unsigned edges) {
    g_nativeFadeEdges = edges;
}

void Combine_SetNativeImageRole(unsigned role) {
    g_nativeImageRole = role;
}

void Combine_RegisterMedallionBarTexture(void *texPtr) {
    OwnedImage *tex = (OwnedImage *)texPtr;
    NativeUiImage image;
    if (!tex || tex->pixels == 0) return;
    image.pixels = ((const u8 *)(uintptr_t)(tex->pixels));
    image.palette = ((const u8 *)(tex->palette));
    image.pixelType = Frontend_GetImagePixelType(&tex->stream);
    image.width = tex->width;
    image.height = tex->height;
    image.stride = tex->stride;
    image.rows = tex->rowCount;
    image.maskComponent = Frontend_HasImageFormatMaskComponent(&tex->stream) != 0;
    image.primAlpha = 1;
    image.swizzled = ((tex->paletteCount > 0 && Frontend_GetImagePixelByteCount(tex) > 2048) || (tex->paletteCount == 0 && Frontend_GetImagePixelByteCount(tex) > 4096)) &&
                     g_imageSwizzleEnabled != 0;
    image.color = 0xFFFFFFFFu;
    image.surfaceW = image.surfaceH = 0.0f;
    image.x0 = image.y0 = image.x1 = image.y1 = 0.0f;
    image.u0 = image.v0 = 0.0f;
    image.u1 = image.v1 = 1.0f;
    image.under = 0;
    image.underX = image.underY = 0;
    image.fadeEdges = 0;
    image.role = 0;
    UI_SetMedallionBar(&image);
}

/* The image whose texels fill the clear texels of the next bound image drawn natively, and where its top left lies in
 * that image (texels). The menu rock has a window cut out for its inset: the two are drawn as one picture, so the inset
 * has no rectangle of its own to place, clip or seam. NULL clears it. */
static OwnedImage *g_nativeUnderlay;
static int g_nativeUnderlayX, g_nativeUnderlayY;

void Combine_SetNativeImageUnderlay(void *under, int texelX, int texelY) {
    g_nativeUnderlay = (OwnedImage *)under;
    g_nativeUnderlayX = texelX;
    g_nativeUnderlayY = texelY;
}

static int combine_native_image_rect(f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    NativeUiImage image;
    NativeUiImage under;
    R_TexRect rect;
    OwnedImage *tex;

    if (((uintptr_t)(g_combineBoundImage)) == 0) {
        return 0;
    }
    tex = ((OwnedImage *)(g_combineBoundImage));
    if (tex->pixels == 0) {
        return 0;
    }
    image.pixels = ((const u8 *)(uintptr_t)(tex->pixels));
    image.palette = ((const u8 *)(tex->palette));
    image.pixelType = g_combineBoundImagePixelType;
    image.width = tex->width;
    image.height = tex->height;
    image.stride = tex->stride;
    image.rows = tex->rowCount;
    image.maskComponent = g_combineBoundImageMaskComponent != 0;
    image.primAlpha = g_combineRenderSwitches.pad0 != 0;
    /* The row fix (Image_SwizzleImage) is applied to the images that need the chunked load, while it is enabled. */
    image.swizzled = g_combineImageRequiresChunks != 0 && g_imageSwizzleEnabled != 0;
    image.color = color;
    /* The space the rectangle is in: the menus lay everything out on a 284 by 222 virtual screen (the same constants
     * MENU_MEASUREMENUTEXT scales by), which the packet needs because the draw handler lays a native rectangle out on
     * its own 320 by 240 reference. The HUD reference viewport (480 by 360 here) is a different space. */
    image.surfaceW = 284.0f;
    image.surfaceH = 222.0f;
    image.x0 = x0;
    image.y0 = y0;
    image.x1 = x1;
    image.y1 = y1;
    image.u0 = u0;
    image.v0 = v0;
    image.u1 = u1;
    image.v1 = v1;
    image.under = 0;
    image.fadeEdges = g_nativeFadeEdges;
    image.role = g_nativeImageRole;
    image.underX = g_nativeUnderlayX;
    image.underY = g_nativeUnderlayY;
    if (g_nativeUnderlay != 0 && g_nativeUnderlay->pixels != 0) {
        under.pixels = ((const u8 *)(uintptr_t)(g_nativeUnderlay->pixels));
        under.palette = ((const u8 *)(g_nativeUnderlay->palette));
        under.pixelType = image.pixelType;
        under.width = g_nativeUnderlay->width;
        under.height = g_nativeUnderlay->height;
        under.stride = g_nativeUnderlay->stride;
        under.rows = g_nativeUnderlay->rowCount;
        under.maskComponent = 0;
        under.primAlpha = 1;
        under.swizzled = image.swizzled;
        under.color = 0xFFFFFFFFu;
        under.surfaceW = under.surfaceH = 0.0f;
        under.x0 = under.y0 = under.x1 = under.y1 = 0.0f;
        under.u0 = under.v0 = 0.0f;
        under.u1 = under.v1 = 1.0f;
        under.under = 0;
        under.underX = under.underY = 0;
        under.fadeEdges = 0;
        under.role = 0;
        image.under = &under;
    }
    if (!UI_ImageRect(&image, &rect)) {
        return 0;
    }
    R_QueueTexrect(((const void *)(g_displayListCursor)), rect);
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
