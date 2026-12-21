#include "COMMON/TEXTURE.H"
#include "abi.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RECTANGLE_DRAW.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "MENU/GFX/GFX_DRAWTEXTURERECTANGLECHUNKS.H"
#include "MENU/GFX/RECT.H"
#include "MENU/GFX/GFX_DRAWCLIPPEDGRADIENTQUAD.H"

/* Makes palette the current texture lookup table for a texture of the given bit depth: returns 1
   when it already is (g_combineLoadedPalette); otherwise records it, emits one pipeline sync if none is pending
   and, for 4-bit and 8-bit textures, enables the RGBA16 lookup table and loads the 16 or 256
   palette entries (texture image, tile sync, tile, load sync, load TLUT, pipeline sync), or for
   16-bit textures turns the lookup table off; returns 0. */



#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_combineLoadedPalette;
#else
#line 24
extern void *g_combineLoadedPalette;
#endif


static inline void sync(void) {
    Gfx *cmd;

    if (g_combinePipelineSyncPending == 0) {
        g_combinePipelineSyncPending = 1;
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 32
        cmd = g_displayListCursor++;
#endif
        gDPPipeSync(cmd);
    }
}

extern s32 Frontend_GetImagePixelType(u8 *);

static inline u32 blockWord16(void) {
   s32 num; s32 count;
#if __SIZEOF_POINTER__ > 4
   num=(GUEST_GET(g_combineBoundImage, Texture *)->stride/16>0 ? GUEST_GET(g_combineBoundImage, Texture *)->stride/16+2047:2048);
#else
#line 41
   num=(g_combineBoundImage->stride/16>0 ? g_combineBoundImage->stride/16+2047:2048);
#endif
#if __SIZEOF_POINTER__ > 4
   count=((GUEST_GET(g_combineBoundImage, Texture *)->stride*GUEST_GET(g_combineBoundImage, Texture *)->rows+3)>>2)-1;
#else
#line 42
   count=((g_combineBoundImage->stride*g_combineBoundImage->rows+3)>>2)-1;
#endif
   if(count>=2048) count=2047;
#if __SIZEOF_POINTER__ > 4
 return _SHIFTL(G_TX_LOADTILE,24,3) | _SHIFTL(count,12,12) | _SHIFTL(GUEST_GET(g_combineBoundImage, Texture *)->stride/16>0 ? num/(GUEST_GET(g_combineBoundImage, Texture *)->stride/16):num,0,12);
#else
#line 44
 return _SHIFTL(G_TX_LOADTILE,24,3) | _SHIFTL(count,12,12) | _SHIFTL(g_combineBoundImage->stride/16>0 ? num/(g_combineBoundImage->stride/16):num,0,12);
#endif
}

static inline u32 blockWord8(void) {
   s32 num; s32 count;
#if __SIZEOF_POINTER__ > 4
   num=(GUEST_GET(g_combineBoundImage, Texture *)->stride/8>0 ? GUEST_GET(g_combineBoundImage, Texture *)->stride/8+2047:2048);
#else
#line 49
   num=(g_combineBoundImage->stride/8>0 ? g_combineBoundImage->stride/8+2047:2048);
#endif
#if __SIZEOF_POINTER__ > 4
   count=((GUEST_GET(g_combineBoundImage, Texture *)->stride*GUEST_GET(g_combineBoundImage, Texture *)->rows+1)>>1)-1;
#else
#line 50
   count=((g_combineBoundImage->stride*g_combineBoundImage->rows+1)>>1)-1;
#endif
   if(count>=2048) count=2047;
#if __SIZEOF_POINTER__ > 4
 return _SHIFTL(G_TX_LOADTILE,24,3) | _SHIFTL(count,12,12) | _SHIFTL(GUEST_GET(g_combineBoundImage, Texture *)->stride/8>0 ? num/(GUEST_GET(g_combineBoundImage, Texture *)->stride/8):num,0,12);
#else
#line 52
 return _SHIFTL(G_TX_LOADTILE,24,3) | _SHIFTL(count,12,12) | _SHIFTL(g_combineBoundImage->stride/8>0 ? num/(g_combineBoundImage->stride/8):num,0,12);
#endif
}

static inline u32 blockWord4(void) {
   s32 num; s32 count;
#if __SIZEOF_POINTER__ > 4
   num=(GUEST_GET(g_combineBoundImage, Texture *)->stride/4>0 ? GUEST_GET(g_combineBoundImage, Texture *)->stride/4+2047:2048);
#else
#line 57
   num=(g_combineBoundImage->stride/4>0 ? g_combineBoundImage->stride/4+2047:2048);
#endif
#if __SIZEOF_POINTER__ > 4
   count=GUEST_GET(g_combineBoundImage, Texture *)->stride*GUEST_GET(g_combineBoundImage, Texture *)->rows-1;
#else
#line 58
   count=g_combineBoundImage->stride*g_combineBoundImage->rows-1;
#endif
   if(count>=2048) count=2047;
#if __SIZEOF_POINTER__ > 4
 return _SHIFTL(G_TX_LOADTILE,24,3) | _SHIFTL(count,12,12) | _SHIFTL(GUEST_GET(g_combineBoundImage, Texture *)->stride/4>0 ? num/(GUEST_GET(g_combineBoundImage, Texture *)->stride/4):num,0,12);
#else
#line 60
 return _SHIFTL(G_TX_LOADTILE,24,3) | _SHIFTL(count,12,12) | _SHIFTL(g_combineBoundImage->stride/4>0 ? num/(g_combineBoundImage->stride/4):num,0,12);
#endif
}

