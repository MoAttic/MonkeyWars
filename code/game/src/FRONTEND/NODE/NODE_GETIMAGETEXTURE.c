#include "FRONTEND/ARCHIVEDATA.H"
#include "PORT/STORAGE_VIEW.H"
#include "MENU/GFX/IMAGE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MATH/CORE_ENG.H"
#include "RESMGR/resmgr_stream_callbacks.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SLOTRECATCV1.H"
#include "TYPES.H"
#include "FRONTEND/NODE_GETIMAGETEXTURE.H"
#include "FRONTEND/NODE_RELEASECHUNKIMAGES.H"
#include "RESMGR/resmgr_stream_io.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "RESMGR/resmgr_string_memory.H"
#include "FRONTEND/FRONTEND_CONFIGUREIMAGECONVERSION.H"
extern void *g_frontendResourceTextureTimers;
/* The static half of texture index's record (size, depth, palette size, data offsets) comes from the decoded native
   UI descriptors (code/assets/ui_archive_host.c). The guest table keeps only the runtime half (handle, flags). The
   returned record is valid until the next call. An index the archive does not hold gives an all zero record. */
extern int pack_ui_texture(u32 texture, s16 *bitsPerPixel, s16 *width, s16 *height, s16 *clutColors, s32 *imageOffset,
                           s32 *clutOffset);
static ArchiveTextureEntry s_nativeTextureRecord;
static ArchiveTextureEntry *Node_NativeTextureRecord(s32 index) {
    ArchiveTextureEntry *record = &s_nativeTextureRecord;
    record->imageHandle = 0;
    record->flags = 0;
    record->reservedWord = 0;
    if (index < 0 || !pack_ui_texture((u32)index, &record->bitsPerPixel, &record->width, &record->height,
                                      &record->paletteCount, &record->pixelOffset, &record->paletteOffset)) {
        record->bitsPerPixel = record->width = record->height = record->paletteCount = 0;
        record->pixelOffset = record->paletteOffset = 0;
    }
    return record;
}
extern void *g_frontendResourceTextures;
extern struct t_resource g_frontendResourceState;

extern void XStdio_CloseStream(void);
extern void *Cache_AllocateMemory(s32 size);
extern void Frontend_ConfigureOwnedImage(void *id, unsigned char format, s16 width, s16 height, short stride, short rows, s32 a6, s32 size, void *pixels, s32 a9, s32 paletteBytes, void *palette, short colors);

/* The palette is read from the archive stream as raw bytes (the PI serves texels and TLUTs in cartridge byte order),
   and the original reads its entries with lhu / lw, i.e. big-endian. On a little-endian host a native read swaps the
   bytes: the alpha test then looks at the wrong byte, takes opaque palettes as keyed (format 20/30 for 22/32) and
   stores a swapped chroma key. */
static inline u32 Node_ReadPaletteHalfword(const u16 *palette, s32 i) {
    const u8 *entry = (const u8 *)palette + i * 2;

    return ((u32)entry[0] << 8) | entry[1];
}

static inline u32 Node_ReadPaletteWord(const s32 *palette, s32 i) {
    const u8 *entry = (const u8 *)palette + i * 4;

    return ((u32)entry[0] << 24) | ((u32)entry[1] << 16) | ((u32)entry[2] << 8) | entry[3];
}

/* Tears down the UI resource set: releases eligible entries, closes active
   subsystems, frees each nested chunk allocation and the shared tables, then
   clears the complete state record. */






extern unsigned char g_frontendResourceTextureCount[];
#define g_frontendResourceTextureCount STORAGE_VIEW(g_frontendResourceTextureCount, s16)
extern unsigned char g_frontendResourceFontCount[];
#define g_frontendResourceFontCount STORAGE_VIEW(g_frontendResourceFontCount, s16)

extern void *g_frontendResourceFonts;


extern void Node_ReleaseRetainedImageSlot(s32 i);

