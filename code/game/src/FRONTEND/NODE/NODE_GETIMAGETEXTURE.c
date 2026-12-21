#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
#include "MENU/GFX/IMAGE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MATH/N64_ENG.H"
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
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_frontendResourceTextureTimers;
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
#else
#line 15
extern struct FrontendTextureTimerEntry *g_frontendResourceTextureTimers;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_frontendResourceTextures;
#else
#line 16
extern ArchiveTextureEntry *g_frontendResourceTextures;
#endif
extern struct t_resource g_frontendResourceState;
#define g_frontendResourceState STORAGE_VIEW(g_frontendResourceState, FileState)
extern void XStdio_CloseStream(void);
extern void *Cache_AllocateMemory(s32 size);
extern void Frontend_ConfigureOwnedImage(void *id, unsigned char format, s16 width, s16 height, short stride, short rows, s32 a6, s32 size, int pixels, s32 a9, s32 paletteBytes, int palette, short colors);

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

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_frontendResourceFonts;
#else
#line 49
extern struct ArchiveChunkImageListsView *g_frontendResourceFonts;
#endif


extern void Node_ReleaseRetainedImageSlot(s32 i);

extern void Node_ReleaseActiveChunkImages(void);

extern void Node_ReleaseUnprotectedBuffers(s32), Node_UpdateImageReleaseTimers(s32), Node_ReleaseAllChunkImages(void);


/* Expires cached UI resources against the current tick from N64Eng_GetFrameCounter unless the cache is
   locked: releases through Node_ReleaseRetainedImageSlot the first flagged entry whose unretained resource has an
   id below the tick and stops; otherwise, for each live chunk, clears every flagged slot whose time
   has passed (freeing its data through Image_ReleaseImage) and stops as soon as a chunk still holds live
   slots after one expires, freeing through Node_ReleaseChunkImages and clearing each chunk left empty. */

















/* Returns a texture's resource id, first loading its pixel and 16-bit palette data, detecting a transparent palette entry and creating the texture resource when it is not yet loaded, and in both cases updates the texture's usage record for the requested mode (1 stamps the next expiry time, 2 pins it, 3 counts a reference); the opened file handle is stored through the header symbol as in the paletted texture loader, and the resource id is held in two locals (the second passed to Smp_CopyAndSwizzleImage), which reproduces the cartridge's three stack slots. */
















extern void Frontend_ClearOwnedImage(s32 id);

extern void Smp_CopyAndSwizzleImage(void *texture, void *id);

static inline void touch(s32 index, s32 mode) {
    switch (mode) {
        case 1:
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_frontendResourceTextureTimers, struct FrontendTextureTimerEntry *)[index].id != -1) {
#else
#line 105
            if (g_frontendResourceTextureTimers[index].id != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_frontendResourceTextureTimers, struct FrontendTextureTimerEntry *)[index].id = N64Eng_GetFrameCounter() + 10;
#else
#line 106
                g_frontendResourceTextureTimers[index].id = N64Eng_GetFrameCounter() + 10;
#endif
            }
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceTextureTimers, struct FrontendTextureTimerEntry *)[index].id = -1;
#else
#line 110
            g_frontendResourceTextureTimers[index].id = -1;
#endif
            break;
        case 3:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceTextureTimers, struct FrontendTextureTimerEntry *)[index].retained++;
#else
#line 113
            g_frontendResourceTextureTimers[index].retained++;
#endif
            break;
    }
}

/* Loads texture and palette data, detects transparency and creates the requested texture resource, storing the opened file handle through the header symbol (a codegen choice that keeps the handle address separate from the header base). */










