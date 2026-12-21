#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "MENU/GFX/IMAGE.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/WIDGETRECAT34.H"
#include "FRONTEND/LAYOUT.H"
#include "TYPES.H"
#include "FRONTEND/ARCHIVEDATA.H"
#define SCREEN_BUFFER(entry) ((void *)(uintptr_t)((entry).data))
#line 12
#include "FRONTEND/NODE_RELEASECHUNKIMAGES.H"
#include "FRONTEND/NODE_GETIMAGETEXTURE.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "RESMGR/resmgr_string_memory.H"

extern BufferPool g_frontendResourceScreenCount;
extern unsigned char g_frontendResourceFontCount[];
#define g_frontendResourceFontCount STORAGE_VIEW(g_frontendResourceFontCount, ManagerFrontendReleaseAllChunkImages)
/* Releases the buffers of the pool at g_frontendResourceScreenCount: every entry holding a buffer that is not locked
   (flag 1) unless force is set has its reference count forced to one and dropped, and when it
   reaches zero the buffer is freed through Cache_FreeMemory, along with the entry's secondary buffer
   when secondary buffers are in use (g_frontendArchiveResident), and the entry is cleared. Pool fields read as one struct at g_frontendResourceScreenCount, as in Node_UpdateImageReleaseTimers. */







extern s32 g_frontendArchiveResident;


/* Returns the screen count g_frontendResourceState.NScreens. */


/* Returns the texture count g_frontendResourceState.NTextures. */

/* Returns the font count g_frontendResourceState.NFonts. */


/* Returns the halfword at offset 0xA of entry i in the 28-byte record table g_frontendResourceState.Texture points
   to; Node_GetTextureEntryWidth and Node_GetTextureEntryHeight read offsets 0xA and 0xC. */




/* Returns the halfword at offset 0xC of entry i in the 28-byte record table g_frontendResourceState.Texture points
   to; Node_GetTextureEntryWidth and Node_GetTextureEntryHeight read offsets 0xA and 0xC. */




/* Returns entry i of the chroma key table g_frontendResourceState.ChromaKey. */

/* Releases UI resource slot i once its retain count reaches zero, closing its open entry and clearing the slot id. */








/* Returns the signed byte at offset 0x9 of entry j in the 8-byte entries that begin record i of
   the font table g_frontendResourceState.Font (1180-byte records). */


/* Returns the signed byte at offset 0xA of entry j in the 8-byte entries that begin record i of
   the font table g_frontendResourceState.Font (1180-byte records). */


/* Returns the halfword at offset 0xE of the object held at offset 0x48C of record i in the
   font table g_frontendResourceState.Font (1180-byte records); Node_GetFontLetterSpacing reads offset 0x10 of the same
   object. */


/* Runs Node_ReleaseChunkImages for each of the manager g_frontendResourceFontCount's entries unless its mode word at 0x34 is 1. */




/* The debugger showed this global holding 0x80698160, a heap address rather than a static one,
   so it is a pointer variable and not an array base. The returned words were 0x8069A52F and
   0x8069A673, which are guest addresses that are not word aligned, so the element type is a
   pointer to bytes. */

/* Calls Node_LoadLanguageStrings when the language count g_frontendResourceState.NLanguages is non-zero. */

extern void Node_LoadLanguageStrings(s32);

/* Twelve bytes of stride and a load at offset 8. The debugger showed the global holding
   0x80697F80 and the results being 0, 0x8067E570, 0x8067F870 and 0x80697E00, so the third word is
   a pointer that may be absent. The largest index seen was 0x1D, which is inside the bound of 36
   that Node_IsValidScreenIndex_NodeConfigurescrolledtablecell checks against g_frontendResourceScreenCount, so this is an accessor over the same table. */

/* Returns whether an index lies inside the table bound g_frontendResourceScreenCount, from zero up to but not
   including it. */


/* Drops one reference to buffer pool entry i and, when none remain, frees its primary and secondary buffers and clears the entry. */







/* Clears the 0x2A8-byte block g_frontendResourceState through XPlus_FillBytes, sets g_frontendWidgetStateChanged and clears
   g_frontendArchiveResident. */

extern s32 g_frontendWidgetStateChanged;


/* Sets the buffer pool flag, then runs Node_AcquireArchiveEntry on every buffer pool entry, Node_GetImageTexture_NodeConfigurescrolledtablecell in mode 2 on every resource slot and Node_GetBankTileTexture on every chunk. */





