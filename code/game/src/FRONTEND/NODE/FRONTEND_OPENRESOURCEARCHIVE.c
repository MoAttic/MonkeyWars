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
#include "MATH/N64_ENG.H"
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
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->next)!= 0 && GUEST_GET(node->next, struct WidgetPointHitView *)->id == (u16)id) {
#else
#line 34
        if (node->next != 0 && node->next->id == (u16)id) {
#endif
#line 35
            found = node;
        }
#if __SIZEOF_POINTER__ > 4
        if (found == 0 && GUEST_GET_WORD(node->child)!= 0) {
#else
#line 37
        if (found == 0 && node->child != 0) {
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
            found = Node_FindWidgetPredecessor(GUEST_GET(node->child, struct Tree *), (u16)childId);
#else
#line 38
            found = Node_FindWidgetPredecessor(node->child, (u16)childId);
#endif
#line 39
        }
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, struct Tree *);
#else
#line 40
        node = node->next;
#endif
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

/* Draws the child at 0x8 of a window with the arguments passed by value after clearing g_frontendRenderStateInitialized once Widget_ComputeWidgetBounds resolves the window's rectangle, and when flag 0x200 of the halfword at 0x12 is set it saves the four values N64Eng_GetClipBounds reports, narrows them by the resolved basis through Node_ClampRectToClip_FrontendOpenresourcearchive, giving up when it fails, and installs them through N64Eng_SetClipBounds around the draw, restoring the saved values after it. Adapted from SmpOverlay_DrawOverlayWidget_FrontendOpenresourcearchive with g_frontendRenderStateInitialized cleared before the rectangle is resolved, the resolved basis declared first, and a failed Node_ClampRectToClip_FrontendOpenresourcearchive ending the function. */







extern void N64Eng_GetClipBounds(u32 *, u32 *, u32 *, u32 *);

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

#if __SIZEOF_POINTER__ > 4
#include "FRONTEND/ARCHIVEDATA.H"
#include "COMMON/MEMORY_STREAM_BUFFER.H"

/* The native UI archive (shim/assets/ui_archive_host.c): the decoded descriptors the menu pages are built from. */
extern int n64c_ui_open(u32 rom, u32 bytes);
extern void n64c_ui_close(void);
extern int n64c_ui_language(u32 language, const char **text, s32 *textLen, s32 *count);
extern int n64c_ui_font_glyphs(u32 font, u8 *glyphs);
extern const u8 *n64c_ui_font_clut(u32 font, s32 *stride, s32 *count);
extern int n64c_ui_screen_extent(u32 screen, s32 *offset, s32 *size);
extern int n64c_ui_emit_screen(u32 screen, void *dst, u32 bytes, u32 guestBase,
                               u32 (*resolve)(void *context, u32 screen, u32 offset), void *context);

/* A type 8 widget's reference to a byte of another screen's page: the guest address of that byte, acquiring the
   screen first when it is not loaded, or 0. The decoder has checked the screen and offset against the screen table. */
static u32 Node_ResolveScreenReference(void *context, u32 index, u32 offset) {
    void *data;
    u32 guest;
    (void)context;
    if ((s32)index >= g_frontendResourceState.NScreens) return 0;
    if (GUEST_GET(g_frontendResourceState.Screen, ArchiveMapEntry *)[index].size <= (s32)offset) return 0;
    data = Node_GetScreenData(index);
    if (!data) {
        Node_AcquireArchiveEntry(index);
        data = Node_GetScreenData(index);
        if (!data) return 0;
        GUEST_GET(g_frontendResourceScreenFlags, u16 *)[index] |= 1;
    }
    return n64c_host_to_guest(data, offset + 1, &guest) ? guest + offset : 0;
}
#else
#line 132
static inline void Node_ResolveWidgetResourceReference(UiWidget *widget) {
    UiWidget *w;
    u32 index;
    s32 offset;
    s32 data;

    w = widget;
    index = (u32)(w->words[0] & 0xFFFF0000) >> 16;
    offset = w->words[0] & 0xFFFF;
    if (index != 0 || offset != 0) {
        data = GUEST_WORD(int, Node_GetScreenData(index));
        if (data == 0) {
            Node_AcquireArchiveEntry(index);
            data = GUEST_WORD(int, Node_GetScreenData(index));
            g_frontendResourceScreenFlags[index] |= 1;
        }
        w->words[0] = data + offset;
    }
    index = (u32)(w->words[1] & 0xFFFF0000) >> 16;
    offset = w->words[1] & 0xFFFF;
    if (index != 0 || offset != 0) {
        data = GUEST_WORD(int, Node_GetScreenData(index));
        if (data == 0) {
            Node_AcquireArchiveEntry(index);
            data = GUEST_WORD(int, Node_GetScreenData(index));
            g_frontendResourceScreenFlags[index] |= 1;
        }
        w->words[1] = data + offset;
    }
    index = (u32)(w->words[2] & 0xFFFF0000) >> 16;
    offset = w->words[2] & 0xFFFF;
    if (index != 0 || offset != 0) {
        data = GUEST_WORD(int, Node_GetScreenData(index));
        if (data == 0) {
            Node_AcquireArchiveEntry(index);
            data = GUEST_WORD(int, Node_GetScreenData(index));
            g_frontendResourceScreenFlags[index] |= 1;
        }
        w->words[2] = data + offset;
    }
}
#endif
#line 173

void Node_WrapNodeInParent(struct Tree *node, struct Tree *added) {
    struct Tree *parent;
    NODE_WRAP_PREPARE(node, added)
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(added->child, node);
#else
#line 177
    added->child = node;
#endif
#line 178
    added->parent = node->parent;
    added->next = node->next;
#if __SIZEOF_POINTER__ > 4
    parent = GUEST_GET(node->parent, struct Tree *);
#else
#line 180
    parent = node->parent;
#endif
#line 181
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(parent->child, struct Tree *)== node) {
#else
#line 181
    if (parent->child == node) {
#endif
#line 182
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(parent->child, added);
#else
#line 182
        parent->child = added;
#endif
#line 183
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(findPredecessor(parent, (u16)node->id)->next, added);
#else
#line 184
        findPredecessor(parent, (u16)node->id)->next = added;
#endif
#line 185
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(node->next, 0);
#else
#line 186
    node->next = 0;
#endif
#line 187
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(node->parent, added);
#else
#line 187
    node->parent = added;
#endif
#line 188
    node->reservedHalfwordFirst = 0;
    node->reservedHalfwordSecond = 0;
}

/* Walks a node tree recursively, replacing every reference to one pointer with another in each node's link fields. */



void Node_ReplaceNodeRefs(WidgetReferenceNodeView *node, void *from, void *to) {
    if (node != 0) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->left)!= 0) {
#else
#line 198
        if (node->left != 0) {
#endif
#line 199
#if __SIZEOF_POINTER__ > 4
            Node_ReplaceNodeRefs(GUEST_GET(node->left, WidgetReferenceNodeView *), from, to);
#else
#line 199
            Node_ReplaceNodeRefs(node->left, from, to);
#endif
#line 200
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->right)!= 0) {
#else
#line 201
        if (node->right != 0) {
#endif
#line 202
#if __SIZEOF_POINTER__ > 4
            Node_ReplaceNodeRefs(GUEST_GET(node->right, WidgetReferenceNodeView *), from, to);
#else
#line 202
            Node_ReplaceNodeRefs(node->right, from, to);
#endif
#line 203
        }
        if (node->flags & 0x10) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(node->ref30, void *)== from) {
#else
#line 205
            if (node->ref30 == from) {
#endif
#line 206
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->ref30, to);
#else
#line 206
                node->ref30 = to;
#endif
#line 207
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(node->ref34, void *)== from) {
#else
#line 208
            if (node->ref34 == from) {
#endif
#line 209
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->ref34, to);
#else
#line 209
                node->ref34 = to;
#endif
#line 210
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(node->ref38, void *)== from) {
#else
#line 211
            if (node->ref38 == from) {
#endif
#line 212
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->ref38, to);
#else
#line 212
                node->ref38 = to;
#endif
#line 213
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(node->ref2C, void *)== from) {
#else
#line 214
            if (node->ref2C == from) {
#endif
#line 215
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->ref2C, to);
#else
#line 215
                node->ref2C = to;
#endif
#line 216
            }
        }
        if (node->kind == 2) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(node->ref44, void *)== from) {
#else
#line 219
            if (node->ref44 == from) {
#endif
#line 220
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->ref44, to);
#else
#line 220
                node->ref44 = to;
#endif
#line 221
            }
        }
    }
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
#if __SIZEOF_POINTER__ > 4
        cursorA = GUEST_GET(cursorA->parent, WidgetTreePositionView *);
