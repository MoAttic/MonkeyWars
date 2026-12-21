#include "COMMON/SHAREDPLAYER.H"
#include "PORT/STORAGE_VIEW.H"
#include "PORT/VALUE_BITS.H"
#include "COMMON/FRUSTUM.H"
#include "MENU/GFX/IMAGE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LONE/FRONTEND_VIEWPORT_WIDTH.H"
#include "RESMGR/resmgr_stream_callbacks.H"
#include "include_asm.h"
#include "COMMON/NODERECAT2A8.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "COMMON/SLOTRECATCV1.H"
#include "FRONTEND/FRONTEND_OPENRESOURCEARCHIVE.H"
#include "FRONTEND/NODE_RELEASECHUNKIMAGES.H"
#include "RESMGR/resmgr_stream_io.H"
#include "MATH/CORE_ENG.H"
#include "SCENE/CACHE_FREEMEMORY.H"
extern s32 Widget_ComputeWidgetBounds(struct CacheResourceBlockView *, struct CacheResourceBlockView *, WidgetLayout *, sm_dldc *);
#include "RESMGR/resmgr_string_memory.H"

/* Puts a new node in a tree node's place, taking over its parent and next links and becoming the parent's first child or the successor of the predecessor Node_FindWidgetPredecessor's search finds, then makes the old node the new node's only child with its next link and the halfwords at 0x14 and 0x16 cleared.
   Adapted from Node_InsertWidgetBefore with the new node taking the old node's next link and child position and the old node's links reset afterwards changed. */



extern struct Tree *Node_FindWidgetPredecessor(struct Tree *node, s32 id);

static inline struct Tree *findPredecessor(struct Tree *node, s32 id) {
    s32 childId;
    struct Tree *found = 0;

    childId = id;
    while (node != 0 && found == 0) {
        if (((uintptr_t)(node->next))!= 0 && ((struct WidgetPointHitView *)(node->next))->id == (u16)id) {
#line 35
            found = node;
        }
        if (found == 0 && ((uintptr_t)(node->child))!= 0) {
#line 38
            found = Node_FindWidgetPredecessor(((struct Tree *)(node->child)), (u16)childId);
#line 39
        }
        node = ((struct Tree *)(node->next));
#line 41
    }
    return found;
}

/* Measures the pixel width of a string of the given length in the given font by summing each character's signed width byte from the font record Node_GetGlyphBuffer returns, then adding the spacing Node_GetFontLetterSpacing reports once between each pair of characters.
   Adapted from SoundVoicePool_Initialize with the two clears and per-record call replaced by the font lookup, the width sum and the spacing term changed. */





extern GlyphBuffer *Node_GetGlyphBuffer(s32 index);

extern short Node_GetFontLetterSpacing(s32 index);

/* Draws a widget's variant image: when Widget_ComputeWidgetBounds accepts the widget at the position, picks the
   pressed (flag 0x100), highlighted (flag 0x40) or normal image of the widget, and when present
   moves the position back by the image's offset scaled by the style's scale factors and draws it
   through Widget_DrawWidget with the same flags and style. */













/* The callee takes the 40 byte sm_dldc block by value. Triple and Style passed apart land in registers on x86_64, one
 * struct of both is passed in memory like the block. */
struct WidgetDrawBlock {
    Triple at;
    Style style;
};
#include "COMMON/WIDGETRECAT1A.H"
extern void Widget_DrawWidget(void *, sm_dldc);
#line 74

/* Draws the child at 0x8 of a window with the arguments passed by value after clearing g_frontendRenderStateInitialized once Widget_ComputeWidgetBounds resolves the window's rectangle, and when flag 0x200 of the halfword at 0x12 is set it saves the four values ENG_GetClipBounds reports, narrows them by the resolved basis through Node_ClampRectToClip_FrontendOpenresourcearchive, giving up when it fails, and installs them through ENG_SetClipBounds around the draw, restoring the saved values after it. Adapted from SmpOverlay_DrawOverlayWidget_FrontendOpenresourcearchive with g_frontendRenderStateInitialized cleared before the rectangle is resolved, the resolved basis declared first, and a failed Node_ClampRectToClip_FrontendOpenresourcearchive ending the function. */







extern void ENG_GetClipBounds(u32 *, u32 *, u32 *, u32 *);

extern s32 Node_ClampRectToClip(struct CacheResourceBlockView *rect, struct CacheResourceBlockView *clip);


#include "COMMON/WIDGETRECAT1A.H"
extern void Widget_DrawVisibleSiblings(void *, DrawArgsFrontendDrawVisibleWidgetClipped);


/* Records the last column and row of a width by height area: stores width - 1 and height - 1 in
   g_frontendViewportWidth and g_frontendViewportHeight, and fills the rectangle g_frontendClipBounds with zero to width - 1 and zero
   to height - 1. */