void Node_CloseResourceArchive(void) {
    s32 i;
    s32 invalid;
    s32 i_chunks;
    s32 offset_chunks;
    s32 offset;
    struct FrontendTextureTimerEntry *resource;
    struct ArchiveChunkImageListsView *chunk;
    void **block;
    void **tables;
    void **first;
    void **second;
    FileState *state;
    i = 0;
    if (g_frontendResourceTextureCount > 0) {
        invalid = -1;
        offset = 0;
        do {
#if __SIZEOF_POINTER__ > 4
            if ((GUEST_PTR((offset + GUEST_WORD(s32, GUEST_GET(g_frontendResourceTextures, ArchiveTextureEntry *))), ArchiveTextureEntry *))->flags & 1) {
#else
#line 147
            if (((ArchiveTextureEntry *)(offset + (s32)g_frontendResourceTextures))->flags & 1) {
#endif
#line 148
#if __SIZEOF_POINTER__ > 4
                resource = GUEST_GET(g_frontendResourceTextureTimers, struct FrontendTextureTimerEntry *) + i;
#else
#line 148
                resource = g_frontendResourceTextureTimers + i;
#endif
                if (resource->id != invalid && resource->retained == 0) {
                    Node_ReleaseRetainedImageSlot(i);
                }
            }
            offset += 28;
        } while (++i < g_frontendResourceTextureCount);
    }
    Node_ReleaseActiveChunkImages();
    state = &g_frontendResourceState;
    if (state->streamHandle) XStdio_CloseStream();
    Node_ReleaseUnprotectedBuffers(1);
    Node_UpdateImageReleaseTimers(1);
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(state->entries)) Cache_FreeMemory(GUEST_GET(state->entries, void *));
#else
#line 161
    if (state->entries) Cache_FreeMemory(state->entries);
#endif
#line 162
    i_chunks = 0;
    Node_ReleaseAllChunkImages();
    offset_chunks = 0;
    if (state->chunkCount > 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            {
                N64cGuestPtr *block64 = GUEST_GET((GUEST_PTR((offset_chunks + GUEST_WORD(s32, GUEST_GET(g_frontendResourceFonts, struct ArchiveChunkImageListsView *))), struct ArchiveChunkImageListsView *))->optional, N64cGuestPtr *);
                if (block64) {
                    Cache_FreeMemory(GUEST_GET(*block64, void *));
                    Cache_FreeMemory(block64);
                }
                i_chunks++;
                block64 = GUEST_GET((GUEST_PTR((offset_chunks + GUEST_WORD(s32, GUEST_GET(g_frontendResourceFonts, struct ArchiveChunkImageListsView *))), struct ArchiveChunkImageListsView *))->primary, N64cGuestPtr *);
                Cache_FreeMemory(GUEST_GET(*block64, void *));
                block = (void **)block64;
            }
#else
#line 167
            block = ((struct ArchiveChunkImageListsView *)(offset_chunks + (s32)g_frontendResourceFonts))->optional;
            if (block) {
                Cache_FreeMemory(*block);
                Cache_FreeMemory(((struct ArchiveChunkImageListsView *)(offset_chunks + (s32)g_frontendResourceFonts))->optional);
            }
            i_chunks++;
            Cache_FreeMemory(*((struct ArchiveChunkImageListsView *)(offset_chunks + (s32)g_frontendResourceFonts))->primary);
            block = ((struct ArchiveChunkImageListsView *)(offset_chunks + (s32)g_frontendResourceFonts))->primary;
#endif
#line 175
            offset_chunks += 1180;
            Cache_FreeMemory(block);
        } while (i_chunks < g_frontendResourceFontCount);
    }
#if __SIZEOF_POINTER__ > 4
    {
        N64cGuestPtr *tables64 = g_frontendResourceImagePool;
        N64cGuestPtr *first64 = tables64 + 3;
        N64cGuestPtr *second64 = tables64 + 2;
        if (GUEST_GET_WORD(tables64[0])) Cache_FreeMemory(GUEST_GET(tables64[0], void *));
        if (GUEST_GET_WORD(tables64[3])) Cache_FreeMemory(GUEST_GET(tables64[3], void *));
        if (GUEST_GET_WORD(tables64[2])) Cache_FreeMemory(GUEST_GET(tables64[2], void *));
        if (GUEST_GET_WORD(tables64[13])) Cache_FreeMemory(GUEST_GET(tables64[13], void *));
        if (GUEST_GET_WORD(tables64[-1])) Cache_FreeMemory(GUEST_GET(tables64[-1], void *));
        if (GUEST_GET_WORD(tables64[10])) Cache_FreeMemory(GUEST_GET(tables64[10], void *));
        if (GUEST_GET_WORD(tables64[11])) Cache_FreeMemory(GUEST_GET(tables64[11], void *));
        if (GUEST_GET_WORD(tables64[-2])) Cache_FreeMemory(GUEST_GET(tables64[-2], void *));
        if (GUEST_GET_WORD(tables64[12])) Cache_FreeMemory(GUEST_GET(tables64[12], void *));
        if (GUEST_GET_WORD(tables64[7])) Cache_FreeMemory(GUEST_GET(tables64[7], void *));
        if (GUEST_GET_WORD(first64[5])) Cache_FreeMemory(GUEST_GET(first64[5], void *));
        if (GUEST_GET_WORD(second64[3])) Cache_FreeMemory(GUEST_GET(second64[3], void *));
        XPlus_FillBytes((char *)tables64 - ((ptrdiff_t)offsetof(FileState, pad26C)), 0, 680);
    }