#else
#line 242
        cursorA = cursorA->parent;
#endif
#line 243
        goto root;
    }
#if __SIZEOF_POINTER__ > 4
    cursorA = GUEST_GET(a->parent, WidgetTreePositionView *);
#else
#line 245
    cursorA = a->parent;
#endif
#line 246
#if __SIZEOF_POINTER__ > 4
    w = GUEST_GET(cursorA->child, WidgetTreePositionView *);
#else
#line 246
    w = cursorA->child;
#endif
#line 247
    cursorA = 0;
    goto testA;
nextA:
#if __SIZEOF_POINTER__ > 4
    w = GUEST_GET(cursorA->next, WidgetTreePositionView *);
#else
#line 250
    w = cursorA->next;
#endif
#line 251
testA:
    if (w != a) {
        cursorA = w;
        if (cursorA != 0) {
            goto nextA;
        }
    }
#if __SIZEOF_POINTER__ > 4
    cursorB = GUEST_GET(b->parent, WidgetTreePositionView *);
#else
#line 258
    cursorB = b->parent;
#endif
#line 259
#if __SIZEOF_POINTER__ > 4
    w = GUEST_GET(cursorB->child, WidgetTreePositionView *);
#else
#line 259
    w = cursorB->child;
#endif
#line 260
    cursorB = 0;
    goto testB;
nextB:
#if __SIZEOF_POINTER__ > 4
    w = GUEST_GET(cursorB->next, WidgetTreePositionView *);
#else
#line 263
    w = cursorB->next;
