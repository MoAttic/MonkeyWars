#include "PORT/STORAGE_VIEW.H"



#include "MENU/GFX/IMAGE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MATH/N64_ENG.H"
#include "RESMGR/resmgr_stream_callbacks.H"
#include "include_asm.h"
#include "COMMON/SLOTRECATCV1.H"
#include "TYPES.H"
#include "FRONTEND/NODE_RELEASECHUNKIMAGES.H"
#include "FRONTEND/ARCHIVEDATA.H"
#include "RESMGR/resmgr_stream_io.H"
#include "SCENE/CACHE_FREEMEMORY.H"

/* Unloads entry index of the pool at g_frontendResourceFontCount: releases the data of every loaded slot (flag 1) in
   each of the entry's slot ns (the n count comes from the entry's definition) through
   Image_ReleaseImage and clears the flag, frees the entry's buffer through Cache_FreeMemory and clears the
   buffer table when one is held, and marks the entry inactive. */









extern unsigned char g_frontendResourceFontCount[];
#define g_frontendResourceFontCount STORAGE_VIEW(g_frontendResourceFontCount, PoolFrontendReleaseChunkImages)


void Node_ReleaseChunkImages(s32 index) {
    s32 n;
    s32 i;
    ArchiveChunkImageSlot *slot;

#if __SIZEOF_POINTER__ > 4
    for (n = 0; n < GUEST_GET(GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveChunkImageEntry *)[index].def, FontGlyphCountView *)->glyphCount; n++) {
#else
#line 34
    for (n = 0; n < g_frontendResourceFontCount.entries[index].def->glyphCount; n++) {
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
        slot = GUEST_GET(GUEST_GET(GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveChunkImageEntry *)[index].ns, N64cGuestPtr *)[n], struct ArchiveChunkImageSlot *);
#else
#line 35
        slot = g_frontendResourceFontCount.entries[index].ns[n];
#endif
#line 36
        for (i = 0; i < 96; i++) {
            if (slot[i].flags & 1) {
                Image_ReleaseImage((struct OwnedImage *)slot[i].data);
                slot[i].flags &= ~1;
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveChunkImageEntry *)[index].buffers[0])!= 0) {
#else
#line 43
    if (g_frontendResourceFontCount.entries[index].buffers[0] != 0) {
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
        Cache_FreeMemory(GUEST_GET(GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveChunkImageEntry *)[index].buffers[0], void *));
#else
#line 44
        Cache_FreeMemory(g_frontendResourceFontCount.entries[index].buffers[0]);
#endif
#line 45
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveChunkImageEntry *)[index].buffers[0], 0);
#else
#line 45
        g_frontendResourceFontCount.entries[index].buffers[0] = 0;
#endif
#line 46
        for (n = 0; n < 96; n++) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveChunkImageEntry *)[index].buffers[n], 0);
#else
#line 47
            g_frontendResourceFontCount.entries[index].buffers[n] = 0;
#endif
#line 48
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveChunkImageEntry *)[index].active = 0;
#else
#line 50
    g_frontendResourceFontCount.entries[index].active = 0;
#endif
#line 51
}

extern void *Cache_AllocateMemory(s32 size);
extern void *XPlus_CopyBytes(void *destination, const void *source, s32 bytes);

#if __SIZEOF_POINTER__ <= 4
#define ENTRY_BYTES(index)
#line 55
extern void Node_RelocateWidgetTree(void *, int, s32);
#endif
#line 56
extern void XStdio_CloseStream(void);

/* Loads entry index of the menu archive into memory and counts the use: in cache mode 1 an entry
   already loaded is restored from its saved copy and rebased; otherwise an entry not yet loaded is
   read from the archive file into a new buffer (and copied into a second buffer when copies are
   kept) and rebased. */
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
/* Enhanced edition: the read and rebase of the load below, into a buffer of the caller's own. The archive's tables
   (use count, data pointer, saved copy) are not touched, so the entry itself loads and frees as without this. */
void *Node_ReadArchiveEntryCopy(s32 index) {
    void *data;
#if __SIZEOF_POINTER__ > 4
    /* The page is built from the native descriptor tree: a fresh private copy, no archive read. */
    s32 bytes = GUEST_GET(g_frontendResourceState.Screen, ArchiveMapEntry *)[index].size;
    data = Cache_AllocateMemory(bytes);
    if (!data) return 0;
    Node_BuildArchiveScreen(index, data, bytes);
    return data;
#else
    s32 in;

#line 70
    data = Cache_AllocateMemory(g_frontendResourceState.Screen[index].size);
#line 71
    in = XStdio_OpenStream(g_frontendResourceState.Name, &s_frontendResourceOpenMode);
#line 72
    XStdio_SeekStream(in, g_frontendResourceState.Header.ScreenData + g_frontendResourceState.Screen[index].offset, 0);
#line 73
    XStdio_ReadStream(data, g_frontendResourceState.Screen[index].size, 1, in);
#line 74
    XStdio_CloseStream();
#line 75
    Node_RelocateWidgetTree(data, data, g_frontendResourceState.Screen[index].offset - g_frontendResourceState.Screen[0].offset ENTRY_BYTES(index));
#line 76
    return data;
#endif
}