#if __SIZEOF_POINTER__ > 4
static __inline__ void rectangleEmit(u32 w0, u32 w1) { Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))); cmd->words.w0 = w0; cmd->words.w1 = w1; }
#else
#line 63
static __inline__ void rectangleEmit(u32 w0, u32 w1) { Gfx *cmd = g_displayListCursor++; cmd->words.w0 = w0; cmd->words.w1 = w1; }
#endif

static __inline__ void rectangleSync(void) {
 Gfx *cmd;
#if __SIZEOF_POINTER__ > 4
 if (g_combinePipelineSyncPending == 0) { g_combinePipelineSyncPending = 1; cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))); gDPPipeSync(cmd); }
#else
#line 67
 if (g_combinePipelineSyncPending == 0) { g_combinePipelineSyncPending = 1; cmd = g_displayListCursor++; gDPPipeSync(cmd); }
#endif
}

static inline f32 scaleClip(f32 delta, f32 ratio) { return ratio * delta; }

s32 Combine_LoadPalette(s32 bits, void *palette) {
    s32 result;

    result = 1;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_combineLoadedPalette, void *) != palette) {
#else
#line 76
    if (g_combineLoadedPalette != palette) {
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_combineLoadedPalette, palette);
#else
#line 77
        g_combineLoadedPalette = palette;
#endif
        sync();
        if (bits == 4) {
#if __SIZEOF_POINTER__ > 4
            gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_RGBA16);
#else
#line 80
            gDPSetTextureLUT(g_displayListCursor++, G_TT_RGBA16);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, GUEST_WORD(unsigned int, palette));
#else
#line 81
            gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, (unsigned int)palette);
#endif
#line 82
#if __SIZEOF_POINTER__ > 4
            gDPTileSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 82
            gDPTileSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_4b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#else
#line 83
            gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_4b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 84
            gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPLoadTLUTCmd(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 15);
#else
#line 85
            gDPLoadTLUTCmd(g_displayListCursor++, G_TX_LOADTILE, 15);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 86
            gDPPipeSync(g_displayListCursor++);
#endif
        } else if (bits == 8) {
#if __SIZEOF_POINTER__ > 4
            gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_RGBA16);
#else
#line 88
            gDPSetTextureLUT(g_displayListCursor++, G_TT_RGBA16);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, GUEST_WORD(unsigned int, palette));
#else
#line 89
            gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, (unsigned int)palette);
#endif
#line 90
#if __SIZEOF_POINTER__ > 4
            gDPTileSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 90
            gDPTileSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_4b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#else
#line 91
            gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_4b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 92
            gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPLoadTLUTCmd(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 255);
#else
#line 93
            gDPLoadTLUTCmd(g_displayListCursor++, G_TX_LOADTILE, 255);
#endif
#if __SIZEOF_POINTER__ > 4
            gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 94
            gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
        } else if (bits == 16) gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_NONE);
#else
#line 95
        } else if (bits == 16) gDPSetTextureLUT(g_displayListCursor++, G_TT_NONE);
#endif
        result = 0;
    }
    return result;
}

void Combine_BindImageTexture(Texture *image) {
 s32 paletteSame,flags,size;
 Texture *tex=image;
 if (image == 0) {
#if __SIZEOF_POINTER__ > 4
 g_combineBoundImageWidth=0; g_combineBoundImageHeight=0; ((Texture *)n64c_guest_set_ret(&g_combineBoundImage, (void *)(0)));
#else
#line 105
 g_combineBoundImageWidth=0; g_combineBoundImageHeight=0; g_combineBoundImage=0;
#endif
 g_combineImageRequiresChunks=0; g_combineImageChunkState=0; g_combineBoundImageMaskComponent=0;
 } else {
#if __SIZEOF_POINTER__ > 4
 GUEST_SET(g_combineBoundImage, tex); g_combineImageChunkState=0;
#else
#line 108
 g_combineBoundImage=tex; g_combineImageChunkState=0;
#endif
 g_combineBoundImageWidth=tex->width; g_combineBoundImageHeight=tex->height;
 g_combineBoundImagePixelType=Frontend_GetImagePixelType(&tex->format);
#if __SIZEOF_POINTER__ > 4
 g_combineBoundImageMaskComponent=Frontend_HasImageFormatMaskComponent(&GUEST_GET(g_combineBoundImage, Texture *)->format);
#else
#line 111
 g_combineBoundImageMaskComponent=Frontend_HasImageFormatMaskComponent(&g_combineBoundImage->format);
#endif
 flags=tex->flags;size=tex->size;
 g_combineImageRequiresChunks=0;
 if(flags>0 && size>2048) g_combineImageRequiresChunks=1;
 if(flags==0 && size>4096) g_combineImageRequiresChunks=1;
#if __SIZEOF_POINTER__ > 4
 paletteSame=Combine_LoadPalette(g_combineBoundImagePixelType,GUEST_GET(GUEST_GET(g_combineBoundImage, Texture *)->palette, void *));
#else
#line 116
 paletteSame=Combine_LoadPalette(g_combineBoundImagePixelType,g_combineBoundImage->palette);
#endif
#line 117
 if(g_combineImageRequiresChunks==0) {
  if(g_combineBoundImagePixelType==4) {
#if __SIZEOF_POINTER__ > 4
   gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_CI,G_IM_SIZ_16b,1,GUEST_GET(g_combineBoundImage, Texture *)->data);
#else
#line 119
   gDPSetTextureImage(g_displayListCursor++,G_IM_FMT_CI,G_IM_SIZ_16b,1,g_combineBoundImage->data);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_CI,G_IM_SIZ_16b,0,0,7,0,2,0,0,2,0,0);
#else
#line 120
   gDPSetTile(g_displayListCursor++,G_IM_FMT_CI,G_IM_SIZ_16b,0,0,7,0,2,0,0,2,0,0);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 121
   gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
   _GBI_CMD(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), _SHIFTL(G_LOADBLOCK,24,8), blockWord16());
#else
#line 122
   _GBI_CMD(g_displayListCursor++, _SHIFTL(G_LOADBLOCK,24,8), blockWord16());
#endif
#if __SIZEOF_POINTER__ > 4
   gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 123
   gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_CI,G_IM_SIZ_4b,(((s16)(u16)GUEST_GET(g_combineBoundImage, Texture *)->stride >> 1)+7)>>3,0,0,0,2,0,0,2,0,0);