extern struct CacheResourceBlockView g_frontendClipBounds;

/* Releases every loaded slot of the active, referenced entries of the pool at g_frontendResourceFontCount: each
   loaded slot (flag 1) has its data released through Image_ReleaseImage, its flags and owner cleared and
   the entry's reference count decremented, and an entry left without references is unloaded
   through Node_ReleaseChunkImages and marked inactive. Pool layout and indexed slot access follow Node_ReleaseChunkImages. */









extern unsigned char g_frontendResourceFontCount[];
#define g_frontendResourceFontCount STORAGE_VIEW(g_frontendResourceFontCount, PoolFrontendReleaseActiveChunkImages)


/* Relocates a loaded widget list and its children from the stored base to base: for widgets
   flagged 0x10 rebases the four resource words, then by widget type clears an out-of-range image
   index (type 3), rebases the extra pointer and marks the widget 0x800 (type 2), clears the fourth
   word (type 4) or turns the three packed resource references (index and offset) into pointers,
   acquiring resources through Node_AcquireArchiveEntry and marking them in g_frontendResourceScreenFlags as needed (type 8);
   it then rebases the name (clearing it for an empty type 2 widget), the child list, which it
   relocates recursively, and the next pointer. */



extern unsigned char g_frontendResourceTextureCount[];
#define g_frontendResourceTextureCount STORAGE_VIEW(g_frontendResourceTextureCount, s16)



extern void Node_AcquireArchiveEntry(s32 index);

#include "FRONTEND/ARCHIVEDATA.H"
#include "COMMON/MEMORY_STREAM_BUFFER.H"

/* The native UI archive (code/assets/ui_archive_host.c): the decoded descriptors the menu pages are built from. */
extern int pack_ui_open(u32 rom, u32 bytes);
extern void pack_ui_close(void);
extern int pack_ui_language(u32 language, const char **text, s32 *textLen, s32 *count);
extern int pack_ui_font_glyphs(u32 font, u8 *glyphs);
extern const u8 *pack_ui_font_clut(u32 font, s32 *stride, s32 *count);
extern int pack_ui_screen_extent(u32 screen, s32 *offset, s32 *size);
#include "../../../../assets/ui_archive.h"
#include "COMMON/INTEGERSTATE530.H"

_Static_assert(offsetof(Element, words) == UI_WIDGET_HEADER_BYTES, "widget payload");
_Static_assert(offsetof(Element, words) == offsetof(WidgetLayout, colors), "gradient payload");
_Static_assert(offsetof(Element, words) == offsetof(WidgetFrontendDrawImageWidget, image), "image payload");
_Static_assert(offsetof(Element, links) == offsetof(struct Widget, links), "widget links");

static Element *Node_ResolveScreenReference(u32 index, u32 offset) {
    const Pack_UiScreen *page = pack_ui_screen_descriptor(index);
    if (!page) return NULL;
    Element *data = Node_GetScreenData(index);
    if (!data) {
        Node_AcquireArchiveEntry(index);
        data = Node_GetScreenData(index);
        if (!data) return NULL;
        ((u16 *)g_frontendResourceState.ScreenFlags)[index] |= 1;
    }
    for (u32 i = 0; i < page->widgetCount; ++i)
        if (page->widgets[i].offset == offset) return &data[i];
    return NULL;
}
#line 173

void Node_WrapNodeInParent(struct Tree *node, struct Tree *added) {
    struct Tree *parent;
    NODE_WRAP_PREPARE(node, added)
    ((added->child) = (node));
#line 178
    added->parent = node->parent;
    added->next = node->next;
    parent = ((struct Tree *)(node->parent));
#line 181
    if (((struct Tree *)(parent->child))== node) {
#line 182
        ((parent->child) = (added));
#line 183
    } else {
        ((findPredecessor(parent, (u16)node->id)->next) = (added));
#line 185
    }
    ((node->next) = (void *)(0));
#line 187
    ((node->parent) = (added));
#line 188
    node->reservedHalfwordFirst = 0;
    node->reservedHalfwordSecond = 0;
}

/* Walks a node tree recursively, replacing every reference to one pointer with another in each node's link fields. */



void Node_ReplaceNodeRefs(WidgetReferenceNodeView *root, void *from, void *to) {
    Element *node = (Element *)root;
    int i;
    if (!node) return;
    Node_ReplaceNodeRefs(node->left, from, to);
    Node_ReplaceNodeRefs(node->right, from, to);
    if (node->flags & 0x10)
        for (i = 0; i < 4; ++i)
            if (node->links[i] == from) node->links[i] = to;
    if (node->kind == 2 && node->defaultFocus == from) node->defaultFocus = to;
}

