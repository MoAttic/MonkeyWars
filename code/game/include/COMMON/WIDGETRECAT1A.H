#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_WIDGETRECAT1A_H
#define COMMON_WIDGETRECAT1A_H
#include "TYPES.H"
#include "COMMON/LONE/G_TEXTVERTICALOFFSET.H"
#include "COMMON/LONE/G_TEXTLINEHEIGHT.H"
#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
struct WidgetPointHitView;
struct WidgetPointHitView {
    char pad0[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 13
    struct WidgetPointHitView *next;
#endif
#line 14
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr child;
#else
#line 14
    struct WidgetPointHitView *child;
#endif
#line 15
    s16 id;
    u16 selector;
    char pad10[4];
    s16 x;
    s16 y;
    s16 width;
    s16 height;
};


struct Widget;

struct WidgetTreePositionView;
typedef struct WidgetTreePositionView WidgetTreePositionView;

struct WidgetTreePositionView;
struct WidgetTreePositionView {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr parent;
#else
#line 32
    struct WidgetTreePositionView *parent;
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 33
    struct WidgetTreePositionView *next;
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr child;
#else
#line 34
    struct WidgetTreePositionView *child;
#endif
#line 35
    char padC[2];
    u16 type;
    char pad10[0x1C];
};


struct t_dldc;
typedef struct t_dldc sm_dldc;

extern int g_widgetTextBatchMode;

struct NodeFrontendReplaceWidgetLinks;
struct NodeFrontendReplaceWidgetLinks {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr parent;
#else
#line 48
    struct NodeFrontendReplaceWidgetLinks *parent;
#endif
#line 49
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr nextSibling;
#else
#line 49
    struct NodeFrontendReplaceWidgetLinks *nextSibling;
#endif
#line 50
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr firstChild;
#else
#line 50
    struct NodeFrontendReplaceWidgetLinks *firstChild;
#endif
#line 51
};


struct WidgetNode;
struct WidgetNode {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 56
    struct WidgetNode *next;
#endif
#line 57
    char pad4[0xC - 4];
    s16 resource; /* +0x0C: selected resource identifier */
    char padE[0x12 - 0xE];
    unsigned short flags;
    s16 x; /* +0x14: widget position */
    s16 y; /* +0x16 */
};

struct WidgetNode;

struct WidgetNode;


struct WidgetReferenceNodeView;
typedef struct WidgetReferenceNodeView WidgetReferenceNodeView;

struct WidgetFrontendDrawImageWidget;
struct WidgetFrontendDrawImageWidget {
    char pad0[0x12];
    u16 flags;
    char pad14[0x18];
    s32 image;
};

struct WidgetFrontendDrawImageWidget;
typedef struct WidgetFrontendDrawImageWidget WidgetFrontendDrawImageWidget;

struct Widget;

struct Widget;

struct Tree;

struct BatchRec;
typedef struct BatchRec BatchRec;

struct WidgetNode;

struct NodeFrontendReplaceWidgetLinks;
typedef struct NodeFrontendReplaceWidgetLinks NodeFrontendReplaceWidgetLinks;

struct WidgetLayout;
struct WidgetLayout {
    char pad0[0x10];
    u8 alpha;
    char pad11;
    u16 flags;
    s16 x, y;
    s16 width, height;
    s16 offsetX, offsetY;
    f32 scaleX, scaleY;
    s32 reservedWord;
    u32 colors[4];
};

struct MenuWidget;

struct Tree;
struct Tree {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr parent;
#else
#line 116
    struct Tree *parent;
#endif
#line 117
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 117
    struct Tree *next;
#endif
#line 118
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr child;
#else
#line 118
    struct Tree *child;
#endif
#line 119
    short id;
    char pad0E[0x6];
    short reservedHalfwordFirst;
    short reservedHalfwordSecond;
};
typedef struct Tree Tree;

struct DrawArgsFrontendDrawVisibleWidgetClipped;
struct DrawArgsFrontendDrawVisibleWidgetClipped {
    s32 x;
    s32 y;
    s32 flags;
    f32 scaleX;
    f32 scaleY;
    s32 v[5];
};

struct WidgetAncestorOffsetView;
struct WidgetAncestorOffsetView {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 138
    struct WidgetAncestorOffsetView *next;
#endif
#line 139
    char pad4[0x14 - 4];
    s16 x;
    s16 y;
};

struct WidgetAncestorOffsetView;

struct t_dldc;
struct t_dldc {
    s32 x;
    s32 y;
    s32 flags;
    f32 XScale;
    f32 YScale;
    u8 alpha;
    u8 pad15[3];
    struct CacheResourceBlockView Rgn;
};

struct WidgetNode;

struct Pair14;

struct WidgetFrontendUpdateSliderGeometry;
struct WidgetFrontendUpdateSliderGeometry {
    char pad0[0x14];
    s16 x;
    s16 y;
    s16 width;
    s16 height;
};
struct Slider;
struct WidgetFrontendUpdateSliderGeometry;
struct Slider {
    char pad0[0xC];
    s16 parentId;
    char padE[0x36];
    s32 min;
    s32 max;
    s32 step;
    s32 value;
    s32 left;
    s32 top;
    s32 right;
    s32 bottom;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr thumb;
#else
#line 184
    struct WidgetFrontendUpdateSliderGeometry *thumb;
#endif
#line 185
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr fill;
#else
#line 185
    struct WidgetFrontendUpdateSliderGeometry *fill;
#endif
#line 186
    s32 flags;
};

struct Slider;
typedef struct Slider Slider;


struct WidgetLayout;
typedef struct WidgetLayout WidgetLayout;

struct WidgetReferenceNodeView;
struct WidgetReferenceNodeView {
    char pad0[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr left;
#else
#line 199
    struct WidgetReferenceNodeView *left;
#endif
#line 200
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr right;
#else
#line 200
    struct WidgetReferenceNodeView *right;
#endif
#line 201
    char padC[2];
    u16 kind;
    char pad10[2];
    u16 flags;
    char pad14[0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ref2C;
#else
#line 206
    void *ref2C;
#endif
#line 207
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ref30;
#else
#line 207
    void *ref30;
#endif
#line 208
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ref34;
#else
#line 208
    void *ref34;
#endif
#line 209
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ref38;
#else
#line 209
    void *ref38;
#endif
#line 210
    char pad3C[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ref44;
#else
#line 211
    void *ref44;
#endif
#line 212
};

struct DrawArgsFrontendDrawVisibleWidgetClipped;
typedef struct DrawArgsFrontendDrawVisibleWidgetClipped DrawArgsFrontendDrawVisibleWidgetClipped;

struct WidgetPointHitView;
typedef struct WidgetPointHitView WidgetPointHitView;


extern int g_textBatchFontId;






struct MenuWidget;

struct BatchRec;
struct CacheResourceBlockView;
struct TextSprite;
struct BatchRec {
    struct CacheResourceBlockView area;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cursor;
#else
#line 235
    struct TextSprite *cursor;
#endif
#line 236
    s32 count;
};

char *Node_GetStringByIndex(s32);
s32 Node_CompareRecordShortValuesRomEntry(char *, char *);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_WIDGETRECAT1A_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_WIDGETRECAT1A_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