#endif
#line 264
testB:
    if (w != b) {
        cursorB = w;
        if (cursorB != 0) {
            goto nextB;
        }
    }
    if (cursorA != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(cursorA->next, b);
#else
#line 272
        cursorA->next = b;
#endif
#line 273
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(a->parent, struct WidgetTreePositionView *)->child, b);
#else
#line 274
        a->parent->child = b;
#endif
#line 275
    }
    if (cursorB != 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(cursorB->next, a);
#else
#line 277
        cursorB->next = a;
#endif
#line 278
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(b->parent, struct WidgetTreePositionView *)->child, a);
#else
#line 279
        b->parent->child = a;
#endif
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
#if __SIZEOF_POINTER__ > 4
            image = GUEST_GET(widget->pressed, struct Pair14 *);
#else
#line 339
            image = widget->pressed;
#endif
#line 340
        } else if (at.z & 0x40) {
#if __SIZEOF_POINTER__ > 4
            image = GUEST_GET(widget->highlighted, struct Pair14 *);
#else
#line 341
            image = widget->highlighted;
#endif
#line 342
        } else {
#if __SIZEOF_POINTER__ > 4
            image = GUEST_GET(widget->normal, struct Pair14 *);
#else
#line 343
            image = widget->normal;
#endif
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
    QuadN64EngDrawNumericWidgetChildren basis;
    QuadN64EngDrawNumericWidgetChildren value;
    QuadN64EngDrawNumericWidgetChildren transformed;
    QuadN64EngDrawNumericWidgetChildren first;
    s32 changed;
#if __SIZEOF_POINTER__ > 4
    UiWidget *window = (UiWidget *)widget;
#else
#line 359
    UiWidget *window = widget;
#endif
#line 360

    changed = 0;
    g_frontendRenderStateInitialized = 0;
    if (Widget_ComputeWidgetBounds((struct CacheResourceBlockView *)&first, (struct CacheResourceBlockView *)&basis, widget, (sm_dldc *)&args) != 0) {
        if ((window->flags & 0x200) != 0) {
            N64Eng_GetClipBounds(&value.x, &value.z, &value.y, &value.w);
            transformed = value;
#if __SIZEOF_POINTER__ > 4
            if (Node_ClampRectToClip((struct CacheResourceBlockView *)&transformed,
                                     (struct CacheResourceBlockView *)&basis) == 0) {
#else
#line 367
            if (Node_ClampRectToClip(&transformed, &basis) == 0) {
#endif
#line 368
                return;
            }
            N64Eng_SetClipBounds(transformed.x, transformed.z,
                          transformed.y, transformed.w);
            changed = 1;
        }
#if __SIZEOF_POINTER__ > 4
        Widget_DrawVisibleSiblings(n64c_guest_to_host(window->children, UI_WIDGET_HEADER_BYTES), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#else
#line 374
        Widget_DrawVisibleSiblings(window->children, VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#endif
#line 375
        if (changed != 0) {
            N64Eng_SetClipBounds(value.x, value.z, value.y, value.w);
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
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveOwnedImageEntry *)[e].refCount != 0 && GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveOwnedImageEntry *)[e].active != 0) {
#else
#line 459
        if (g_frontendResourceFontCount.entries[e].refCount != 0 && g_frontendResourceFontCount.entries[e].active != 0) {
#endif
#line 460
#if __SIZEOF_POINTER__ > 4
            for (n = 0; n < GUEST_GET(GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveOwnedImageEntry *)[e].def, FontGlyphCountView *)->glyphCount; n++) {
#else
#line 460
            for (n = 0; n < g_frontendResourceFontCount.entries[e].def->glyphCount; n++) {
#endif
#line 461
#if __SIZEOF_POINTER__ > 4
                slot = GUEST_GET(GUEST_GET(GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveOwnedImageEntry *)[e].pages, N64cGuestPtr *)[n], ArchiveOwnedImageSlot *);
#else
#line 461
                slot = g_frontendResourceFontCount.entries[e].pages[n];
#endif
#line 462
                for (i = 0; i < 96; i++) {
                    if (slot[i].flags & 1) {
                        Image_ReleaseImage((struct OwnedImage *)slot[i].data);
                        slot[i].flags = 0;
                        slot[i].owner = 0;
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveOwnedImageEntry *)[e].refCount--;
#else
#line 467
                        g_frontendResourceFontCount.entries[e].refCount--;
#endif
#line 468
                    }
                }
            }
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveOwnedImageEntry *)[e].refCount == 0) {
#else
#line 471
            if (g_frontendResourceFontCount.entries[e].refCount == 0) {
#endif
#line 472
                Node_ReleaseChunkImages(e);
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_frontendResourceFontCount.entries, struct ArchiveOwnedImageEntry *)[e].active = 0;
#else
#line 473
                g_frontendResourceFontCount.entries[e].active = 0;
#endif
#line 474
            }
        }
    }
}

#if __SIZEOF_POINTER__ > 4
/* Builds screen index's widget page in data (bytes long, the screen's size) from the native descriptors: the
 * records as the archive holds them in the guest word layout, every link a guest address inside the page, the
 * loader's fixes applied, type 8 references resolved through Node_ResolveScreenReference. The descriptor is the
 * pristine tree, so a page is rebuilt from it whenever a menu needs it fresh. */