#else
#line 124
   gDPSetTile(g_displayListCursor++,G_IM_FMT_CI,G_IM_SIZ_4b,(((s16)(u16)g_combineBoundImage->stride >> 1)+7)>>3,0,0,0,2,0,0,2,0,0);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),0,0,0,(GUEST_GET(g_combineBoundImage, Texture *)->stride-1)*4,(GUEST_GET(g_combineBoundImage, Texture *)->rows-1)*4);
#else
#line 125
   gDPSetTileSize(g_displayListCursor++,0,0,0,(g_combineBoundImage->stride-1)*4,(g_combineBoundImage->rows-1)*4);
#endif
  }
  else if(g_combineBoundImagePixelType==8) {
   if(paletteSame==0) {
#if __SIZEOF_POINTER__ > 4
    gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_CI,G_IM_SIZ_16b,0,0,7,0,2,0,0,2,0,0);
#else
#line 129
    gDPSetTile(g_displayListCursor++,G_IM_FMT_CI,G_IM_SIZ_16b,0,0,7,0,2,0,0,2,0,0);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 130
    gDPPipeSync(g_displayListCursor++);
#endif
   }
#if __SIZEOF_POINTER__ > 4
   gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 132
   gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_CI,G_IM_SIZ_8b,(GUEST_GET(g_combineBoundImage, Texture *)->stride+7)>>3,0,0,0,2,0,0,2,0,0);
#else
#line 133
   gDPSetTile(g_displayListCursor++,G_IM_FMT_CI,G_IM_SIZ_8b,(g_combineBoundImage->stride+7)>>3,0,0,0,2,0,0,2,0,0);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),0,0,0,(GUEST_GET(g_combineBoundImage, Texture *)->stride-1)*4,(GUEST_GET(g_combineBoundImage, Texture *)->rows-1)*4);
#else
#line 134
   gDPSetTileSize(g_displayListCursor++,0,0,0,(g_combineBoundImage->stride-1)*4,(g_combineBoundImage->rows-1)*4);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_CI,G_IM_SIZ_16b,1,GUEST_GET(g_combineBoundImage, Texture *)->data);
#else
#line 135
   gDPSetTextureImage(g_displayListCursor++,G_IM_FMT_CI,G_IM_SIZ_16b,1,g_combineBoundImage->data);
#endif
#if __SIZEOF_POINTER__ > 4
   _GBI_CMD(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), _SHIFTL(G_LOADBLOCK,24,8), blockWord8());
#else
#line 136
   _GBI_CMD(g_displayListCursor++, _SHIFTL(G_LOADBLOCK,24,8), blockWord8());
#endif
  }
  else if(g_combineBoundImagePixelType==16) {
#if __SIZEOF_POINTER__ > 4
   gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_RGBA,G_IM_SIZ_16b,1,GUEST_GET(g_combineBoundImage, Texture *)->data);
#else
#line 139
   gDPSetTextureImage(g_displayListCursor++,G_IM_FMT_RGBA,G_IM_SIZ_16b,1,g_combineBoundImage->data);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_RGBA,G_IM_SIZ_16b,0,0,7,0,2,0,0,2,0,0);
#else
#line 140
   gDPSetTile(g_displayListCursor++,G_IM_FMT_RGBA,G_IM_SIZ_16b,0,0,7,0,2,0,0,2,0,0);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 141
   gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
   _GBI_CMD(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), _SHIFTL(G_LOADBLOCK,24,8), blockWord4());
#else
#line 142
   _GBI_CMD(g_displayListCursor++, _SHIFTL(G_LOADBLOCK,24,8), blockWord4());
#endif
#if __SIZEOF_POINTER__ > 4
   gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 143
   gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_RGBA,G_IM_SIZ_16b,(GUEST_GET(g_combineBoundImage, Texture *)->stride*2+7)>>3,0,0,0,2,0,0,2,0,0);
#else
#line 144
   gDPSetTile(g_displayListCursor++,G_IM_FMT_RGBA,G_IM_SIZ_16b,(g_combineBoundImage->stride*2+7)>>3,0,0,0,2,0,0,2,0,0);