#else
#line 179
    tables = g_frontendResourceImagePool;
    if (tables[0]) Cache_FreeMemory(tables[0]);
    first = tables + 3;
    if (tables[3]) Cache_FreeMemory(tables[3]);
    second = tables + 2;
    if (tables[2]) Cache_FreeMemory(tables[2]);
    if (tables[13]) Cache_FreeMemory(tables[13]);
    if (tables[-1]) Cache_FreeMemory(tables[-1]);
    if (tables[10]) Cache_FreeMemory(tables[10]);
    if (tables[11]) Cache_FreeMemory(tables[11]);
    if (tables[-2]) Cache_FreeMemory(tables[-2]);
    if (tables[12]) Cache_FreeMemory(tables[12]);
    if (tables[7]) Cache_FreeMemory(tables[7]);
    if (first[5]) Cache_FreeMemory(first[5]);
    if (second[3]) Cache_FreeMemory(second[3]);
    XPlus_FillBytes((char *)tables - ((ptrdiff_t)offsetof(FileState, pad26C)), 0, 680);
#endif
}

void Node_EvictExpiredImages(void) {
    s32 now;
    s32 i;
    s32 j;
    s32 k;
    struct ArchiveOwnedImageSlot *slot;
    struct ArchiveOwnedImageSlot *slots;
    struct FrontendTextureTimerEntry *resource;

    now = N64Eng_GetFrameCounter();
    if (g_frontendResourceState.locked != 0) {
        return;
    }
    for (i = 0; i < g_frontendResourceState.count; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_frontendResourceState.entries, struct ArchiveTextureDataEntryView *)[i].flags & 1) {
#else
#line 211
        if (g_frontendResourceState.entries[i].flags & 1) {
#endif
#line 212
#if __SIZEOF_POINTER__ > 4
            resource = &GUEST_GET(g_frontendResourceState.resources, struct FrontendTextureTimerEntry *)[i];
#else
#line 212
            resource = &g_frontendResourceState.resources[i];
#endif
#line 213
            if (resource->id != -1 && resource->retained == 0 && resource->id < now) {
                Node_ReleaseRetainedImageSlot(i);
                return;
            }
        }
    }
    for (i = 0; i < g_frontendResourceState.chunkCount; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_frontendResourceState.chunks, struct ChunkFrontendEvictExpiredImages *)[i].live != 0 && GUEST_GET_WORD(GUEST_GET(g_frontendResourceState.chunks, struct ChunkFrontendEvictExpiredImages *)[i].active)!= 0) {
#else
#line 220
        if (g_frontendResourceState.chunks[i].live != 0 && g_frontendResourceState.chunks[i].active != 0) {
#endif
#line 221
#if __SIZEOF_POINTER__ > 4
            for (j = 0; j < GUEST_GET(GUEST_GET(g_frontendResourceState.chunks, struct ChunkFrontendEvictExpiredImages *)[i].header, struct FontGlyphCountView *)->glyphCount; j++) {
#else
#line 221
            for (j = 0; j < g_frontendResourceState.chunks[i].header->glyphCount; j++) {
#endif
#line 222
#if __SIZEOF_POINTER__ > 4
                slots = GUEST_GET(GUEST_GET(GUEST_GET(g_frontendResourceState.chunks, struct ChunkFrontendEvictExpiredImages *)[i].slots, N64cGuestPtr *)[j], struct ArchiveOwnedImageSlot *);
#else
#line 222
                slots = g_frontendResourceState.chunks[i].slots[j];
#endif
#line 223
                for (k = 0; k < 96; k++) {
                    slot = &slots[k];
                    if ((slot->flags & 1) && slot->owner < now) {
                        Image_ReleaseImage((struct OwnedImage *)slot->data);
                        slot->owner = 0;
                        slot->flags &= ~1;
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_frontendResourceState.chunks, struct ChunkFrontendEvictExpiredImages *)[i].live--;
#else
#line 229
                        g_frontendResourceState.chunks[i].live--;
#endif
#line 230
#if __SIZEOF_POINTER__ > 4
                        if (GUEST_GET(g_frontendResourceState.chunks, struct ChunkFrontendEvictExpiredImages *)[i].live != 0) {
#else
#line 230
                        if (g_frontendResourceState.chunks[i].live != 0) {
#endif
#line 231
                            return;
                        }
                    }
                }
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_frontendResourceState.chunks, struct ChunkFrontendEvictExpiredImages *)[i].live == 0) {
#else
#line 236
            if (g_frontendResourceState.chunks[i].live == 0) {
#endif
#line 237
                Node_ReleaseChunkImages(i);
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(GUEST_GET(g_frontendResourceState.chunks, struct ChunkFrontendEvictExpiredImages *)[i].active, 0);
#else
#line 238
                g_frontendResourceState.chunks[i].active = 0;
#endif
#line 239
            }
        }
    }
}