extern void Node_AcquireArchiveEntry(s32 index);

extern void * Node_GetBankTileTexture(unsigned char which, s32 index, s32 pass);

/* A stride of 1180 bytes. The debugger showed the global holding 0x80696F50 and the two observed
   indices, 0 and 1, returning 0x80696F50 and 0x806973EC, which differ by exactly 1180. */




extern void Node_ReleaseRetainedImageSlot(s32 i);

/* Loads or unloads the images of a widget subtree: visits the later siblings when asked and the
   children, then for an image widget (type 3) loads its image through Node_GetImageTexture_NodeConfigurescrolledtablecell or unloads it
   through Node_ReleaseRetainedImageSlot, and for a button (type 8) visits its normal, pressed and highlighted
   variants without their siblings; type 4 widgets and other types have nothing to do. */





typedef struct List List;

/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at s_typeText, an actor kind at g_typedWidgetEventActorKinds and a handler at g_typedWidgetEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from ENG_DispatchNumericWidgetEvent. */



extern s32 s_typeText;

extern s32 g_typedWidgetEventActorKinds;

extern WidgetEventHandler g_typedWidgetEventHandlers;

void Node_ReleaseUnprotectedBuffers(s32 force) {
    s32 i;

    for (i = 0; i < g_frontendResourceState.NScreens; i++) {
        if (((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i].data != 0 && (!(((u16 *)(g_frontendResourceState.ScreenFlags))[i] & 1) || force != 0)) {
#line 161
            ((s16 *)(g_frontendResourceState.RefCount))[i] = 1;
#line 162
            ((s16 *)(g_frontendResourceState.RefCount))[i]--;
#line 163
            if (((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i].data != 0 && ((s16 *)(g_frontendResourceState.RefCount))[i] == 0) {
#line 164
                Cache_FreeMemory(SCREEN_BUFFER(((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i]));
#line 165
                ((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i].data = 0;
#line 170
            }
        }
    }
}

/** Perform no work. */
void Node_SkipResourceOperation(void) {
}

s16 Node_GetResourceScreenCount(void) {
    return g_frontendResourceState.NScreens;
}

s16 Node_GetResourceTextureCount(void) {
    return g_frontendResourceState.NTextures;
}

s16 Node_GetResourceFontCount(void) {
    return g_frontendResourceState.NFonts;
}

/* Returns the word held in g_frontendResourceFirstScreen. */


s32 Node_GetFirstResourceScreen(void) {
    return g_frontendResourceState.Header.FirstScreen;
}

s16 Node_GetTextureEntryWidth(s32 index) {
    extern int pack_ui_texture_size(u32 texture, s16 *width, s16 *height);
    s16 width = 0, height = 0;
    if (index < 0 || !pack_ui_texture_size((u32)index, &width, &height)) return 0;
    return width;
#line 200
}

s16 Node_GetTextureEntryHeight(s32 index) {
    extern int pack_ui_texture_size(u32 texture, s16 *width, s16 *height);
    s16 width = 0, height = 0;
    if (index < 0 || !pack_ui_texture_size((u32)index, &width, &height)) return 0;
    return height;
#line 204
}

s32 Node_GetTextureChromaKey(s32 index) {
    return ((u32 *)(g_frontendResourceState.ChromaKey))[index];
#line 208
}

/** Report success. */
int Node_ReturnOne(void) {
    return 1;
}

void Node_ReleaseRetainedImageSlot(s32 i) {
    struct FrontendTextureTimerEntry *resource;

    resource = &((struct FrontendTextureTimerEntry *)g_frontendResourceState.TexTimer)[i];
#line 219
    if (resource->id != -1) {
        if (resource->retained > 0) {
            resource->retained--;
        } else {
            if (((ArchiveTextureEntry *)(g_frontendResourceState.Texture))[i].flags & 1) {
                Image_ReleaseImage(&((struct OwnedImage *)g_frontendResourceState.VramPool)[i]);
#line 225
                ((ArchiveTextureEntry *)(g_frontendResourceState.Texture))[i].flags &= ~1;
            }
            ((struct FrontendTextureTimerEntry *)(g_frontendResourceState.TexTimer))[i].id = 0;
        }
    }
}

signed char Node_GetFontCharacterHeight(int entry, int index) {
    extern int pack_ui_glyph_metrics(u32 font, u32 glyph, int *height, int *physicalWidth);
    int height = 0, physicalWidth = 0;
    if (index < 0 || !pack_ui_glyph_metrics((u32)index, (unsigned char)entry, &height, &physicalWidth)) return 0;
    return (signed char)height;
#line 234
}

signed char Node_GetFontCharacterPhysicalWidth(int entry, int index) {
    extern int pack_ui_glyph_metrics(u32 font, u32 glyph, int *height, int *physicalWidth);
    int height = 0, physicalWidth = 0;
    if (index < 0 || !pack_ui_glyph_metrics((u32)index, (unsigned char)entry, &height, &physicalWidth)) return 0;
    return (signed char)physicalWidth;
#line 238
}

extern int mwui_enhanced_menus(void);
short Node_GetFontBitmapCount(int index) {
    /* Disabled text uses count minus one as its style index. */
    short count = ((ArchiveFontRecord *)(((_sm_font *)(g_frontendResourceState.Font))[index].TableEntry))->bitmapCount;
    return count > 0 && !mwui_enhanced_menus() ? count - 1 : count;
}

short Node_GetFontLetterSpacing(int index) {
    return ((ArchiveFontRecord *)(((_sm_font *)(g_frontendResourceState.Font))[index].TableEntry))->letterSpacing;
#line 255
}

short Node_GetFontMetricAtA(int index) {
    return ((ArchiveFontRecord *)(((_sm_font *)(g_frontendResourceState.Font))[index].TableEntry))->verticalOffset;
#line 259
}

short Node_GetFontMetricAtC(int index) {
    return ((ArchiveFontRecord *)(((_sm_font *)(g_frontendResourceState.Font))[index].TableEntry))->lineHeight;
#line 263
}

/** Report success. */
int Node_ReturnConstantOne(void) {
    return 1;
}

/** Report success. */
int Node_ReturnUnitValue(void) {
    return 1;
}

void Node_ReleaseAllChunkImages(void) {
    int i;

    if (g_frontendResourceFontCount.mode != 1) {
        for (i = 0; i < g_frontendResourceFontCount.count; i++) {
            Node_ReleaseChunkImages(i);
        }
    }
}

extern const char *frontend_translation(int string_id);
char *Node_GetStringByIndex(s32 index) {
    const char *translated = frontend_translation(index);
    if (translated != 0) return (char *)translated;
    return ((char *)(((void **)(g_frontendResourceState.StringTable))[index]));
#line 294
}

/* Returns the halfword held in g_frontendResourceLanguageCount. */


s16 Node_GetResourceLanguageCount(void) {
    return g_frontendResourceState.NLanguages;
}

void Node_LoadLanguageStringsIfAny(s32 languageIndex) {
    if (g_frontendResourceState.NLanguages != 0) {
        Node_LoadLanguageStrings(languageIndex);
    }
}

#include "PORT/UI_OPTIONS.H"
void *Node_GetScreenData(s32 index) {
    if (UI_Options_IsPage(index)) return UI_Options_PageData(index);
    ArchiveMapEntry *entry = &((ArchiveMapEntry *)(g_frontendResourceState.Screen))[index];
    return entry->data;
#line 317
}

s32 Node_IsValidScreenIndex(s32 index) {
    if (UI_Options_IsPage(index)) return 1;
    if (index >= 0 && index < g_frontendResourceState.NScreens) {
        return 1;
    }
    return 0;
}

void Node_ReleaseReferencedBuffer(s32 i) {
    if (UI_Options_IsPage(i)) { /* a page built in source: no archive entry to index */
        UI_Options_ReleasePage(i);
        return;
    }
    ((s16 *)(g_frontendResourceState.RefCount))[i]--;
    if (i == 25 &&
        ((s16 *)(g_frontendResourceState.RefCount))[i] == 0
    ) {
        UI_Options_ReleaseRumbleNotice();
    }
#line 337
    if (((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i].data != 0 && ((s16 *)(g_frontendResourceState.RefCount))[i] == 0) {
#line 338
        Cache_FreeMemory(SCREEN_BUFFER(((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i]));
#line 339
        ((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i].data = 0;
#line 344
    }
}

void Node_InitializeResourceState(void) {
    XPlus_FillBytes(&g_frontendResourceState, 0, sizeof(g_frontendResourceState));
    g_frontendWidgetStateChanged = 1;
    g_frontendArchiveResident = 0;
}

void Node_ClearResourceInitializationFlag(void) {
    g_frontendWidgetStateChanged = 0;
}

void Node_SetSecondaryBufferMode(s32 value) {
    g_frontendArchiveResident = value;
}

void Node_AcquireAllResourceTextures(void) {
    s32 i;

    g_frontendResourceScreenCount.dirty = 1;
    for (i = 0; i < g_frontendResourceState.NScreens; i++) {
        Node_AcquireArchiveEntry(i);
    }
    for (i = 0; i < g_frontendResourceState.NTextures; i++) {
        Node_GetImageTexture(i, 2);
    }
    for (i = 0; i < g_frontendResourceFontCount.count; i++) {
        Node_GetBankTileTexture(0, i, 0);
    }
}

GlyphBuffer *Node_GetGlyphBuffer(s32 index) {
    return (GlyphBuffer *)&((_sm_font *)(g_frontendResourceState.Font))[index];
#line 378
}

void Node_ReleaseUnretainedTextureEntries(void) {
    s32 i;
    s32 invalid;
    s32 offset;
    struct FrontendTextureTimerEntry *resource;

    i = 0;
    if (g_frontendResourceState.NTextures > 0) {
        invalid = -1;
        offset = 0;
        do {
            if (((ArchiveTextureEntry *)g_frontendResourceState.Texture)[i].flags & 1) {
#line 392
                resource = ((struct FrontendTextureTimerEntry *)(g_frontendResourceState.TexTimer)) + i;
                if (resource->id != invalid && resource->retained == 0) {
                    Node_ReleaseRetainedImageSlot(i);
                }
            }
            offset += 28;
        } while (++i < g_frontendResourceState.NTextures);
    }
}

void Node_UpdateWidgetTextureRetention(WidgetTextureRetentionView *widget, s32 load, s32 siblings) {
    if (widget == 0) {
        return;
    }
    if (((uintptr_t)(widget->next))!= 0 && siblings != 0) {
#line 407
        Node_UpdateWidgetTextureRetention(((WidgetTextureRetentionView *)(widget->next)), load, siblings);
#line 408
    }
    if (((uintptr_t)(widget->child))!= 0) {
#line 410
        Node_UpdateWidgetTextureRetention(((WidgetTextureRetentionView *)(widget->child)), load, siblings);
#line 411
    }
    switch (widget->type) {
        case 4:
            break;
        case 3:
            if (load != 0) {
                Node_GetImageTexture(((s32)((uintptr_t)(widget->normal))), 3);
            } else {
                Node_ReleaseRetainedImageSlot(((s32)((uintptr_t)(widget->normal))));
#line 420
            }
            break;
        case 8:
            if (((uintptr_t)(widget->normal))!= 0) {
#line 424
                Node_UpdateWidgetTextureRetention(((WidgetTextureRetentionView *)(widget->normal)), load, 0);
#line 425
            }
            if (((uintptr_t)(widget->pressed))!= 0) {
#line 427
                Node_UpdateWidgetTextureRetention(((WidgetTextureRetentionView *)(widget->pressed)), load, 0);
#line 428
            }
            if (((uintptr_t)(widget->highlighted))!= 0) {
#line 430
                Node_UpdateWidgetTextureRetention(((WidgetTextureRetentionView *)(widget->highlighted)), load, 0);
#line 431
            }
            break;
    }
}

/* Clamps a list's two cursor coordinates into their [min, max] ranges and scrolls each view offset so the cursor stays inside the visible window. */



void Node_ClampListCursorAndScroll(List *list) {
    if (list->maxY < list->cursorY) {
        list->cursorY = list->maxY;
    }
    if (list->maxX < list->cursorX) {
        list->cursorX = list->maxX;
    }
    if (list->cursorY < list->minY) {
        list->cursorY = list->minY;
    }
    if (list->cursorX < list->minX) {
        list->cursorX = list->minX;
    }
    if (list->cursorY - list->scrollY >= list->visibleY - list->minY) {
        list->scrollY = list->cursorY - (list->visibleY - list->minY) + 1;
    }
    if (list->cursorX - list->scrollX >= list->visibleX - list->minX) {
        list->scrollX = list->cursorX - (list->visibleX - list->minX) + 1;
    }
    if (list->cursorY < list->scrollY) {
        list->scrollY = list->cursorY;
    }
    if (list->cursorX < list->scrollX) {
        list->scrollX = list->cursorX;
    }
}

/* Lays out cell (row, col) of a scrolling table: copies the table's cell template, picks the header
   colours for header rows and columns and the body colours otherwise (mapping body positions past
   the headers onto the scrolled contents), offsets the cell by the widths and heights of the
   columns and rows before it (repeating the last header size beyond the headers), sets its size
   from its own column and row, points it at the content entry and gives the selected entry its
   highlight colours. */







void Node_ConfigureScrolledTableCell(sm_dllistbox *table, sm_dltext *cell, u32 row, u32 col) {
    s32 lastCol;
    s32 lastRow;
    u32 entryCol;
    u32 entryRow;
    s32 x;
    s32 y;
    s32 n;
    s32 i;

    cell->Hdr = table->layout;
    cell->Font = table->fg;
    cell->FontClut = table->bg;
    if (col < table->headerCols) {
        entryCol = col;
        cell->Font = table->headerFg;
        cell->FontClut = table->headerBg;
        lastCol = -1;
        if (col != 0) {
            lastCol = col - 1;
        }
    } else {
        lastCol = -1;
        entryCol = col - table->headerCols + table->colScroll;
        if (table->headerCols != 0) {
            lastCol = col;
        }
    }
    if (row < table->headerRows) {
        entryRow = row;
        cell->Font = table->headerFg;
        cell->FontClut = table->headerBg;
        lastRow = -1;
        if (row != 0) {
            lastRow = row - 1;
        }
    } else {
        lastRow = -1;
        entryRow = row - table->headerRows + table->rowScroll;
        if (table->headerRows != 0) {
            lastRow = row;
        }
    }
    x = 0;
    y = 0;
    n = lastCol;
    if (table->headerCols < lastCol) {
        n = table->headerCols;
    }
    if (lastCol != -1) {
        for (i = 0; i < n; i++) {
            x += ((s32 *)(table->widths))[i];
#line 532
        }
    }
    n = lastRow;
    if (table->headerRows < lastRow) {
        n = table->headerRows;
    }
    if (lastRow != -1) {
        for (i = 0; i < n; i++) {
            y += ((s32 *)(table->heights))[i];
#line 541
        }
    }
    if (table->headerCols < lastCol) {
        x += (lastCol - table->headerCols) * ((s32 *)(table->widths))[table->headerCols - 1];
#line 545
    }
    if (table->headerRows < lastRow) {
        y += (lastRow - table->headerRows) * ((s32 *)(table->heights))[table->headerRows - 1];
#line 548
    }
    if (col < table->headerCols) {
        cell->Hdr.width = ((s32 *)(table->widths))[col];
#line 551
    } else {
        cell->Hdr.width = ((s32 *)(table->widths))[table->headerCols - 1];
#line 553
    }
    if (row < table->headerRows) {
        cell->Hdr.height = ((s32 *)(table->heights))[row];
#line 556
    } else {
        cell->Hdr.height = ((s32 *)(table->heights))[table->headerRows - 1];
#line 558
    }
    cell->pString = ((s32 *)(table->contents))[(entryRow * table->columns + entryCol) * 2];
#line 560
    if (entryRow == table->selectedRow && entryCol == table->selectedCol) {
        cell->FontHighlighted = table->selectedFg;
        cell->FontHighlightedClut = table->selectedBg;
    } else {
        cell->FontHighlighted = cell->Font;
        cell->FontHighlightedClut = cell->FontClut;
    }
    cell->Hdr.x += x;
    cell->Hdr.y += y;
}

s32 Node_DispatchTypedWidgetEvent(void *widget, s32 eventId, s32 eventData0, s32 eventData1, s32 eventData2) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_typedWidgetEventTable;

    if (((uintptr_t)(row->handler))!= 0) {
#line 576
        do {
            if (row->event == eventId) {
                actor_kind = ((struct MenuActorInputView *) ((char *) widget))->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return ((ResidentEventHandler)(row->handler))(widget, eventId, eventData0, eventData1, eventData2);
#line 581
                }
            }
            row++;
        } while (((uintptr_t)(row->handler))!= 0);
#line 585
    }
    return 0;
}
