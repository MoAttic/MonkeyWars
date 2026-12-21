#include "PORT/STORAGE_VIEW.H"



#include "MENU/GFX/IMAGE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "MATH/CORE_ENG.H"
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
    _sm_font *font = &((_sm_font *)g_frontendResourceState.Font)[index];
    for (int n = 0; n < ((ArchiveFontRecord *)font->TableEntry)->bitmapCount; ++n) {
        t_char *slots = ((t_char **)font->Char)[n];
        for (int i = 0; i < 96; ++i) {
            if (slots[i].SMFlags & 1) {
                Image_ReleaseImage(&slots[i].Vram);
                slots[i].SMFlags &= ~1;
            }
        }
    }
    if (font->CharBits[0]) Cache_FreeMemory(font->CharBits[0]);
    __builtin_memset(font->CharBits, 0, sizeof font->CharBits);
    font->Active = 0;
}
extern void *Cache_AllocateMemory(s32 size);
extern void *XPlus_CopyBytes(void *destination, const void *source, s32 bytes);

#line 56
extern void XStdio_CloseStream(void);

/* Loads entry index of the menu archive into memory and counts the use: in cache mode 1 an entry
   already loaded is restored from its saved copy and rebased; otherwise an entry not yet loaded is
   read from the archive file into a new buffer (and copied into a second buffer when copies are
   kept) and rebased. */
#include "PORT/UI_OPTIONS.H"
void Node_AcquireArchiveEntry(s32 index) {
    void *data;
    if (UI_Options_IsPage(index)) { /* a page built in source: no archive entry to index */
        UI_Options_AcquirePage(index);
        return;
    }
    {
        ArchiveMapEntry *screens = ((ArchiveMapEntry *)(g_frontendResourceState.Screen));
        s16 *refCount = ((s16 *)(g_frontendResourceState.RefCount));
        ArchiveMapEntry *entry = &screens[index];
        if (entry->size < UI_WIDGET_HEADER_BYTES) return;
        if (entry->data) {
            data = entry->data;
            if (!data) return;
            if (g_frontendResourceState.NeverFreeResources == 1) {
                /* a fresh page from the pristine descriptor tree */
                Node_BuildArchiveScreen(index, data, entry->size);
                UI_Options_ApplyArchiveBackCaptions(data, index);
            }
            refCount[index]++;
            return;
        }
        Frontend_GetTimeSeconds();
        data = Cache_AllocateMemory(entry->size);
        if (!data) __builtin_trap();
        entry->data = data;
        refCount[index]++;
        Node_BuildArchiveScreen(index, data, entry->size);
        UI_Options_ApplyArchiveBackCaptions(data, index);
    }
#line 109
    Frontend_GetTimeSeconds();
}