#endif
#if __SIZEOF_POINTER__ > 4
   gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),0,0,0,(GUEST_GET(g_combineBoundImage, Texture *)->stride-1)*4,(GUEST_GET(g_combineBoundImage, Texture *)->rows-1)*4);
#else
#line 145
   gDPSetTileSize(g_displayListCursor++,0,0,0,(g_combineBoundImage->stride-1)*4,(g_combineBoundImage->rows-1)*4);
#endif
  }
 }
 }
}

#if __SIZEOF_POINTER__ > 4
#include "render/native_queue.h"
extern _Bool n64c_native_ui_part(const char *name);
extern _Bool n64c_native_ui_image_packet(const void *image, u32 words[8]);
extern void n64c_native_ui_set_medallion_bar(const void *image);

/* The bound menu image and rectangle for the native seam; mirrors N64cUiImage in shim/render/native_ui.h. */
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

/* The edges (N64C_UI_EDGE_*) of the next bound image drawn natively that fade to black, 0 for none. */
static unsigned g_nativeFadeEdges;
/* Semantic menu role (N64C_MENU_ROLE_*) of the next bound image drawn natively, 0 for normal images. */
static unsigned g_nativeImageRole;

void Combine_SetNativeImageEdgeFade(unsigned edges) {
    g_nativeFadeEdges = edges;
}

void Combine_SetNativeImageRole(unsigned role) {
    g_nativeImageRole = role;
}

void Combine_RegisterMedallionBarTexture(void *texPtr) {
    Texture *tex = (Texture *)texPtr;
    NativeUiImage image;
    if (!tex || tex->data == 0) return;
    image.pixels = (const u8 *)guest_pointer(tex->data);
    image.palette = GUEST_GET(tex->palette, const u8 *);
    image.pixelType = Frontend_GetImagePixelType(&tex->format);
    image.width = tex->width;
    image.height = tex->height;
    image.stride = tex->stride;
    image.rows = tex->rows;
    image.maskComponent = Frontend_HasImageFormatMaskComponent(&tex->format) != 0;
    image.primAlpha = 1;
    image.swizzled = ((tex->flags > 0 && tex->size > 2048) || (tex->flags == 0 && tex->size > 4096)) &&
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
    n64c_native_ui_set_medallion_bar(&image);
}

/* The image whose texels fill the clear texels of the next bound image drawn natively, and where its top left lies in
 * that image (texels). The menu rock has a window cut out for its inset: the two are drawn as one picture, so the inset
 * has no rectangle of its own to place, clip or seam. NULL clears it. */
static Texture *g_nativeUnderlay;
static int g_nativeUnderlayX, g_nativeUnderlayY;

void Combine_SetNativeImageUnderlay(void *under, int texelX, int texelY) {
    g_nativeUnderlay = (Texture *)under;
    g_nativeUnderlayX = texelX;
    g_nativeUnderlayY = texelY;
}

/* Draws the bound menu image natively: one queued packet (render/native_queue.h) in place of the texture load and the
 * rectangle.
 * Returns 0 when the packet cannot be written (switch off, an image the packet cannot carry), and the
 * caller then writes the guest's own rectangle.
 * N64 quirks erased: the 4 KiB texture memory limit that split a big image into chunk draws (the whole image is one
 * draw), and the 8 byte texture row rounding. Look kept: the quarter pixel rectangle edges and the bilinear filter. */