s32 Node_GetImageTexture(s32 index, s32 mode) {
    s32 id;
    s32 texture;
    u16 *palette;
    void *pixels;
    s32 paletteBytes;
    s32 stride;
    s32 transparent;
    s32 size;
    s32 i;
    s32 format;
    ArchiveTextureEntry *entry;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_frontendResourceTextures, ArchiveTextureEntry *)[index].flags & 1) {
#else
#line 257
    if (g_frontendResourceTextures[index].flags & 1) {
#endif
        touch(index, mode);
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(g_frontendResourceTextures, ArchiveTextureEntry *)[index].imageHandle;
#else
#line 259
        return g_frontendResourceTextures[index].imageHandle;
#endif
    }
    palette = 0;
    paletteBytes = 0;
#if __SIZEOF_POINTER__ > 4
    id = GUEST_GET(g_frontendResourceTextures, ArchiveTextureEntry *)[index].imageHandle;
#else
#line 263
    id = g_frontendResourceTextures[index].imageHandle;
#endif
    stride = 0;
    N64Eng_GetTimeSeconds();
    ((FileState *)((char *)&g_frontendResourceFilename - 4))->streamHandle = XStdio_OpenStream(&g_frontendResourceFilename, &s_frontendResourceOpenMode);
#if __SIZEOF_POINTER__ > 4
    entry = Node_NativeTextureRecord(index);
#else
#line 267
    entry = &g_frontendResourceFilename.textureEntries[index];
#endif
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
    XStdio_SeekStream(g_frontendResourceState.streamHandle, g_frontendResourceState.textureDataOffset + entry->pixelOffset, 0);
    XStdio_ReadStream(pixels, size, 1, g_frontendResourceState.streamHandle);
    if (entry->paletteCount > 0) {
        paletteBytes = entry->paletteCount * 2;
        palette = Cache_AllocateMemory(paletteBytes);
        XStdio_SeekStream(g_frontendResourceState.streamHandle, g_frontendResourceState.textureDataOffset + entry->paletteOffset, 0);
        XStdio_ReadStream(palette, paletteBytes, 1, g_frontendResourceState.streamHandle);
        for (i = 0; i < entry->paletteCount; i++) {
            if (!(Node_ReadPaletteHalfword(palette, i) & 1)) {
                transparent = 1;
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_frontendResourceChromaKeys, s32 *)[index] = Node_ReadPaletteHalfword(palette, i);
#else
#line 290
                g_frontendResourceChromaKeys[index] = Node_ReadPaletteHalfword(palette, i);
#endif
                break;
            }
        }
        if (i == entry->paletteCount) {
            transparent = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceChromaKeys, s32 *)[index] = 0xFF000000;
#else
#line 296
            g_frontendResourceChromaKeys[index] = 0xFF000000;
#endif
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
    Frontend_ConfigureOwnedImage(GUEST_PTR(id, void *), format, entry->width, entry->height, stride, entry->height, 1, size, GUEST_WORD(int, pixels), 1, paletteBytes,
                  GUEST_WORD(int, palette), entry->paletteCount);
    Smp_CopyAndSwizzleImage(GUEST_PTR(texture, void *), GUEST_PTR(id, void *));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_frontendResourceTextures, ArchiveTextureEntry *)[index].flags |= 1;