extern void Node_ReleaseActiveChunkImages(void);

extern void Node_ReleaseUnprotectedBuffers(s32), Node_UpdateImageReleaseTimers(s32), Node_ReleaseAllChunkImages(void);


/* Expires cached UI resources against the current tick from ENG_GetFrameCounter unless the cache is
   locked: releases through Node_ReleaseRetainedImageSlot the first flagged entry whose unretained resource has an
   id below the tick and stops; otherwise, for each live chunk, clears every flagged slot whose time
   has passed (freeing its data through Image_ReleaseImage) and stops as soon as a chunk still holds live
   slots after one expires, freeing through Node_ReleaseChunkImages and clearing each chunk left empty. */

















/* Returns a texture's resource id, first loading its pixel and 16-bit palette data, detecting a transparent palette entry and creating the texture resource when it is not yet loaded, and in both cases updates the texture's usage record for the requested mode (1 stamps the next expiry time, 2 pins it, 3 counts a reference); the opened file handle is stored through the header symbol as in the paletted texture loader, and the resource id is held in two locals (the second passed to Smp_CopyAndSwizzleImage), which reproduces the cartridge's three stack slots. */
















extern void Frontend_ClearOwnedImage(void *id);

extern void Smp_CopyAndSwizzleImage(void *texture, void *id);

static inline void touch(s32 index, s32 mode) {
    switch (mode) {
        case 1:
            if (((struct FrontendTextureTimerEntry *)g_frontendResourceState.TexTimer)[index].id != -1) {
                ((struct FrontendTextureTimerEntry *)g_frontendResourceState.TexTimer)[index].id = ENG_GetFrameCounter() + 10;
            }
            break;
        case 2:
            ((struct FrontendTextureTimerEntry *)g_frontendResourceState.TexTimer)[index].id = -1;
            break;
        case 3:
            ((struct FrontendTextureTimerEntry *)g_frontendResourceState.TexTimer)[index].retained++;
            break;
    }
}

/* Loads texture and palette data, detects transparency and creates the requested texture resource, storing the opened file handle through the header symbol (a codegen choice that keeps the handle address separate from the header base). */










void Node_CloseResourceArchive(void) {
    int i;
    t_resource *r = &g_frontendResourceState;
    if (r->In) XStdio_CloseStream();
    Node_ReleaseUnprotectedBuffers(1);
    for (i = 0; i < r->NTextures; ++i)
        if (((_sm_texture_element *)r->Texture)[i].SMFlags & 1)
            Image_ReleaseImage(&((OwnedImage *)r->VramPool)[i]);
    for (i = 0; i < r->NFonts; ++i) {
        _sm_font *font = &((_sm_font *)r->Font)[i];
        Node_ReleaseChunkImages(i);
        if (font->Clut) {
            Cache_FreeMemory(*(void **)font->Clut);
            Cache_FreeMemory(font->Clut);
        }
        Cache_FreeMemory(*(void **)font->Char);
        Cache_FreeMemory(font->Char);
    }
    void *tables[] = {r->Texture, r->ChromaKey, r->TexTimer, r->VramPool, r->Font, r->FontTable,
                      r->LangTable, r->StringBuffer, r->StringTable, r->Screen, r->ScreenFlags, r->RefCount};
    for (i = 0; i < sizeof tables / sizeof *tables; ++i)
        if (tables[i]) Cache_FreeMemory(tables[i]);
    XPlus_FillBytes(r, 0, sizeof *r);
}