void Node_BuildArchiveScreen(s32 index, void *data, s32 bytes) {
    u32 base;
    if (index < 0 || bytes < UI_WIDGET_HEADER_BYTES || !n64c_host_to_guest(data, bytes, &base)) return;
    n64c_ui_emit_screen((u32)index, data, (u32)bytes, base, Node_ResolveScreenReference, 0);
}
#else
#line 479
void Node_RelocateWidgetTree(UiWidget *widget, s32 base, s32 old) {
    for (; widget != 0; widget = widget->next) {
        if (widget->flags & 0x10) {
            if (widget->words[0] != 0) {
                widget->words[0] = widget->words[0] + base - old;
            }
            if (widget->words[1] != 0) {
                widget->words[1] = widget->words[1] + base - old;
            }
            if (widget->words[2] != 0) {
                widget->words[2] = widget->words[2] + base - old;
            }
            if (widget->words[3] != 0) {
                widget->words[3] = widget->words[3] + base - old;
            }
        }
        switch (widget->type) {
            case 3:
                if (widget->words[0] < 0 || g_frontendResourceTextureCount - 1 < widget->words[0]) {
                    widget->words[0] = 0;
                }
                break;
            case 2:
                if (widget->extra != 0) {
                    widget->extra = widget->extra + base - old;
                }
                widget->flags |= 0x800;
                break;
            case 4:
                widget->words[3] = 0;
                break;
            case 8:
                Node_ResolveWidgetResourceReference(widget);
                break;
        }
        if ((widget->name != 0 && (widget->next != 0 || widget->children != 0)) || widget->type != 2) {
            widget->name = widget->name + base - old;
        } else {
            widget->name = 0;
        }
        if (widget->children != 0) {
            widget->children = (UiWidget *)((s32)widget->children + base - old);
            Node_RelocateWidgetTree(widget->children, base, old);
        }
        if (widget->next != 0) {
            widget->next = (UiWidget *)((s32)widget->next + base - old);
        }
    }
}
#endif
#line 528

#include "FRONTEND/ARCHIVEDATA.H"
#include "FRONTEND/LAYOUT.H"
extern void *Cache_AllocateMemory(s32 size);
u8 *XPlus_CopyString(u8 *dst, u8 *src);
void XStdio_CloseStream(void);
void Node_LoadLanguageStrings(s32 index);
void Cache_FreeMemory(void *allocation);

#if RAGE_NATIVE_SETTINGS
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
#endif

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
#if __SIZEOF_POINTER__ > 4
    {
        /* The language's string count and section length come from the decoded descriptor, not a guest table. */
        const char *languageText;
        s32 languageLen;
        if (!n64c_ui_language(languageIndex, &languageText, &languageLen, &stringCount)) return;
        bufferSize = languageLen;
    }
#else
#line 586
    stringCount = g_frontendResourceState.LangTable[languageIndex].count;
#endif
#line 587
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(g_frontendResourceState.StringBuffer)!= 0) {
#else
#line 587
    if (g_frontendResourceState.StringBuffer != 0) {
#endif
#line 588
#if __SIZEOF_POINTER__ > 4
        Cache_FreeMemory(GUEST_GET(g_frontendResourceState.StringBuffer, void *));
#else
#line 588
        Cache_FreeMemory(g_frontendResourceState.StringBuffer);
#endif
#line 589
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(g_frontendResourceState.StringBuffer, 0);
#else
#line 590
    g_frontendResourceState.StringBuffer = 0;
#endif
#line 591
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(g_frontendResourceState.StringTable)!= 0) {
#else
#line 591
    if (g_frontendResourceState.StringTable != 0) {
#endif
#line 592
#if __SIZEOF_POINTER__ > 4
        Cache_FreeMemory(GUEST_GET(g_frontendResourceState.StringTable, void *));
#else
#line 592
        Cache_FreeMemory(g_frontendResourceState.StringTable);
#endif
#line 593
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(g_frontendResourceState.StringTable, 0);
#else
#line 594
    g_frontendResourceState.StringTable = 0;
#endif
#line 595
#if __SIZEOF_POINTER__ <= 4
    if (languageIndex < g_frontendResourceState.NLanguages - 1) {
#line 596
        bufferSize = g_frontendResourceState.LangTable[languageIndex + 1].start - g_frontendResourceState.LangTable[languageIndex].start;
#line 597
    } else {
#line 598
        bufferSize = g_frontendResourceState.Header.StringTableLen - g_frontendResourceState.LangTable[languageIndex].start;
#line 599
    }
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_frontendResourceState.StringBuffer, Cache_AllocateMemory(bufferSize));
#else
#line 600
    g_frontendResourceState.StringBuffer = Cache_AllocateMemory(bufferSize);
#endif
#line 601
#if __SIZEOF_POINTER__ > 4
    /* The strings come from the decoded descriptor: its section was checked to end at a NUL at open. */
    {
        const char *text;
        s32 textLen, count;
        if (!GUEST_GET_WORD(g_frontendResourceState.StringBuffer) ||
            !n64c_ui_language(languageIndex, &text, &textLen, &count) || textLen != bufferSize || count != stringCount) {
            return; /* the descriptor is fixed after open, so this only fails when the allocation does */
        }
        XPlus_CopyBytes(GUEST_GET(g_frontendResourceState.StringBuffer, void *), text, bufferSize);
    }
#else
#line 601
    XStdio_SeekStream(g_frontendResourceState.In, g_frontendResourceState.LangTable[languageIndex].start + g_frontendResourceState.Header.StringTable, 0);
#endif
#line 602
#if __SIZEOF_POINTER__ > 4
#else
#line 602
    XStdio_ReadStream(g_frontendResourceState.StringBuffer, bufferSize, 1, g_frontendResourceState.In);
#endif
#line 603
    if (closeArchive) {
        XStdio_CloseStream();
        g_frontendResourceState.In = 0;
    }
#if __SIZEOF_POINTER__ > 4
    if (stringCount <= 0 || (u32)stringCount > __INT_MAX__ / sizeof(N64cGuestPtr)) return;
    /* a table of guest words: stringCount << 2 bytes as on 32 bit, not host pointers of 8 bytes */
    GUEST_SET(g_frontendResourceState.StringTable, Cache_AllocateMemory(stringCount * sizeof(N64cGuestPtr)));
    if (!GUEST_GET_WORD(g_frontendResourceState.StringTable)) return;
#else
#line 607
    g_frontendResourceState.StringTable = Cache_AllocateMemory(stringCount << 2);
#endif
#line 608
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_frontendResourceState.StringTable, N64cGuestPtr *)[0], GUEST_GET(g_frontendResourceState.StringBuffer, char *));
#else
#line 608
    g_frontendResourceState.StringTable[0] = g_frontendResourceState.StringBuffer;