#else
#line 78
#endif
void Node_AcquireArchiveEntry(s32 index) {
    void *data;
#ifdef RAGE_NATIVE_SETTINGS
    if (NativeOptions_IsPage(index)) { /* a page built in source: no archive entry to index */
        NativeOptions_AcquirePage(index);
        return;
    }
#endif
#if __SIZEOF_POINTER__ > 4
    {
        ArchiveMapEntry *screens = GUEST_GET(g_frontendResourceState.Screen, ArchiveMapEntry *);
        s16 *refCount = GUEST_GET(g_frontendResourceState.RefCount, s16 *);
        ArchiveMapEntry *entry = &screens[index];
        u32 address;
        if (entry->size < UI_WIDGET_HEADER_BYTES) return;
        if (entry->data) {
            data = n64c_guest_to_host(entry->data, entry->size);
            if (!data) return;
            if (g_frontendResourceState.NeverFreeResources == 1) {
                /* a fresh page from the pristine descriptor tree */
                Node_BuildArchiveScreen(index, data, entry->size);
#if RAGE_NATIVE_SETTINGS
                NativeOptions_ApplyArchiveBackCaptions(data, index);
#endif
            }
            refCount[index]++;
            return;
        }
        N64Eng_GetTimeSeconds();
        data = Cache_AllocateMemory(entry->size);
        if (!n64c_host_to_guest(data, entry->size, &address)) {
            if (data) Cache_FreeMemory(data);
            return;
        }
        entry->data = address;
        refCount[index]++;
        Node_BuildArchiveScreen(index, data, entry->size);
#if RAGE_NATIVE_SETTINGS
        NativeOptions_ApplyArchiveBackCaptions(data, index);
#endif
    }
#else
#line 87
    g_frontendResourceState.RefCount[index]++;
    if (g_frontendResourceState.NeverFreeResources == 1) {
        if (g_frontendResourceState.Screen[index].data == 0) goto load;
        XPlus_CopyBytes(g_frontendResourceState.Screen[index].data, g_frontendResourceState.ScreenOriginal[index].data, g_frontendResourceState.Screen[index].size);
        data = g_frontendResourceState.Screen[index].data;
        Node_RelocateWidgetTree(data, GUEST_WORD(int, data), g_frontendResourceState.Screen[index].offset - g_frontendResourceState.Screen[0].offset ENTRY_BYTES(index));
#if RAGE_NATIVE_SETTINGS
        NativeOptions_ApplyArchiveBackCaptions(data, index);
#else
#line 92
#endif
    }
    if (g_frontendResourceState.Screen[index].data != 0) return;
load:
    N64Eng_GetTimeSeconds();
    g_frontendResourceState.Screen[index].data = Cache_AllocateMemory(g_frontendResourceState.Screen[index].size);
    g_frontendResourceState.In = XStdio_OpenStream(g_frontendResourceState.Name, &s_frontendResourceOpenMode);
    XStdio_SeekStream(g_frontendResourceState.In, g_frontendResourceState.Header.ScreenData + g_frontendResourceState.Screen[index].offset, 0);
    XStdio_ReadStream(g_frontendResourceState.Screen[index].data, g_frontendResourceState.Screen[index].size, 1, g_frontendResourceState.In);
    if (g_frontendArchiveResident != 0) {
        g_frontendResourceState.ScreenOriginal[index].data = Cache_AllocateMemory(g_frontendResourceState.Screen[index].size);
        XPlus_CopyBytes(g_frontendResourceState.ScreenOriginal[index].data, g_frontendResourceState.Screen[index].data, g_frontendResourceState.Screen[index].size);
    }
    XStdio_CloseStream();
    g_frontendResourceState.In = 0;
    data = g_frontendResourceState.Screen[index].data;
    Node_RelocateWidgetTree(data, GUEST_WORD(int, data), g_frontendResourceState.Screen[index].offset - g_frontendResourceState.Screen[0].offset ENTRY_BYTES(index));
#if RAGE_NATIVE_SETTINGS
    NativeOptions_ApplyArchiveBackCaptions(data, index);
#else
#line 108
#endif
#endif
#line 109
    N64Eng_GetTimeSeconds();
}