void Node_EvictExpiredImages(void) {
    int i;
    t_resource *r = &g_frontendResourceState;
    s32 now = ENG_GetFrameCounter();
    if (r->NeverFreeResources) return;
    for (i = 0; i < r->NTextures; ++i) {
        struct FrontendTextureTimerEntry *timer = &((struct FrontendTextureTimerEntry *)r->TexTimer)[i];
        if (((_sm_texture_element *)r->Texture)[i].SMFlags & 1 &&
            timer->id != -1 && !timer->retained && timer->id < now) {
            Node_ReleaseRetainedImageSlot(i);
            return;
        }
    }
    for (i = 0; i < r->NFonts; ++i) {
        _sm_font *font = &((_sm_font *)r->Font)[i];
        if (!font->Active || !font->CharBits[0]) continue;
        for (int j = 0; j < ((ArchiveFontRecord *)font->TableEntry)->bitmapCount; ++j) {
            t_char *slots = ((t_char **)font->Char)[j];
            for (int k = 0; k < 96; ++k) {
                if ((slots[k].SMFlags & 1) && slots[k].CharTimer < now) {
                    Image_ReleaseImage(&slots[k].Vram);
                    slots[k].CharTimer = 0;
                    slots[k].SMFlags &= ~1;
                    if (--font->Active) return;
                }
            }
        }
        if (!font->Active) Node_ReleaseChunkImages(i);
    }
}

void *Node_GetImageTexture(s32 index, s32 mode) {
    OwnedImage *id;
    OwnedImage *texture;
    u16 *palette;
    void *pixels;
    s32 paletteBytes;
    s32 stride;
    s32 transparent;
    s32 size;
    s32 i;
    s32 format;
    ArchiveTextureEntry *entry;

    if (((_sm_texture_element *)g_frontendResourceState.Texture)[index].SMFlags & 1) {
        touch(index, mode);
        return &((OwnedImage *)g_frontendResourceState.VramPool)[index];
    }
    palette = 0;
    paletteBytes = 0;
    id = &((OwnedImage *)g_frontendResourceState.VramPool)[index];
    stride = 0;
    Frontend_GetTimeSeconds();
    g_frontendResourceState.In = XStdio_OpenStream(g_frontendResourceState.Name, &s_frontendResourceOpenMode);
    entry = Node_NativeTextureRecord(index);
#line 268
    transparent = 0;
    if (entry->bitsPerPixel == 8) {
        stride = (entry->width + 7) & -8;
    } else if (entry->bitsPerPixel == 4) {
        stride = (entry->width + 15) & -16;
    } else if (entry->bitsPerPixel == 16) {
        stride = (entry->width + 3) & -4;
    }
    Frontend_ClearOwnedImage(id);
    texture = id;
    size = stride * entry->height * entry->bitsPerPixel / 8;
    pixels = Cache_AllocateMemory(size);
    XStdio_SeekStream(g_frontendResourceState.In, g_frontendResourceState.Header.TextureData + entry->pixelOffset, 0);
    XStdio_ReadStream(pixels, size, 1, g_frontendResourceState.In);
    if (entry->paletteCount > 0) {
        paletteBytes = entry->paletteCount * 2;
        palette = Cache_AllocateMemory(paletteBytes);
        XStdio_SeekStream(g_frontendResourceState.In, g_frontendResourceState.Header.TextureData + entry->paletteOffset, 0);
        XStdio_ReadStream(palette, paletteBytes, 1, g_frontendResourceState.In);
        for (i = 0; i < entry->paletteCount; i++) {
            if (!(Node_ReadPaletteHalfword(palette, i) & 1)) {
                transparent = 1;
                ((s32 *)(g_frontendResourceState.ChromaKey))[index] = Node_ReadPaletteHalfword(palette, i);
                break;
            }
        }
        if (i == entry->paletteCount) {
            transparent = 0;
            ((s32 *)(g_frontendResourceState.ChromaKey))[index] = 0xFF000000;
        }
    }
    format = -1;
    if (entry->paletteCount > 0) {
        if (entry->bitsPerPixel == 8) {
            format = 32;
            if (transparent) {
                format = 30;
            }
        } else {
            format = 22;
            if (transparent) {
                format = 20;
            }
        }
    } else if (entry->bitsPerPixel == 16) {
        format = 5;
    } else if (entry->bitsPerPixel == 24) {
        format = 8;
    } else if (entry->bitsPerPixel == 32) {
        format = 12;
    }
    Frontend_ConfigureOwnedImage(((void *)(id)), format, entry->width, entry->height, stride, entry->height, 1, size, pixels, 1, paletteBytes,
                  palette, entry->paletteCount);
    Smp_CopyAndSwizzleImage(((void *)(texture)), ((void *)(id)));
    ((_sm_texture_element *)g_frontendResourceState.Texture)[index].SMFlags |= 1;
    XStdio_CloseStream();
    g_frontendResourceState.In = 0;
    Frontend_GetTimeSeconds();
    touch(index, mode);
    return &((OwnedImage *)g_frontendResourceState.VramPool)[index];
}