/* Swaps two widgets within the widget tree: after walking up from the first widget to the root
   (type 2), it finds each widget's predecessor in its parent's child list, links the other widget
   in its place (as the predecessor's next or the parent's first child), and swaps the two widgets'
   parent and next links. */



void Node_SwapWidgetTreePositions(WidgetTreePositionView *a, WidgetTreePositionView *b) {
    WidgetTreePositionView *w;
    WidgetTreePositionView *cursorA;
    WidgetTreePositionView *cursorB;
    WidgetTreePositionView saved;

    cursorA = a;
root:
    if (cursorA->type != 2) {
        cursorA = ((WidgetTreePositionView *)(cursorA->parent));
#line 243
        goto root;
    }
    cursorA = ((WidgetTreePositionView *)(a->parent));
#line 246
    w = ((WidgetTreePositionView *)(cursorA->child));
#line 247
    cursorA = 0;
    goto testA;
nextA:
    w = ((WidgetTreePositionView *)(cursorA->next));
#line 251
testA:
    if (w != a) {
        cursorA = w;
        if (cursorA != 0) {
            goto nextA;
        }
    }
    cursorB = ((WidgetTreePositionView *)(b->parent));
#line 259
    w = ((WidgetTreePositionView *)(cursorB->child));
#line 260
    cursorB = 0;
    goto testB;
nextB:
    w = ((WidgetTreePositionView *)(cursorB->next));
#line 264
testB:
    if (w != b) {
        cursorB = w;
        if (cursorB != 0) {
            goto nextB;
        }
    }
    if (cursorA != 0) {
        ((cursorA->next) = (b));
#line 273
    } else {
        ((((struct WidgetTreePositionView *)(a->parent))->child) = (b));
#line 275
    }
    if (cursorB != 0) {
        ((cursorB->next) = (a));
#line 278
    } else {
        ((((struct WidgetTreePositionView *)(b->parent))->child) = (a));
#line 280
    }
    saved = *a;
    a->next = b->next;
    a->parent = b->parent;
    b->next = saved.next;
    b->parent = saved.parent;
}

s32 Node_MeasureTextPrefix(s32 font, u8 *text, s32 length) {
    GlyphBuffer *record;
    s32 i;
    s32 total;

    record = Node_GetGlyphBuffer(font);
    total = 0;
    for (i = 0; i < length; i++) {
        total += record->glyphs[*text++ - 32].width;
    }
    total += Node_GetFontLetterSpacing(font) * (length - 1);
    return total;
}

/* Stores two bytes at offsets 0x2C and 0x2D of a record, a pair set together. */


void Node_SetRecordBytePair(struct Pair2C *record, u8 first, u8 second) {
    record->first = first;
    record->second = second;
}

/** Store a word at offset 0x2c. */
void Node_SetObjectWordAt2C(void *object, int value) {
    FrontendArchiveHandleView *record = object;
    record->archiveHandle = value;
}

/** Store a word at offset 0x2c. */
void Node_AssignObjectWordAt2C(void *object, int value) {
    FrontendArchiveHandleView *record = object;
    record->archiveHandle = value;
}

/* Stores four values into the consecutive words at offsets 0x2C to 0x38 of a record. */


void Node_SetRecordValueQuad(struct WidgetRecordValueQuadView *record, s32 first, s32 second, s32 third, s32 fourth) {
    record->values[0] = first;
    record->values[1] = second;
    record->values[2] = third;
    record->values[3] = fourth;
}

void Node_DrawButtonImage(ButtonWidget *widget, Triple at, Style style) {
    Shared_Quad box0;
    Shared_Quad box1;
    struct Pair14 *image;

    if (Widget_ComputeWidgetBounds((struct CacheResourceBlockView *)&box0, (struct CacheResourceBlockView *)&box1, (WidgetLayout *)widget, (sm_dldc *)&at) != 0) {
        if (at.z & 0x100) {
            image = ((struct Pair14 *)(widget->pressed));
#line 340
        } else if (at.z & 0x40) {
            image = ((struct Pair14 *)(widget->highlighted));
#line 342
        } else {
            image = ((struct Pair14 *)(widget->normal));
#line 344
        }
        if (image != 0) {
            at.x -= (s32)(image->first * style.scaleX);
            at.y -= (s32)(image->second * style.scaleY);
            {
                struct WidgetDrawBlock block;
                block.at = at;
                block.style = style;
                Widget_DrawWidget(image, VALUE_BITS(sm_dldc, block));
            }
#line 349
        }
    }
}