#endif
#line 609
    stringIndex = 1;
#if __SIZEOF_POINTER__ > 4
    for (character = GUEST_GET(g_frontendResourceState.StringBuffer, u8 *) + 1; character < GUEST_GET(g_frontendResourceState.StringBuffer, u8 *) + bufferSize && stringIndex < stringCount; character++) {
#else
#line 610
    for (character = (u8 *)g_frontendResourceState.StringBuffer + 1; character < (u8 *)g_frontendResourceState.StringBuffer + bufferSize && stringIndex < stringCount; character++) {
#endif
#line 611
        if (*character == 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(g_frontendResourceState.StringTable, N64cGuestPtr *)[stringIndex], (char *)character + 1);
#else
#line 612
            g_frontendResourceState.StringTable[stringIndex] = (char *)character + 1;
#endif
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
#if RAGE_NATIVE_SETTINGS
    s32 archivePasses;
#endif

    res = &g_frontendResourceState;
    handle = XStdio_OpenStream(name, &s_frontendResourceOpenMode);
    res->In = handle;
    XStdio_ReadStream(&g_frontendResourceState.Header, sizeof(t_res_header), 1, handle);
#if __SIZEOF_POINTER__ > 4
    /* The archive is decoded once into native descriptors, and every screen, string and glyph row below comes from
       them. An archive that fails validation does not open. */
    if (!n64c_ui_open(0x200000, (u32)g_stdioResourceStream.size)) {
        XStdio_CloseStream();
        res->In = 0;
        return;
    }
#endif
    g_frontendResourceState.NTextures =g_frontendResourceState.Header.TextureTableLen / sizeof(_sm_texture_element);
    if (g_frontendResourceState.NTextures > 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_frontendResourceState.VramPool, Cache_AllocateMemory(g_frontendResourceState.NTextures * sizeof(struct OwnedImage)));
#else
#line 644
        g_frontendResourceState.VramPool = Cache_AllocateMemory(g_frontendResourceState.NTextures * sizeof(struct OwnedImage));
#endif
#line 645
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_frontendResourceState.TexTimer, Cache_AllocateMemory(g_frontendResourceState.NTextures * sizeof(struct FrontendTextureTimerEntry)));
#else
#line 645
        g_frontendResourceState.TexTimer = Cache_AllocateMemory(g_frontendResourceState.NTextures * sizeof(struct FrontendTextureTimerEntry));
#endif
#line 646
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_frontendResourceState.ChromaKey, Cache_AllocateMemory(g_frontendResourceState.NTextures * sizeof(N64cGuestPtr)));
#else
#line 646
        g_frontendResourceState.ChromaKey = Cache_AllocateMemory(g_frontendResourceState.NTextures * sizeof(void *));
#endif
#line 647
#if __SIZEOF_POINTER__ > 4
        texture = (_sm_texture_element *)n64c_guest_set_ret(&g_frontendResourceState.Texture, Cache_AllocateMemory(g_frontendResourceState.Header.TextureTableLen));
#else
#line 647
        texture = g_frontendResourceState.Texture = Cache_AllocateMemory(g_frontendResourceState.Header.TextureTableLen);
