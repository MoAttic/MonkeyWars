#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "COMMON/TEXTURE.H"
#include "MENU/IMAGE_AND_DISPLAY_COMMAND_VIEWS.H"
#include "TYPES.H"
#include "MENU/GFX/IMAGE.H"
#include "FRONTEND/LAYOUT.H"

/* Rewrites an image's pixel rows in place when row fixing is enabled (g_imageSwizzleEnabled): the row length
   in 8-byte pixel groups comes from the image width and the bit depth reported by Frontend_GetImagePixelType
   (4, 8 or 16 bits), odd rows swap the two words of each group and even rows are copied to the
   write position through XPlus_CopyBytes when source and destination differ. */




extern s32 Frontend_GetImagePixelType(u8 *record);

void Image_SwizzleImage(OwnedImage *image) {
    s32 *src;
    s32 *dst;
    s32 groups;
    s32 row;
    s32 i;
    s32 first;
    s32 second;

    if (g_imageSwizzleEnabled == 0 || image->stride == 0 || image->rowCount == 0) {
        return;
    }
    switch (Frontend_GetImagePixelType((u8 *)image)) {
        case 4:
            groups = image->stride / 16;
            break;
        case 8:
            groups = image->stride / 8;
            break;
        case 16:
            groups = image->stride / 4;
            break;
        default:
            groups = 0;
            break;
    }
    src = ((s32 *)(image->pixels));
#line 58
    dst = src;
    for (row = 0; row < image->rowCount; row++) {
        if (row & 1) {
            for (i = 0; i < groups; i++) {
                first = *src++;
                second = *src++;
                *dst++ = second;
                *dst++ = first;
            }
        } else {
            if (src != dst) {
                XPlus_CopyBytes(dst, src, groups * 8);
            }
            dst += groups * 2;
            src += groups * 2;
        }
    }
}

extern void Frontend_ClearOwnedImage(void *image);
struct OwnedImage;
extern void Frontend_ReleaseOwnedImageBuffers(struct OwnedImage *image);

/* The archive loader passes the image address through these forwarding calls. */
void Image_ResetImage(void *image) {
    Frontend_ClearOwnedImage(image);
#line 84
}

void Image_ReleaseImage(struct OwnedImage *image) {
    Frontend_ReleaseOwnedImageBuffers(image);
}