#else
#line 322
    g_frontendResourceTextures[index].flags |= 1;
#endif
    XStdio_CloseStream();
    g_frontendResourceState.streamHandle = 0;
    N64Eng_GetTimeSeconds();
    touch(index, mode);
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(g_frontendResourceTextures, ArchiveTextureEntry *)[index].imageHandle;
#else
#line 327
    return g_frontendResourceTextures[index].imageHandle;
#endif
}

void Node_LoadTextureIntoOutput(s32 index, s32 output) {
    s32 *palette;
    s32 *pixels;
    s32 paletteBytes;
    s32 stride;
    s32 transparent;
    s32 size;
    s32 i;
    s32 format;
    ArchiveTextureEntry *entry;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_frontendResourceTextures, ArchiveTextureEntry *)[index].flags & 1) {
#else
#line 341
    if (g_frontendResourceTextures[index].flags & 1) {
#endif
#if __SIZEOF_POINTER__ > 4
        Frontend_CopyOwnedImage(GUEST_PTR(output, OwnedImage *), GUEST_PTR(GUEST_GET(g_frontendResourceTextures, ArchiveTextureEntry *)[index].imageHandle, OwnedImage *));
#else
#line 342
        Frontend_CopyOwnedImage(GUEST_PTR(output, void *), GUEST_PTR(g_frontendResourceTextures[index].imageHandle, void *));
#endif
#line 343
        return;
    }
    palette = 0;
    paletteBytes = 0;
    stride = 0;
    ((FileState *)((char *)&g_frontendResourceFilename - 4))->streamHandle = XStdio_OpenStream(&g_frontendResourceFilename, &s_frontendResourceOpenMode);
#if __SIZEOF_POINTER__ > 4
    entry = Node_NativeTextureRecord(index);
#else
#line 349
    entry = &g_frontendResourceFilename.textureEntries[index];
#endif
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
    XStdio_SeekStream(g_frontendResourceState.streamHandle, g_frontendResourceState.textureDataOffset + entry->pixelOffset, 0);
    XStdio_ReadStream(pixels, size, 1, g_frontendResourceState.streamHandle);
    if (entry->paletteCount > 0) {
        paletteBytes = entry->paletteCount * 2;
        palette = Cache_AllocateMemory(paletteBytes);
        XStdio_SeekStream(g_frontendResourceState.streamHandle, g_frontendResourceState.textureDataOffset + entry->paletteOffset, 0);
        XStdio_ReadStream(palette, paletteBytes, 1, g_frontendResourceState.streamHandle);
        for (i = 0; i < entry->paletteCount; i++) {
            if (!(Node_ReadPaletteWord(palette, i) & 0xFF000000)) {
                transparent = 1;
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_frontendResourceChromaKeys, s32 *)[index] = Node_ReadPaletteWord(palette, i);
#else
#line 370
                g_frontendResourceChromaKeys[index] = Node_ReadPaletteWord(palette, i);
#endif
                break;
            }
        }
        if (i == entry->paletteCount) {
            transparent = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceChromaKeys, s32 *)[index] = 0xFF000000;
#else
#line 376
            g_frontendResourceChromaKeys[index] = 0xFF000000;
#endif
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
    Frontend_ConfigureOwnedImage(GUEST_PTR(output, void *), format, entry->width, entry->height, stride, entry->height, 1, size, GUEST_WORD(int, pixels), 1, paletteBytes,
                  GUEST_WORD(int, palette), entry->paletteCount);
    XStdio_CloseStream();
    g_frontendResourceState.streamHandle = 0;
}