#endif
#line 648
        XStdio_SeekStream(res->In, g_frontendResourceState.Header.TextureTable, 0);
        XStdio_ReadStream(texture, sizeof(_sm_texture_element), g_frontendResourceState.NTextures, res->In);
        for (i = 0; i < g_frontendResourceState.NTextures; i++, texture++) {
            texture->SMFlags = 0;
            texture->TPage = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceState.TexTimer, struct FrontendTextureTimerEntry *)[i].retained = 0;
#else
#line 653
            g_frontendResourceState.TexTimer[i].retained = 0;
#endif
#line 654
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceState.TexTimer, struct FrontendTextureTimerEntry *)[i].id = 0;
#else
#line 654
            g_frontendResourceState.TexTimer[i].id = 0;
#endif
#line 655
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceState.Texture, _sm_texture_element *)[i].VramAddr = n64c_guest_word(&GUEST_GET(g_frontendResourceState.VramPool, struct OwnedImage *)[i]);
#else
#line 655
            g_frontendResourceState.Texture[i].VramAddr = &g_frontendResourceState.VramPool[i];
#endif
#line 656
#if __SIZEOF_POINTER__ > 4
            Image_ResetImage(&GUEST_GET(g_frontendResourceState.VramPool, struct OwnedImage *)[i]);
#else
#line 656
            Image_ResetImage(&g_frontendResourceState.VramPool[i]);
#endif
#line 657
        }
    }
    g_frontendResourceState.NLanguages = g_frontendResourceState.Header.LanguageTableLen / sizeof(ArchiveTextIndexEntry);
    if (g_frontendResourceState.NLanguages > 0) {
#if __SIZEOF_POINTER__ > 4
        /* The language table is read natively on 64 bit, but the block keeps its place in the guest heap so that every
           allocation after it lies where the 32 bit build puts it. */
        GUEST_SET(g_frontendResourceState.LangTable, Cache_AllocateMemory(g_frontendResourceState.Header.LanguageTableLen));
        {
            /* The entries the 32 bit build reads from the file, made from the descriptors: where a language's text starts in
               the string section (the text of the languages before it) and how many strings it holds. */
            ArchiveTextIndexEntry *entries = GUEST_GET(g_frontendResourceState.LangTable, ArchiveTextIndexEntry *);
            s32 languageStart = 0, languageIndex;
            if (entries != 0) {
                for (languageIndex = 0; languageIndex < g_frontendResourceState.NLanguages; languageIndex++) {
                    const char *languageText;
                    s32 languageLen, languageCount;
                    if (!n64c_ui_language(languageIndex, &languageText, &languageLen, &languageCount)) break;
                    entries[languageIndex].start = languageStart;
                    entries[languageIndex].count = languageCount;
                    languageStart += languageLen;
                }
            }
        }
#else
#line 661
        g_frontendResourceState.LangTable = Cache_AllocateMemory(g_frontendResourceState.Header.LanguageTableLen);
#line 662
        XStdio_SeekStream(res->In, g_frontendResourceState.Header.LanguageTable, 0);
#line 663
        XStdio_ReadStream(g_frontendResourceState.LangTable, g_frontendResourceState.Header.LanguageTableLen, 1, res->In);
#endif
#line 664
        Node_LoadLanguageStrings(0);
    }
    g_frontendResourceState.NScreens = g_frontendResourceState.Header.ScreenTableLen / sizeof(ArchiveMapEntry);
    if (g_frontendResourceState.NScreens > 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_frontendResourceState.Screen, Cache_AllocateMemory(g_frontendResourceState.Header.ScreenTableLen));
#else
#line 668
        g_frontendResourceState.Screen = Cache_AllocateMemory(g_frontendResourceState.Header.ScreenTableLen);
#endif
#line 669
#if __SIZEOF_POINTER__ > 4
        /* The screen table comes from the descriptors. The page copies the menus once kept in a second table
           (ScreenOriginal) are gone: a page is rebuilt from the pristine descriptor tree when it is needed. */
        for (i = 0; i < g_frontendResourceState.NScreens; i++) {
            s32 screenOffset, screenSize;
            if (!n64c_ui_screen_extent(i, &screenOffset, &screenSize)) screenOffset = screenSize = 0;
            GUEST_GET(g_frontendResourceState.Screen, ArchiveMapEntry *)[i].offset = screenOffset;
            GUEST_GET(g_frontendResourceState.Screen, ArchiveMapEntry *)[i].size = screenSize;
        }
#else
#line 669
        if (g_frontendArchiveResident != 0) {
#line 670
            g_frontendResourceState.ScreenOriginal = Cache_AllocateMemory(g_frontendResourceState.Header.ScreenTableLen);
#line 671
            XPlus_FillBytes(g_frontendResourceState.ScreenOriginal, 0, g_frontendResourceState.Header.ScreenTableLen);
#line 672
        }
        XStdio_SeekStream(res->In, g_frontendResourceState.Header.ScreenTable, 0);
#line 674
        XStdio_ReadStream(g_frontendResourceState.Screen, g_frontendResourceState.Header.ScreenTableLen, 1, res->In);
#endif
#line 675
        for (i = 0; i < g_frontendResourceState.NScreens; i++) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_frontendResourceState.Screen, ArchiveMapEntry *)[i].data = 0;