void Node_LoadTextureIntoOutput(s32 index, void *output) {
    s32 *palette;
    s32 *pixels;
    s32 paletteBytes;
    s32 stride;
    s32 transparent;
    s32 size;
    s32 i;
    s32 format;
    ArchiveTextureEntry *entry;

    if (((_sm_texture_element *)g_frontendResourceState.Texture)[index].SMFlags & 1) {
        Frontend_CopyOwnedImage(((OwnedImage *)(output)), ((OwnedImage *)(&((OwnedImage *)g_frontendResourceState.VramPool)[index])));
#line 343
        return;
    }
    palette = 0;
    paletteBytes = 0;
    stride = 0;
    g_frontendResourceState.In = XStdio_OpenStream(g_frontendResourceState.Name, &s_frontendResourceOpenMode);
    entry = Node_NativeTextureRecord(index);
#line 350
    transparent = 0;
    if (entry->bitsPerPixel == 8) {
        stride = (entry->width + 7) & -8;
    } else if (entry->bitsPerPixel == 4) {
        stride = (entry->width + 15) & -16;
    } else if (entry->bitsPerPixel == 16) {
        stride = (entry->width + 3) & -4;
    }
    size = stride * entry->height * entry->bitsPerPixel / 8;
    pixels = Cache_AllocateMemory(size);
    XStdio_SeekStream(g_frontendResourceState.In, g_frontendResourceState.Header.TextureData + entry->pixelOffset, 0);
    XStdio_ReadStream(pixels, size, 1, g_frontendResourceState.In);
    if (entry->paletteCount > 0) {
        paletteBytes = entry->paletteCount * 2;
        palette = Cache_AllocateMemory(paletteBytes);
        XStdio_SeekStream(g_frontendResourceState.In, g_frontendResourceState.Header.TextureData + entry->paletteOffset, 0);
        XStdio_ReadStream(palette, paletteBytes, 1, g_frontendResourceState.In);
        for (i = 0; i < entry->paletteCount; i++) {
            if (!(Node_ReadPaletteWord(palette, i) & 0xFF000000)) {
                transparent = 1;
                ((s32 *)(g_frontendResourceState.ChromaKey))[index] = Node_ReadPaletteWord(palette, i);
                break;
            }
        }
        if (i == entry->paletteCount) {
            transparent = 0;
            ((s32 *)(g_frontendResourceState.ChromaKey))[index] = 0xFF000000;
        }
    }
    format = -1;
    if (entry->paletteCount > 0) {
        if (entry->bitsPerPixel == 8) {
            format = 32;
            if (transparent) {
                format = 30;
            }
        } else {
            format = 22;
            if (transparent) {
                format = 20;
            }
        }
    } else if (entry->bitsPerPixel == 16) {
        format = 28;
    } else if (entry->bitsPerPixel == 24) {
        format = 8;
    } else if (entry->bitsPerPixel == 32) {
        format = 12;
    }
    Frontend_ConfigureOwnedImage(((void *)(output)), format, entry->width, entry->height, stride, entry->height, 1, size, pixels, 1, paletteBytes,
                  palette, entry->paletteCount);
    XStdio_CloseStream();
    g_frontendResourceState.In = 0;
}
