#include "PORT/STORAGE_VIEW.H"
#include "RESMGR/resmgr_string_memory.H"
#include "COMMON/TEXTURE.H"
#include "MENU/IMAGE_AND_DISPLAY_COMMAND_VIEWS.H"
#include "TYPES.H"
#include "MENU/GFX/IMAGE.H"

extern void *ESmem_AllocateFrameHeapHigh(int);
extern void guMtxF2L(void *, void *);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 9
extern union Gfx *g_displayListCursor;
#define g_displayListCursor STORAGE_VIEW(g_displayListCursor, struct Command *)
#endif

void Image_EmitMatrix(void *source) {
    void *allocation = ESmem_AllocateFrameHeapHigh(64);
    struct Command *command;

    guMtxF2L(source, allocation);
#if __SIZEOF_POINTER__ > 4
    command = ((struct Command *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(struct Command)));
#else
#line 16
    command = g_displayListCursor++;
#endif
    command->words[0] = 0xDA380003;
#if __SIZEOF_POINTER__ > 4
    command->words[1] = GUEST_WORD(unsigned, allocation);
#else
#line 18
    command->words[1] = (unsigned)allocation;
#endif
#line 19
}

/* Rewrites an image's pixel rows in place when row fixing is enabled (g_imageSwizzleEnabled): the row length
   in 8-byte pixel groups comes from the image width and the bit depth reported by Frontend_GetImagePixelType
   (4, 8 or 16 bits), odd rows swap the two words of each group and even rows are copied to the
   write position through XPlus_CopyBytes when source and destination differ. */




extern s32 Frontend_GetImagePixelType(u8 *record);

void Image_SwizzleImage(SwizzledImageView *image) {
    s32 *src;
    s32 *dst;
    s32 groups;
    s32 row;
    s32 i;
    s32 first;
    s32 second;

    if (g_imageSwizzleEnabled == 0 || image->width == 0 || image->height == 0) {
        return;
    }
    switch (Frontend_GetImagePixelType((u8 *)image)) {
        case 4:
            groups = image->width / 16;
            break;
        case 8:
            groups = image->width / 8;
            break;
        case 16:
            groups = image->width / 4;
            break;
        default:
            groups = 0;
            break;
    }
#if __SIZEOF_POINTER__ > 4
    src = GUEST_GET(image->pixels, s32 *);
#else
#line 57
    src = image->pixels;
#endif
#line 58
    dst = src;
    for (row = 0; row < image->height; row++) {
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

extern void Frontend_ClearOwnedImage(int image);
struct OwnedImage;
extern void Frontend_ReleaseOwnedImageBuffers(struct OwnedImage *image);

/* The archive loader passes the image address through these forwarding calls. */
void Image_ResetImage(void *image) {
#if __SIZEOF_POINTER__ > 4
    Frontend_ClearOwnedImage(GUEST_WORD(int, image));
#else
#line 83
    Frontend_ClearOwnedImage((int)image);
#endif
#line 84
}

void Image_ReleaseImage(struct OwnedImage *image) {
    Frontend_ReleaseOwnedImageBuffers(image);
}