#else
#line 676
            g_frontendResourceState.Screen[i].data = 0;
#endif
#line 677
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_frontendResourceState.RefCount, Cache_AllocateMemory(g_frontendResourceState.NScreens * sizeof(s16)));
#else
#line 678
        g_frontendResourceState.RefCount = Cache_AllocateMemory(g_frontendResourceState.NScreens * sizeof(s16));
#endif
#line 679
#if __SIZEOF_POINTER__ > 4
        XPlus_FillBytes(GUEST_GET(g_frontendResourceState.RefCount, void *), 0, g_frontendResourceState.NScreens * sizeof(s16));
#else
#line 679
        XPlus_FillBytes(g_frontendResourceState.RefCount, 0, g_frontendResourceState.NScreens * sizeof(s16));
#endif
#line 680
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_frontendResourceState.ScreenFlags, Cache_AllocateMemory(g_frontendResourceState.NScreens * sizeof(s16)));
#else
#line 680
        g_frontendResourceState.ScreenFlags = Cache_AllocateMemory(g_frontendResourceState.NScreens * sizeof(s16));
#endif
#line 681
#if __SIZEOF_POINTER__ > 4
        XPlus_FillBytes(GUEST_GET(g_frontendResourceState.ScreenFlags, void *), 0, g_frontendResourceState.NScreens * sizeof(s16));
#else
#line 681
        XPlus_FillBytes(g_frontendResourceState.ScreenFlags, 0, g_frontendResourceState.NScreens * sizeof(s16));
#endif
#line 682
    }
    if (g_frontendResourceState.Header.FontTableLen > 0) {
        /* The block is taken and filled on both builds so every guest heap block and its stale words match 32 bit. */
        clutOffsets = Cache_AllocateMemory(g_frontendResourceState.Header.FontClutTableLen);
        XStdio_SeekStream(res->In, g_frontendResourceState.Header.FontClutTable, 0);
        XStdio_ReadStream(clutOffsets, g_frontendResourceState.Header.FontClutTableLen, 1, res->In);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_frontendResourceState.FontTable, Cache_AllocateMemory(g_frontendResourceState.Header.FontTableLen));
#else
#line 687
        g_frontendResourceState.FontTable = Cache_AllocateMemory(g_frontendResourceState.Header.FontTableLen);
#endif
#line 688
        XStdio_SeekStream(res->In, g_frontendResourceState.Header.FontTable, 0);
#if __SIZEOF_POINTER__ > 4
        XStdio_ReadStream(GUEST_GET(g_frontendResourceState.FontTable, void *), g_frontendResourceState.Header.FontTableLen, 1, res->In);
#else
#line 689
        XStdio_ReadStream(g_frontendResourceState.FontTable, g_frontendResourceState.Header.FontTableLen, 1, res->In);
#endif
#line 690
        g_frontendResourceState.NFonts = g_frontendResourceState.Header.FontTableLen / sizeof(ArchiveFontRecord);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_frontendResourceState.Font, Cache_AllocateMemory(g_frontendResourceState.NFonts * sizeof(_sm_font)));
#else
#line 691
        g_frontendResourceState.Font = Cache_AllocateMemory(g_frontendResourceState.NFonts * sizeof(_sm_font));
#endif
#line 692
#if __SIZEOF_POINTER__ > 4
        XPlus_FillBytes(GUEST_GET(g_frontendResourceState.Font, void *), 0, g_frontendResourceState.NFonts * sizeof(_sm_font));
#else
#line 692
        XPlus_FillBytes(g_frontendResourceState.Font, 0, g_frontendResourceState.NFonts * sizeof(_sm_font));
#endif
#line 693
        for (i = 0; i < g_frontendResourceState.NFonts; i++) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(g_frontendResourceState.Font, _sm_font *)[i].TableEntry, &GUEST_GET(g_frontendResourceState.FontTable, ArchiveFontRecord *)[i]);
#else
#line 694
            g_frontendResourceState.Font[i].TableEntry = &g_frontendResourceState.FontTable[i];