static int combine_native_image_rect(f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1, u32 color) {
    NativeUiImage image;
    NativeUiImage under;
    u32 words[8];
    Texture *tex;

    if (!n64c_native_ui_part("image") || g_combineBoundImage.gword == 0) {
        return 0;
    }
    tex = GUEST_GET(g_combineBoundImage, Texture *);
    if (tex->data == 0) {
        return 0;
    }
    image.pixels = (const u8 *)guest_pointer(tex->data);
    image.palette = GUEST_GET(tex->palette, const u8 *);
    image.pixelType = g_combineBoundImagePixelType;
    image.width = tex->width;
    image.height = tex->height;
    image.stride = tex->stride;
    image.rows = tex->rows;
    image.maskComponent = g_combineBoundImageMaskComponent != 0;
    image.primAlpha = g_primitiveRenderFlagSelect3000 != 0;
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
    if (g_nativeUnderlay != 0 && g_nativeUnderlay->data != 0) {
        under.pixels = (const u8 *)guest_pointer(g_nativeUnderlay->data);
        under.palette = GUEST_GET(g_nativeUnderlay->palette, const u8 *);
        under.pixelType = image.pixelType;
        under.width = g_nativeUnderlay->width;
        under.height = g_nativeUnderlay->height;
        under.stride = g_nativeUnderlay->stride;
        under.rows = g_nativeUnderlay->rows;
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
    if (!n64c_native_ui_image_packet(&image, words)) {
        return 0;
    }
    n64c_native_queue_texrect_words(GUEST_GET(g_displayListCursor, Gfx *), words);
    return 1;
}
#endif

void Combine_DrawClippedImageRectangle(f32 x,f32 y, f32 unusedDepth, f32 width, f32 height, f32 startU, f32 startV, f32 endU, f32 endV, u32 color) {
    s32 clipLeft;
    s32 clipTop;
    s32 clipRight;
    s32 clipBottom;
    Gfx *unusedDisplayListCursor1;
    Gfx *unusedDisplayListCursor2;
    Gfx *unusedDisplayListCursor3;
    Gfx *unusedDisplayListCursor4;
    Gfx *unusedDisplayListCursor5;
    Gfx *unusedDisplayListCursor6;
    Gfx *unusedDisplayListCursor7;
    Gfx *unusedDisplayListCursor8;
    Gfx *unusedDisplayListCursor9;
    Gfx *unusedDisplayListCursor10;
    f32 rectangleX;
    f32 rectangleY;
    f32 savedLeft;
    f32 savedTop;
    f32 delta;
    f32 horizontalClipDelta;
    f32 rightU;
    f32 bottomV;
    f32 rectangleHeight;
    f32 savedStartU;
    f32 savedStartV;
    s32 defaultMode;
    s32 textureRenderMode;
    s32 mode;
    f32 leftU;
    f32 topV;
    f32 rectangleWidth;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
    u32 packedRgbColor;

    rectangleWidth = width;
    rectangleHeight = height;
    leftU = startU;
    topV = startV;
    rightU = endU;
    rectangleX = x;
    bottomV = endV;
    rectangleY = y;
    if ((g_combineRenderSwitches.z == 0) || (g_combineRenderSwitches.y == 0)) {
        g_combineTexturedRectangleState = 0;
        g_combinePipelineSyncPending = 0;
#if __SIZEOF_POINTER__ > 4
        if (Combine_DrawGradientQuadNative(rectangleX, rectangleY, rectangleWidth, rectangleHeight, (u32) color, (u32) color, (u32) color, (u32) color)) {
            return;
        }
#endif
        Combine_SetRenderMode(12);
        Combine_SetCombineMode(5);
        if (g_combineTextureTileMode != 7) {
            g_combineTextureTileMode = 7;
            rectangleSync();
            rectangleEmit(0xE3000C00, 0);

        }
        if (g_combineTextureRenderMode != 14) {
            g_combineTextureRenderMode = 14;
            rectangleSync();
            rectangleEmit(0xD7000000, 0x80008000);

        }
        if (g_combineRenderSwitches.x == 0) {
            Combine_SetPrimitiveVertexMode(9);
            Combine_DrawClippedGradientQuad(rectangleX, rectangleY, rectangleWidth, rectangleHeight, (u32) color, (u32) color, (u32) color, (u32) color);
        }
    } else if (g_combineRenderSwitches.x == 0) {
        g_combinePipelineSyncPending = 0;
        Combine_SetRenderMode(12);
        defaultMode = 13;
        textureRenderMode = defaultMode;
        if (g_combineTexturingEnabled == 0) {
            textureRenderMode = 14;
        }
        if (textureRenderMode != g_combineTextureRenderMode) {
            g_combineTextureRenderMode = textureRenderMode;
            rectangleSync();
            if (textureRenderMode == defaultMode) rectangleEmit(0xD7000002, 0x80008000);
            else if (textureRenderMode == 14) rectangleEmit(0xD7000000, 0x80008000);
        }
        if (color != g_combineRectangleColor) {
            g_combineRectangleColor = color;
            packedRgbColor = (((u32) color >> 16) << 24) | ((color & 0xFF00) << 8) | ((color & 0xFF) << 8);
            rectangleEmit(0xFB000000, packedRgbColor);
            rectangleEmit(0xFA000000, packedRgbColor | ((u32)color >> 24));
        }
        if (g_combineTextureTileMode != 7) {
            g_combineTextureTileMode = 7;
            rectangleSync();
            rectangleEmit(0xE3000C00, 0);

        }
        mode = 2;
        if (g_combineBoundImageMaskComponent != 0) {
            mode = 1;
        }
        Combine_SetCombineMode(mode);
        if (g_combineImageRequiresChunks == 0 && rectangleWidth > 0.0f && rectangleHeight > 0.0f &&
            rightU >= leftU && bottomV >= topV) {
            extern void Rect_EmitTextureRectF(f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1);
            f32 fx0 = rectangleX;
            f32 fy0 = rectangleY;
            f32 fx1 = rectangleX + rectangleWidth;
            f32 fy1 = rectangleY + rectangleHeight;
            f32 cLeft, cTop, cRight, cBottom;
            g_combineTexturedRectangleState = 19;
            N64Eng_GetClipBounds(&clipLeft, &clipTop, &clipRight, &clipBottom);
            cLeft = (f32)clipLeft;
            cTop = (f32)clipTop;
            cRight = (f32)(clipRight + 1);
            cBottom = (f32)(clipBottom + 1);
            if (fx1 > cLeft && fx0 < cRight && fy1 > cTop && fy0 < cBottom) {
                if (fy0 < cTop) {
                    f32 span = fy1 - fy0;
                    topV += (bottomV - topV) * ((cTop - fy0) / span);
                    fy0 = cTop;
                }
                if (fy1 > cBottom) {
                    f32 span = fy1 - fy0;
                    bottomV = topV + (bottomV - topV) * ((cBottom - fy0) / span);
                    fy1 = cBottom;
                }
                if (fx0 < cLeft) {
                    f32 span = fx1 - fx0;
                    leftU += (rightU - leftU) * ((cLeft - fx0) / span);
                    fx0 = cLeft;
                }
                if (fx1 > cRight) {
                    f32 span = fx1 - fx0;
                    rightU = leftU + (rightU - leftU) * ((cRight - fx0) / span);
                    fx1 = cRight;
                }
#if __SIZEOF_POINTER__ > 4
                if (!combine_native_image_rect(fx0, fy0, fx1, fy1, leftU, topV, rightU, bottomV, color))
#endif
                Rect_EmitTextureRectF(fx0, fy0, fx1, fy1, leftU, topV, rightU, bottomV);
            }
            return;
        }
#line 261
        left = (s32) rectangleX;
        top = (s32) rectangleY;
        g_combineTexturedRectangleState = 19;
        right = (s32) ((rectangleX + rectangleWidth) - g_textureRectangleInclusivePixelOffset);
        bottom = (s32) ((rectangleY + rectangleHeight) - g_textureRectangleInclusivePixelOffset);
        if (right < left) {
            savedLeft = (f32) left;
            left = right;
            right = (s32) savedLeft;
            savedStartU = leftU;
            leftU = rightU;
            rightU = savedStartU;
            rectangleWidth = -rectangleWidth;
        }
        if (bottom < top) {
            savedTop = (f32) top;
            top = bottom;
            bottom = (s32) savedTop;
            savedStartV = topV;
            topV = bottomV;
            bottomV = savedStartV;
            rectangleHeight = -rectangleHeight;
        }
        N64Eng_GetClipBounds(&clipLeft, &clipTop, &clipRight, &clipBottom);
        if ((clipRight < right) || (left < clipLeft) || (clipBottom < bottom) || (top < clipTop)) {
            if ((clipRight >= left) && (clipBottom >= top) && (right >= clipLeft) && (bottom >= clipTop)) {
                if (top < clipTop) {
                    delta = bottomV - topV;
                    delta=scaleClip(delta, ((f32) (clipTop - top) / rectangleHeight));
                    top = clipTop;
                    rectangleHeight = (f32) ((bottom - top) + 1);
                    topV = (topV + delta);
                }
                if (clipBottom < bottom) {
                    delta = ((f32) (clipBottom - top) / rectangleHeight) * (bottomV - topV);
                    bottom = clipBottom;
                    bottomV = topV + delta;
                }
                if (left < clipLeft) {
                    horizontalClipDelta = rightU - leftU;
                    horizontalClipDelta=scaleClip(horizontalClipDelta, ((f32) (clipLeft - left) / rectangleWidth));
                    left = clipLeft;
                    rectangleWidth = (f32) ((right - left) + 1);
                    leftU = (leftU + horizontalClipDelta);
                }
                if (clipRight < right) {
                    horizontalClipDelta = ((f32) (clipRight - left) / rectangleWidth) * (rightU - leftU);
                    right = clipRight;
                    rightU = leftU + horizontalClipDelta;
                }
                goto block_51;
            }
        } else {
block_51:
#if __SIZEOF_POINTER__ > 4
            /* The edges here are inclusive pixels, so the native rectangle ends one pixel past right and bottom. */
            if (rightU >= leftU && bottomV >= topV &&
                combine_native_image_rect((f32)left, (f32)top, (f32)(right + 1), (f32)(bottom + 1), leftU, topV, rightU, bottomV, color)) {
            } else
#endif
            if ((rightU < leftU) || (bottomV < topV) || (g_combineImageRequiresChunks != 0)) {
                Combine_DrawTextureRectangleChunks(left, top, right, bottom, leftU, topV, rightU, bottomV);
            } else {
                Rect_EmitTextureRect(left, top, right, bottom, leftU, topV, rightU, bottomV);
            }
        }
    }
}

void Combine_DrawTextureRectangleChunks(s32 x0, s32 y0, s32 x1, s32 y1, f32 u0, f32 v0, f32 u1, f32 v1) {
    s32 scale;
    s32 dsdx;
    s32 dtdy;
    s32 rowBytes;
    s32 rows;
    s32 sStart;
    s32 vOff;
    s32 started;
    s32 bpp;
    s32 w;
    s32 st4;
    s32 h;
    s32 stride;
    s32 dx;
    s32 dy;
    s32 chunk;
    s32 y;
    s32 yNext;
    s32 yTop;
    s32 yBot;
    s32 tOff;
    u32 data;
    f32 fh;
    s32 intH;
    s32 loadRows;
    s32 tileRows;

    started = 0;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_combineBoundImage, Texture *)->width == 0) {
#else
#line 351
    if (g_combineBoundImage->width == 0) {
#endif
        return;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_combineBoundImage, Texture *)->height == 0) {
#else
#line 354
    if (g_combineBoundImage->height == 0) {
#endif
        return;
    }
    if (x0 == x1) {
        return;
    }
    if (y0 == y1) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    w = GUEST_GET(g_combineBoundImage, Texture *)->width;
#else
#line 363
    w = g_combineBoundImage->width;
#endif
    dx = x1 - x0 + 1;
    dsdx = (s32)((u1 - u0) * (f32)w * g_textureRectangleDerivativeScale) / dx;
#if __SIZEOF_POINTER__ > 4
    h = GUEST_GET(g_combineBoundImage, Texture *)->height;
#else
#line 366
    h = g_combineBoundImage->height;
#endif
    fh = (v1 - v0) * (f32)h;
    dy = y1 - y0 + 1;
    intH = (s32)fh;
    dtdy = (s32)(fh * g_textureRectangleDerivativeScale) / dy;
#if __SIZEOF_POINTER__ > 4
    stride = GUEST_GET(g_combineBoundImage, Texture *)->stride;
#else
#line 371
    stride = g_combineBoundImage->stride;
#endif
    bpp = g_combineBoundImagePixelType;
    g_combineImageChunkState = 0;
    if (intH == 0) {
        scale = 1000;
    } else {
        scale = (s32)((f32)dy * g_textureRectangleDerivativeScale / fh);
    }
    x0 = x0 << 10;
    y0 = y0 << 10;
    y1 = y1 << 10;
    x1 = x1 << 10;
    vOff = (s32)(v0 * (f32)h * g_textureRectangleCoordinateScales[0]);
    switch (bpp) {
    case 4:
#if __SIZEOF_POINTER__ > 4
        st4 = (s16)(u16)GUEST_GET(g_combineBoundImage, Texture *)->stride;
#else
#line 386
        st4 = (s16)(u16)g_combineBoundImage->stride;
#endif
        chunk = (0x1000 / st4) & ~1;
        rowBytes = st4 / 2;
        break;
    case 8:
#if __SIZEOF_POINTER__ > 4
        chunk = (0x800 / GUEST_GET(g_combineBoundImage, Texture *)->stride) & ~1;
#else
#line 391
        chunk = (0x800 / g_combineBoundImage->stride) & ~1;
#endif
#if __SIZEOF_POINTER__ > 4
        rowBytes = GUEST_GET(g_combineBoundImage, Texture *)->stride;
#else
#line 392
        rowBytes = g_combineBoundImage->stride;
#endif
        break;
    case 16:
#if __SIZEOF_POINTER__ > 4
        rowBytes = GUEST_GET(g_combineBoundImage, Texture *)->stride * 2;
#else
#line 395
        rowBytes = g_combineBoundImage->stride * 2;
#endif
#if __SIZEOF_POINTER__ > 4
        chunk = (0x800 / GUEST_GET(g_combineBoundImage, Texture *)->stride) & ~1;
#else
#line 396
        chunk = (0x800 / g_combineBoundImage->stride) & ~1;
#endif
        break;
    case 24:
#if __SIZEOF_POINTER__ > 4
        rowBytes = GUEST_GET(g_combineBoundImage, Texture *)->stride * 4;
#else
#line 399
        rowBytes = g_combineBoundImage->stride * 4;
#endif
#if __SIZEOF_POINTER__ > 4
        chunk = (0x400 / GUEST_GET(g_combineBoundImage, Texture *)->stride) & ~1;
#else
#line 400
        chunk = (0x400 / g_combineBoundImage->stride) & ~1;
#endif
        break;
    default:
        rowBytes = 0;
        chunk = 0;
        break;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_combineBoundImage, Texture *)->height < chunk) {
#else
#line 407
    if (g_combineBoundImage->height < chunk) {
#endif
#if __SIZEOF_POINTER__ > 4
        chunk = GUEST_GET(g_combineBoundImage, Texture *)->height;
#else
#line 408
        chunk = g_combineBoundImage->height;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    rows = GUEST_GET(g_combineBoundImage, Texture *)->height;
#else
#line 410
    rows = g_combineBoundImage->height;
#endif
    sStart = (s32)(u0 * (f32)w * g_textureRectangleCoordinateScales[1]);
    y = 0;
    tileRows = chunk;
    if (rows >= 0) {
        do {
            if (y >= rows) {
                break;
            }
            loadRows = (rows - y) < chunk ? (rows - y) : chunk;
            yNext = y + loadRows;
            yTop = y0 + (scale * (y * 0x400 - vOff) >> 10);
            yBot = y0 + (scale * (yNext * 0x400 - vOff) >> 10) - 0x400;
            if (yNext >= rows && v1 >= v0 && yBot < y1) {
                yBot = y1;
            }
#if __SIZEOF_POINTER__ > 4
            data = GUEST_GET(g_combineBoundImage, Texture *)->data + y * rowBytes;
#else
#line 418
            data = g_combineBoundImage->data + y * rowBytes;
#endif
            y = yNext;
            tOff = 0;
            if (yBot < yTop) {
                tOff = yTop;
                yTop = yBot;
                yBot = tOff;
                tOff = (loadRows - 1) * 0x400;
            }
            if (yTop <= y1 && y0 <= yBot) {
                if (yTop < y0) {
                    tOff = tOff + ((s32)((y0 - yTop) * dtdy) >> 10);
                    yTop = y0;
                }
                if (y1 < yBot) {
                    yBot = y1;
                }
                {
                    s32 activeRows = loadRows;
                if (g_combineImageRequiresChunks == 0) {
                    switch (bpp) {
                    case 4:
#if __SIZEOF_POINTER__ > 4
                        gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, data);
#else
#line 438
                        gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, data);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 439
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 440
                        gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, ((((stride * activeRows + 3) >> 2) - 1) < 2047 ? (((stride * activeRows + 3) >> 2) - 1) : 2047), ((1 << 11) + (1 > stride / 16 ? 1 : stride / 16) - 1) / (1 > stride / 16 ? 1 : stride / 16));
#else
#line 441
                        gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, ((((stride * activeRows + 3) >> 2) - 1) < 2047 ? (((stride * activeRows + 3) >> 2) - 1) : 2047), ((1 << 11) + (1 > stride / 16 ? 1 : stride / 16) - 1) / (1 > stride / 16 ? 1 : stride / 16));
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 442
                        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_4b, ((stride >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 443
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_4b, ((stride >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#else
#line 444
                        gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#endif
                        break;
                    case 8:
#if __SIZEOF_POINTER__ > 4
                        gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, data);
#else
#line 447
                        gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, data);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 448
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 449
                        gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, ((((stride * activeRows + 1) >> 1) - 1) < 2047 ? (((stride * activeRows + 1) >> 1) - 1) : 2047), ((1 << 11) + (1 > stride / 8 ? 1 : stride / 8) - 1) / (1 > stride / 8 ? 1 : stride / 8));
#else
#line 450
                        gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, ((((stride * activeRows + 1) >> 1) - 1) < 2047 ? (((stride * activeRows + 1) >> 1) - 1) : 2047), ((1 << 11) + (1 > stride / 8 ? 1 : stride / 8) - 1) / (1 > stride / 8 ? 1 : stride / 8));
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 451
                        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_8b, (stride + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 452
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_8b, (stride + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#else
#line 453
                        gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#endif
                        break;
                    case 16:
#if __SIZEOF_POINTER__ > 4
                        gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, data);
#else
#line 456
                        gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, data);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 457
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 458
                        gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, ((stride * activeRows - 1) < 2047 ? (stride * activeRows - 1) : 2047), ((1 << 11) + (1 > stride / 4 ? 1 : stride / 4) - 1) / (1 > stride / 4 ? 1 : stride / 4));
#else
#line 459
                        gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, ((stride * activeRows - 1) < 2047 ? (stride * activeRows - 1) : 2047), ((1 << 11) + (1 > stride / 4 ? 1 : stride / 4) - 1) / (1 > stride / 4 ? 1 : stride / 4));
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 460
                        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, (stride * 2 + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 461
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, (stride * 2 + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#else
#line 462
                        gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#endif
                        break;
                    }
                } else {
                    switch (bpp) {
                    case 4:
#if __SIZEOF_POINTER__ > 4
                        gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, data);
#else
#line 468
                        gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, data);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 469
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 470
                        gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, ((((stride * activeRows + 3) >> 2) - 1) < 2047 ? (((stride * activeRows + 3) >> 2) - 1) : 2047), 0);
#else
#line 471
                        gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, ((((stride * activeRows + 3) >> 2) - 1) < 2047 ? (((stride * activeRows + 3) >> 2) - 1) : 2047), 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 472
                        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_4b, ((stride >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 473
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_4b, ((stride >> 1) + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#else
#line 474
                        gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#endif
                        break;
                    case 8:
                        if (!started || tileRows != activeRows) {
                            if (!started) {
                                started = 1;
#if __SIZEOF_POINTER__ > 4
                                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
                                gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_8b, (stride + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
                                gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
                                gDPSetTile(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_8b, (stride + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
                            } else {
#if __SIZEOF_POINTER__ > 4
                                gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
                                gDPPipeSync(g_displayListCursor++);
#endif
                            }
#if __SIZEOF_POINTER__ > 4
                            gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
                            gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
                            gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
                            gDPPipeSync(g_displayListCursor++);
#endif
                            tileRows = activeRows;
                        }
#if __SIZEOF_POINTER__ > 4
                        gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 484
                        gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_CI, G_IM_SIZ_16b, 1, data);
#else
#line 485
                        gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_CI, G_IM_SIZ_16b, 1, data);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, ((((stride * activeRows + 1) >> 1) - 1) < 2047 ? (((stride * activeRows + 1) >> 1) - 1) : 2047), 0);
#else
#line 486
                        gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, ((((stride * activeRows + 1) >> 1) - 1) < 2047 ? (((stride * activeRows + 1) >> 1) - 1) : 2047), 0);
#endif
                        break;
                    case 16:
#if __SIZEOF_POINTER__ > 4
                        gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, data);
#else
#line 489
                        gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, data);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 490
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 491
                        gDPLoadSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, ((stride * activeRows - 1) < 2047 ? (stride * activeRows - 1) : 2047), 0);
#else
#line 492
                        gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, ((stride * activeRows - 1) < 2047 ? (stride * activeRows - 1) : 2047), 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 493
                        gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, (stride * 2 + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#else
#line 494
                        gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, (stride * 2 + 7) >> 3, 0, G_TX_RENDERTILE, 0, G_TX_CLAMP, 0, 0, G_TX_CLAMP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
                        gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#else
#line 495
                        gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (stride - 1) * 4, (activeRows - 1) * 4);
#endif
                        break;
                    }
                }
                }
#if __SIZEOF_POINTER__ > 4
                gSPTextureRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), x0 >> 8, yTop >> 8, (x1 >> 8) + 4, (yBot >> 8) + 4, 0, sStart >> 5, tOff >> 5, dsdx, dtdy);
#else
#line 499
                gSPTextureRectangle(g_displayListCursor++, x0 >> 8, yTop >> 8, (x1 >> 8) + 4, (yBot >> 8) + 4, 0, sStart >> 5, tOff >> 5, dsdx, dtdy);
#endif
            }
        } while (y <= rows);
    }
}