void Node_DrawClippedChildren(WidgetLayout *widget, Args args) {
    struct CacheResourceBlockView basis;
    struct CacheResourceBlockView value;
    struct CacheResourceBlockView transformed;
    struct CacheResourceBlockView first;
    s32 changed;
    UiWidget *window = (UiWidget *)widget;
#line 360

    changed = 0;
    g_frontendRenderStateInitialized = 0;
    if (Widget_ComputeWidgetBounds((struct CacheResourceBlockView *)&first, (struct CacheResourceBlockView *)&basis, widget, (sm_dldc *)&args) != 0) {
        if ((window->flags & 0x200) != 0) {
            ENG_GetClipBounds(&value.first, &value.third, &value.second, &value.fourth);
            transformed = value;
            if (Node_ClampRectToClip((struct CacheResourceBlockView *)&transformed,
                                     (struct CacheResourceBlockView *)&basis) == 0) {
#line 368
                return;
            }
            ENG_SetClipBounds(transformed.first, transformed.third,
                          transformed.second, transformed.fourth);
            changed = 1;
        }
        Widget_DrawVisibleSiblings(window->children, VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#line 375
        if (changed != 0) {
            ENG_SetClipBounds(value.first, value.third, value.second, value.fourth);
        }
    }
}

/* Intersects a rectangle with another in place, widening it to at least one unit and returning whether it was non-empty. */



s32 Node_ClampRectToClip(struct CacheResourceBlockView *rect, struct CacheResourceBlockView *clip) {
    s32 ok;
    s32 x0;
    s32 x1;
    s32 y0;
    s32 y1;
    s32 v;

    x0 = rect->first;
    ok = 1;
    if (x0 < clip->first) {
        x0 = clip->first;
    }
    x1 = rect->second;
    rect->first = x0;
    if (clip->second < x1) {
        x1 = clip->second;
    }
    y0 = rect->third;
    rect->second = x1;
    if (y0 < clip->third) {
        y0 = clip->third;
    }
    y1 = rect->fourth;
    rect->third = y0;
    if (clip->fourth < y1) {
        y1 = clip->fourth;
    }
    rect->fourth = y1;
    v = rect->first + 1;
    if (rect->second < v) {
        rect->second = v;
        ok = 0;
    }
    v = rect->third + 1;
    if (rect->fourth < v) {
        rect->fourth = v;
        ok = 0;
    }
    return ok;
}

void Node_SetDisplayClipBounds(s32 width, s32 height) {
    struct CacheResourceBlockView *rect = &g_frontendClipBounds;

    width--;
    height--;
    g_frontendViewportWidth = width;
    g_frontendViewportHeight = height;
    rect->third = 0;
    rect->first = 0;
    rect->second = width;
    rect->fourth = height;
}

/** Perform no work. */
void Node_NoOperation(void) {
}

/* Orders two records by the unsigned halfword at offset 0x14, returning the difference in the
   shape a sort comparator uses. */


int Node_CompareRecordShortValues(struct Field_u16_14 *a, struct Field_u16_14 *b) {
    return a->value - b->value;
}

void Node_ReleaseActiveChunkImages(void) {
    s32 e;
    s32 n;
    s32 i;
    ArchiveOwnedImageSlot *slot;

    for (e = 0; e < g_frontendResourceFontCount.count; e++) {
        if (((struct ArchiveOwnedImageEntry *)(g_frontendResourceFontCount.entries))[e].refCount != 0 && ((struct ArchiveOwnedImageEntry *)(g_frontendResourceFontCount.entries))[e].active != 0) {
#line 460
            for (n = 0; n < ((FontGlyphCountView *)(((struct ArchiveOwnedImageEntry *)(g_frontendResourceFontCount.entries))[e].def))->glyphCount; n++) {
#line 461
                slot = ((ArchiveOwnedImageSlot *)(((void **)(((struct ArchiveOwnedImageEntry *)(g_frontendResourceFontCount.entries))[e].pages))[n]));
#line 462
                for (i = 0; i < 96; i++) {
                    if (slot[i].flags & 1) {
                        Image_ReleaseImage((struct OwnedImage *)slot[i].data);
                        slot[i].flags = 0;
                        slot[i].owner = 0;
                        ((struct ArchiveOwnedImageEntry *)(g_frontendResourceFontCount.entries))[e].refCount--;
#line 468
                    }
                }
            }
            if (((struct ArchiveOwnedImageEntry *)(g_frontendResourceFontCount.entries))[e].refCount == 0) {
#line 472
                Node_ReleaseChunkImages(e);
                ((struct ArchiveOwnedImageEntry *)(g_frontendResourceFontCount.entries))[e].active = 0;
#line 474
            }
        }
    }
}

/* The immutable archive owns widget descriptors. Each live screen owns a writable
 * array with links into that array or another acquired screen. */
static Element *screenElement(Element *data, const Pack_UiScreen *page, const Pack_UiWidget *widget) {
    return widget ? &data[widget - page->widgets] : NULL;
}

void Node_BuildArchiveScreen(s32 index, void *data, s32 bytes) {
    const Pack_UiScreen *page = pack_ui_screen_descriptor(index);
    Element *elements = data;
    if (!page || !elements || page->widgetCount * sizeof(Element) != (size_t)bytes) __builtin_trap();
    __builtin_memset(data, 0, bytes);
    for (u32 i = 0; i < page->widgetCount; ++i) {
        const Pack_UiWidget *src = &page->widgets[i];
        Element *dst = &elements[i];
        dst->parent = screenElement(elements, page, src->parent);
        if (!dst->parent && src->type != 2 && page->offset == pack_ui_screen_descriptor(0)->offset)
            dst->parent = data;
        dst->left = screenElement(elements, page, src->next);
        dst->right = screenElement(elements, page, src->child);
        dst->id = src->id;
        dst->kind = src->type;
        dst->alpha = src->alpha;
        dst->alpha2 = src->alpha2;
        dst->flags = src->flags | (src->type == 2 ? 0x800 : 0);
        __builtin_memcpy(dst->rect, src->rect, sizeof(dst->rect));
        dst->scaleX = src->scaleX;
        dst->scaleY = src->scaleY;
        dst->scaled = src->word28;
        if (src->type == 4) {
            u16 glyph = ((u16)src->tailRaw[6] << 8) | src->tailRaw[7];
            __builtin_memcpy(dst->words, src->tailRaw, 6);
            __builtin_memcpy((u8 *)dst->words + 6, &glyph, sizeof(glyph));
            dst->words[2] = src->tail[2];
        } else {
            __builtin_memcpy(dst->words, src->tail, src->tailWords * sizeof(u32));
        }
        if (src->flags & PACK_UI_WIDGET_FLAG_LINKS) {
            for (int k = 0; k < 4; ++k) dst->links[k] = screenElement(elements, page, src->link[k]);
        }
        if (src->tailWords > 4) dst->linked_id = src->tail[4];
        if (src->type == 2) dst->defaultFocus = screenElement(elements, page, src->extra);
        if (src->type == 8) {
            for (int k = 0; k < 3; ++k) {
                u32 screen = src->ref[k].screen, offset = src->ref[k].offset;
                dst->links[k] = screen || offset ? Node_ResolveScreenReference(screen, offset) : NULL;
            }
        }
    }
}
#line 528

#include "FRONTEND/ARCHIVEDATA.H"
#include "FRONTEND/LAYOUT.H"
extern void *Cache_AllocateMemory(s32 size);
u8 *XPlus_CopyString(u8 *dst, u8 *src);
void XStdio_CloseStream(void);
void Node_LoadLanguageStrings(s32 index);
void Cache_FreeMemory(void *allocation);

#include "PORT/DISABLED_TEXT.H"
/* Glyphs keep their original indices, one-bit coverage and darker edge pixels. */
static void buildDisabledGlyphPalette(u8 *out, const u8 *palettes, s32 count, s32 stride, s32 colors,
                                      DisabledTextTint tint) {
    s32 i;
    s32 pass;
    s32 peak = 1;
    for (i = 0; i < colors; i++) {
        s32 light = 0;
        for (pass = 0; pass < count; pass++) {
            const u8 *entry = palettes + pass * stride + i * 2;
            u16 rgba = (entry[0] << 8) | entry[1];
            s32 luminance = 3 * (rgba >> 11) + 6 * ((rgba >> 6) & 31) + ((rgba >> 1) & 31);
            if ((rgba & 1) && luminance > light) {
                light = luminance;
            }
        }
        out[i * 2] = light >> 8;
        out[i * 2 + 1] = light & 255;
        if (light > peak) {
            peak = light;
        }
    }
    for (i = 0; i < colors; i++) {
        s32 light = (out[i * 2] << 8) | out[i * 2 + 1];
        u16 rgba = ((light * tint.red / peak) << 11) | ((light * tint.green / peak) << 6) |
                   ((light * tint.blue / peak) << 1) | (palettes[i * 2 + 1] & 1);
        out[i * 2] = rgba >> 8;
        out[i * 2 + 1] = rgba & 255;
    }
}

void Node_BuildDisabledGlyphPalette(u8 *out, const u8 *palettes, s32 count, s32 stride, s32 colors, s32 enhanced) {
    buildDisabledGlyphPalette(out, palettes, count, stride, colors,
                              enhanced ? DISABLED_TEXT_TINT_ENHANCED : DISABLED_TEXT_TINT_ORIGINAL);
}

/* Loads the string table of resource archive section index: frees the previous string buffer and
 * pointer table, reads the section's bytes from the archive file into a fresh buffer (its size is the
 * distance to the next section's start, or to the archive end for the last one), then builds the table of
 * string starts: entry 0 is the buffer, and every byte after a terminating zero starts the next string. */
void Node_LoadLanguageStrings(s32 languageIndex) {
    s32 stringCount;
    s32 bufferSize;
    s32 stringIndex;
    s32 closeArchive;
    u8 *character;

    closeArchive = 0;
    {
        /* The language's string count and section length come from the decoded descriptor, not a guest table. */
        const char *languageText;
        s32 languageLen;
        if (!pack_ui_language(languageIndex, &languageText, &languageLen, &stringCount)) return;
        bufferSize = languageLen;
    }
#line 587
    if (((uintptr_t)(g_frontendResourceState.StringBuffer))!= 0) {
#line 588
        Cache_FreeMemory(((void *)(g_frontendResourceState.StringBuffer)));
#line 589
    }
    ((g_frontendResourceState.StringBuffer) = (void *)(0));
#line 591
    if (((uintptr_t)(g_frontendResourceState.StringTable))!= 0) {
#line 592
        Cache_FreeMemory(((void *)(g_frontendResourceState.StringTable)));
#line 593
    }
    ((g_frontendResourceState.StringTable) = (void *)(0));
#line 595
    ((g_frontendResourceState.StringBuffer) = (Cache_AllocateMemory(bufferSize)));
#line 601
    /* The strings come from the decoded descriptor: its section was checked to end at a NUL at open. */
    {
        const char *text;
        s32 textLen, count;
        if (!((uintptr_t)(g_frontendResourceState.StringBuffer)) ||
            !pack_ui_language(languageIndex, &text, &textLen, &count) || textLen != bufferSize || count != stringCount) {
            return; /* the descriptor is fixed after open, so this only fails when the allocation does */
        }
        XPlus_CopyBytes(((void *)(g_frontendResourceState.StringBuffer)), text, bufferSize);
    }
#line 602
#line 603
    if (closeArchive) {
        XStdio_CloseStream();
        g_frontendResourceState.In = 0;
    }
    if (stringCount <= 0 || (u32)stringCount > __INT_MAX__ / sizeof(void *)) return;
    /* a table of guest words: stringCount << 2 bytes as on 32 bit, not host pointers of 8 bytes */
    ((g_frontendResourceState.StringTable) = (Cache_AllocateMemory(stringCount * sizeof(void *))));
    if (!((uintptr_t)(g_frontendResourceState.StringTable))) return;
#line 608
    ((((void **)(g_frontendResourceState.StringTable))[0]) = (((char *)(g_frontendResourceState.StringBuffer))));
#line 609
    stringIndex = 1;
    for (character = ((u8 *)(g_frontendResourceState.StringBuffer)) + 1; character < ((u8 *)(g_frontendResourceState.StringBuffer)) + bufferSize && stringIndex < stringCount; character++) {
#line 611
        if (*character == 0) {
            ((((void **)(g_frontendResourceState.StringTable))[stringIndex]) = ((char *)character + 1));
#line 613
            stringIndex++;
        }
    }
}

/* Opens the menu archive NAME: reads its table of contents, then its image table (with a fresh image
   and load state per entry), its text index (loading section 0), its resource map (with copies when
   g_frontendArchiveResident is set) and its fonts with their bitmap pages and glyph rows; records the name and closes
   the file. */
void Node_OpenResourceArchive(u8 *name) {
    t_resource *res;
    s32 handle;
    _sm_texture_element *texture;
    ArchiveFontRecord *entry;
    _sm_font *font;
    s32 *clutOffsets;
    s32 stride;
    s32 clut;
    s32 i;
    s32 n;
    s32 j;
    s32 archivePasses;

    res = &g_frontendResourceState;
    handle = XStdio_OpenStream(name, &s_frontendResourceOpenMode);
    res->In = handle;
    XStdio_ReadStream(&g_frontendResourceState.Header, sizeof(t_res_header), 1, handle);
    /* The archive is decoded once into native descriptors, and every screen, string and glyph row below comes from
       them. An archive that fails validation does not open. */
    if (!pack_ui_open(0x200000, (u32)g_stdioResourceStream.size)) {
        XStdio_CloseStream();
        res->In = 0;
        return;
    }
    g_frontendResourceState.NTextures =g_frontendResourceState.Header.TextureTableLen / sizeof(_sm_texture_element);
    if (g_frontendResourceState.NTextures > 0) {
        ((g_frontendResourceState.VramPool) = (Cache_AllocateMemory(g_frontendResourceState.NTextures * sizeof(struct OwnedImage))));
#line 645
        ((g_frontendResourceState.TexTimer) = (Cache_AllocateMemory(g_frontendResourceState.NTextures * sizeof(struct FrontendTextureTimerEntry))));
#line 646
        ((g_frontendResourceState.ChromaKey) = (Cache_AllocateMemory(g_frontendResourceState.NTextures * sizeof(s32))));
#line 647
        texture = (_sm_texture_element *)ptr_set_ret(&g_frontendResourceState.Texture, Cache_AllocateMemory(g_frontendResourceState.Header.TextureTableLen));
#line 648
        XStdio_SeekStream(res->In, g_frontendResourceState.Header.TextureTable, 0);
        XStdio_ReadStream(texture, sizeof(_sm_texture_element), g_frontendResourceState.NTextures, res->In);
        for (i = 0; i < g_frontendResourceState.NTextures; i++, texture++) {
            texture->SMFlags = 0;
            texture->TPage = 0;
            ((struct FrontendTextureTimerEntry *)(g_frontendResourceState.TexTimer))[i].retained = 0;
#line 654
            ((struct FrontendTextureTimerEntry *)(g_frontendResourceState.TexTimer))[i].id = 0;
#line 655
            texture->VramAddr = 0;
#line 656
            Image_ResetImage(&((struct OwnedImage *)(g_frontendResourceState.VramPool))[i]);
#line 657
        }
    }
    g_frontendResourceState.NLanguages = g_frontendResourceState.Header.LanguageTableLen / sizeof(ArchiveTextIndexEntry);
    if (g_frontendResourceState.NLanguages > 0) {
        /* The language table is read natively on 64 bit, but the block keeps its place in the guest heap so that every
           allocation after it lies where the 32 bit build puts it. */
        ((g_frontendResourceState.LangTable) = (Cache_AllocateMemory(g_frontendResourceState.Header.LanguageTableLen)));
        {
            /* The entries the 32 bit build reads from the file, made from the descriptors: where a language's text starts in
               the string section (the text of the languages before it) and how many strings it holds. */
            ArchiveTextIndexEntry *entries = ((ArchiveTextIndexEntry *)(g_frontendResourceState.LangTable));
            s32 languageStart = 0, languageIndex;
            if (entries != 0) {
                for (languageIndex = 0; languageIndex < g_frontendResourceState.NLanguages; languageIndex++) {
                    const char *languageText;
                    s32 languageLen, languageCount;
                    if (!pack_ui_language(languageIndex, &languageText, &languageLen, &languageCount)) break;
                    entries[languageIndex].start = languageStart;
                    entries[languageIndex].count = languageCount;
                    languageStart += languageLen;
                }
            }
        }
#line 664
        Node_LoadLanguageStrings(0);
    }
    g_frontendResourceState.NScreens = g_frontendResourceState.Header.ScreenTableLen / PACK_UI_SCREEN_BYTES;
    if (g_frontendResourceState.NScreens > 0) {
        ((g_frontendResourceState.Screen) = (Cache_AllocateMemory(g_frontendResourceState.NScreens * sizeof(ArchiveMapEntry))));
#line 669
        /* The screen table comes from the descriptors. The page copies the menus once kept in a second table
           (ScreenOriginal) are gone: a page is rebuilt from the pristine descriptor tree when it is needed. */
        for (i = 0; i < g_frontendResourceState.NScreens; i++) {
            s32 screenOffset, screenSize;
            if (!pack_ui_screen_extent(i, &screenOffset, &screenSize)) __builtin_trap();
            ((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i].offset = screenOffset;
            ((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i].size = pack_ui_screen_descriptor(i)->widgetCount * sizeof(Element);
        }
#line 675
        for (i = 0; i < g_frontendResourceState.NScreens; i++) {
            ((ArchiveMapEntry *)(g_frontendResourceState.Screen))[i].data = 0;
#line 677
        }
        ((g_frontendResourceState.RefCount) = (Cache_AllocateMemory(g_frontendResourceState.NScreens * sizeof(s16))));
#line 679
        XPlus_FillBytes(((void *)(g_frontendResourceState.RefCount)), 0, g_frontendResourceState.NScreens * sizeof(s16));
#line 680
        ((g_frontendResourceState.ScreenFlags) = (Cache_AllocateMemory(g_frontendResourceState.NScreens * sizeof(s16))));
#line 681
        XPlus_FillBytes(((void *)(g_frontendResourceState.ScreenFlags)), 0, g_frontendResourceState.NScreens * sizeof(s16));
#line 682
    }
    if (g_frontendResourceState.Header.FontTableLen > 0) {
        /* The block is taken and filled on both builds so every guest heap block and its stale words match 32 bit. */
        clutOffsets = Cache_AllocateMemory(g_frontendResourceState.Header.FontClutTableLen);
        XStdio_SeekStream(res->In, g_frontendResourceState.Header.FontClutTable, 0);
        XStdio_ReadStream(clutOffsets, g_frontendResourceState.Header.FontClutTableLen, 1, res->In);
        ((g_frontendResourceState.FontTable) = (Cache_AllocateMemory(g_frontendResourceState.Header.FontTableLen)));
#line 688
        XStdio_SeekStream(res->In, g_frontendResourceState.Header.FontTable, 0);
        XStdio_ReadStream(((void *)(g_frontendResourceState.FontTable)), g_frontendResourceState.Header.FontTableLen, 1, res->In);
#line 690
        g_frontendResourceState.NFonts = g_frontendResourceState.Header.FontTableLen / sizeof(ArchiveFontRecord);
        ((g_frontendResourceState.Font) = (Cache_AllocateMemory(g_frontendResourceState.NFonts * sizeof(_sm_font))));
#line 692
        XPlus_FillBytes(((void *)(g_frontendResourceState.Font)), 0, g_frontendResourceState.NFonts * sizeof(_sm_font));
#line 693
        for (i = 0; i < g_frontendResourceState.NFonts; i++) {
            ((((_sm_font *)(g_frontendResourceState.Font))[i].TableEntry) = (&((ArchiveFontRecord *)(g_frontendResourceState.FontTable))[i]));
#line 695
        }
        clut = 0;
        for (n = 0; n < g_frontendResourceState.NFonts; n++) {
            entry = ((ArchiveFontRecord *)(((_sm_font *)(g_frontendResourceState.Font))[n].TableEntry));
#line 699
            font = &((_sm_font *)(g_frontendResourceState.Font))[n];
#line 700
            pack_ui_font_glyphs(n, (u8 *)font->CharInfo);
            /* Keep both disabled styles cached so switching the setting never recolors a live glyph. */
            archivePasses = entry->bitmapCount;
            if (archivePasses > 0) {
                entry->bitmapCount += 2;
            }
            ((font->Char) = (Cache_AllocateMemory(entry->bitmapCount * sizeof(void *))));
#line 710
            ((((void **)(font->Char))[0]) = (Cache_AllocateMemory(entry->bitmapCount * 96 * sizeof(t_char))));
#line 711
            XPlus_FillBytes(((t_char *)(((void **)(font->Char))[0])), 0, entry->bitmapCount * 96 * sizeof(t_char));
#line 712
            for (j = 0; j < entry->bitmapCount; j++) {
                ((((void **)(font->Char))[j]) = (((t_char *)(((void **)(font->Char))[0])) + j * 96));
#line 714
            }
            if (entry->bitmapCount > 0) {
                stride = (entry->glyphWidth * 2 + 7) & ~7;
                ((font->Clut) = (Cache_AllocateMemory(entry->bitmapCount * sizeof(void *))));
#line 718
                ((((void **)(font->Clut))[0]) = (Cache_AllocateMemory(entry->bitmapCount * stride)));
#line 719
                {
                    /* the font's palettes as the descriptor holds them: the archive's own bitmapCount of them */
                    s32 descriptorStride, descriptorCount;
                    const u8 *palettes = pack_ui_font_clut(n, &descriptorStride, &descriptorCount);
                    if (palettes && descriptorStride == stride) {
                        XPlus_CopyBytes(((u8 *)(((void **)(font->Clut))[0])), palettes,
                                        descriptorCount * descriptorStride);
                    }
                }
                for (j = 0; j < entry->bitmapCount; j++) {
                    ((((void **)(font->Clut))[j]) = (((u8 *)(((void **)(font->Clut))[0])) + j * stride));
#line 727
                }
                if (n < 0) {
                    stride = 0;
                }
                Node_BuildDisabledGlyphPalette(((u8 *)(((void **)(font->Clut))[archivePasses])), ((u8 *)(((void **)(font->Clut))[0])), archivePasses,
                                               stride, entry->glyphWidth, 0);
                Node_BuildDisabledGlyphPalette(((u8 *)(((void **)(font->Clut))[archivePasses + 1])), ((u8 *)(((void **)(font->Clut))[0])), archivePasses,
                                               stride, entry->glyphWidth, 1);
                clut += archivePasses;
            }
        }
        Cache_FreeMemory(clutOffsets);
        (void)clut; /* the palette blocks come from the descriptors in font order */
    } else {
        g_frontendResourceState.NFonts = 0;
    }
    g_frontendResourceState.Init = 1;
    XPlus_CopyString((u8 *)g_frontendResourceState.Name, name);
    g_frontendResourceState.NeverFreeResources = 0;
    XStdio_CloseStream();
    g_frontendResourceState.In = 0;
}