#endif
#line 695
        }
        clut = 0;
        for (n = 0; n < g_frontendResourceState.NFonts; n++) {
#if __SIZEOF_POINTER__ > 4
            entry = GUEST_GET(GUEST_GET(g_frontendResourceState.Font, _sm_font *)[n].TableEntry, ArchiveFontRecord *);
#else
#line 698
            entry = g_frontendResourceState.Font[n].TableEntry;
#endif
#line 699
#if __SIZEOF_POINTER__ > 4
            font = &GUEST_GET(g_frontendResourceState.Font, _sm_font *)[n];
#else
#line 699
            font = &g_frontendResourceState.Font[n];
#endif
#line 700
#if __SIZEOF_POINTER__ > 4
            n64c_ui_font_glyphs(n, (u8 *)font->CharInfo);
#else
            XStdio_SeekStream(res->In, g_frontendResourceState.Header.FontData + entry->glyphTableOffset, 0);
            XStdio_ReadStream(font->CharInfo, 8, 96, res->In);
#endif
#if RAGE_NATIVE_SETTINGS
            /* Keep both disabled styles cached so switching the setting never recolors a live glyph. */
            archivePasses = entry->bitmapCount;
            if (archivePasses > 0) {
                entry->bitmapCount += 2;
            }
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(font->Char, Cache_AllocateMemory(entry->bitmapCount * sizeof(N64cGuestPtr)));
#else
#line 709
            font->Char = Cache_AllocateMemory(entry->bitmapCount * sizeof(t_char *));
#endif
#line 710
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(GUEST_GET(font->Char, N64cGuestPtr *)[0], Cache_AllocateMemory(entry->bitmapCount * 96 * sizeof(t_char)));
#else
#line 710
            font->Char[0] = Cache_AllocateMemory(entry->bitmapCount * 96 * sizeof(t_char));
#endif
#line 711
#if __SIZEOF_POINTER__ > 4
            XPlus_FillBytes(GUEST_GET(GUEST_GET(font->Char, N64cGuestPtr *)[0], t_char *), 0, entry->bitmapCount * 96 * sizeof(t_char));
#else
#line 711
            XPlus_FillBytes(font->Char[0], 0, entry->bitmapCount * 96 * sizeof(t_char));
#endif
#line 712
            for (j = 0; j < entry->bitmapCount; j++) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(font->Char, N64cGuestPtr *)[j], GUEST_GET(GUEST_GET(font->Char, N64cGuestPtr *)[0], t_char *) + j * 96);
#else
#line 713
                font->Char[j] = font->Char[0] + j * 96;
#endif
#line 714
            }
            if (entry->bitmapCount > 0) {
                stride = (entry->glyphWidth * 2 + 7) & ~7;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(font->Clut, Cache_AllocateMemory(entry->bitmapCount * sizeof(N64cGuestPtr)));
#else
#line 717
                font->Clut = Cache_AllocateMemory(entry->bitmapCount * sizeof(t_char *));
#endif
#line 718
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(font->Clut, N64cGuestPtr *)[0], Cache_AllocateMemory(entry->bitmapCount * stride));
#else
#line 718
                font->Clut[0] = Cache_AllocateMemory(entry->bitmapCount * stride);
#endif
#line 719
#if __SIZEOF_POINTER__ > 4
                {
                    /* the font's palettes as the descriptor holds them: the archive's own bitmapCount of them */
                    s32 descriptorStride, descriptorCount;
                    const u8 *palettes = n64c_ui_font_clut(n, &descriptorStride, &descriptorCount);
                    if (palettes && descriptorStride == stride) {
                        XPlus_CopyBytes(GUEST_GET(GUEST_GET(font->Clut, N64cGuestPtr *)[0], u8 *), palettes,
                                        descriptorCount * descriptorStride);
                    }
                }
#else
                XStdio_SeekStream(res->In, g_frontendResourceState.Header.CharData + clutOffsets[clut], 0);
#endif
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
#else
                XStdio_ReadStream(font->Clut[0], archivePasses * stride, 1, res->In);
#endif
#else
#if __SIZEOF_POINTER__ > 4
#else
#line 723
                XStdio_ReadStream(font->Clut[0], entry->bitmapCount * stride, 1, res->In);
#endif
#line 724
#endif
                for (j = 0; j < entry->bitmapCount; j++) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(GUEST_GET(font->Clut, N64cGuestPtr *)[j], GUEST_GET(GUEST_GET(font->Clut, N64cGuestPtr *)[0], u8 *) + j * stride);
#else
#line 726
                    font->Clut[j] = font->Clut[0] + j * stride;
#endif
#line 727
                }
                if (n < 0) {
                    stride = 0;
                }
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
                Node_BuildDisabledGlyphPalette(GUEST_GET(GUEST_GET(font->Clut, N64cGuestPtr *)[archivePasses], u8 *), GUEST_GET(GUEST_GET(font->Clut, N64cGuestPtr *)[0], u8 *), archivePasses,
                                               stride, entry->glyphWidth, 0);
                Node_BuildDisabledGlyphPalette(GUEST_GET(GUEST_GET(font->Clut, N64cGuestPtr *)[archivePasses + 1], u8 *), GUEST_GET(GUEST_GET(font->Clut, N64cGuestPtr *)[0], u8 *), archivePasses,
                                               stride, entry->glyphWidth, 1);
#else
                Node_BuildDisabledGlyphPalette(font->Clut[archivePasses], font->Clut[0], archivePasses,
                                               stride, entry->glyphWidth, 0);
                Node_BuildDisabledGlyphPalette(font->Clut[archivePasses + 1], font->Clut[0], archivePasses,
                                               stride, entry->glyphWidth, 1);
#endif
                clut += archivePasses;
#else
                clut += entry->bitmapCount;
#endif
            }
        }
        Cache_FreeMemory(clutOffsets);
#if __SIZEOF_POINTER__ > 4
        (void)clut; /* the palette blocks come from the descriptors in font order */
#endif
    } else {
        g_frontendResourceState.NFonts = 0;
    }
    g_frontendResourceState.Init = 1;
    XPlus_CopyString(g_frontendResourceState.Name, name);
    g_frontendResourceState.NeverFreeResources = 0;
    XStdio_CloseStream();
    g_frontendResourceState.In = 0;
}
