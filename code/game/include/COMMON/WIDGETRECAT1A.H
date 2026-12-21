#include "PORT/PTR_OPS.H"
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
    void *next;
#line 14
    void *child;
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
    void *parent;
#line 33
    void *next;
#line 34
    void *child;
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
    void *parent;
#line 49
    void *nextSibling;
#line 50
    void *firstChild;
#line 51
};


struct WidgetNode;
struct WidgetNode {
    void *next;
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
    void *parent, *sibling, *child;
    s16 id;
    u16 kind, alphaAndPadding, flags;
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
    void *parent, *sibling, *child;
    s16 id;
    u16 kind;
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
    void *parent;
#line 117
    void *next;
#line 118
    void *child;
#line 119
    short id;
    char pad0E[0x6];
    short reservedHalfwordFirst;
    short reservedHalfwordSecond;
};
typedef struct Tree Tree;


struct WidgetAncestorOffsetView;
struct WidgetAncestorOffsetView {
    void *next;
#line 139
    char pad4[0x14 - 4];
    s16 x;
    s16 y;
};

struct WidgetAncestorOffsetView;

struct t_dldc;
struct WidgetBoundsRect {
    int first;
    int second;
    int third;
    int fourth;
};

struct t_dldc {
    s32 x;
    s32 y;
    s32 flags;
    f32 XScale;
    f32 YScale;
    u8 alpha;
    u8 pad15[3];
    struct WidgetBoundsRect Rgn;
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
    void *thumb;
#line 185
    void *fill;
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
    void *left;
#line 200
    void *right;
#line 201
    char padC[2];
    u16 kind;
    char pad10[2];
    u16 flags;
    char pad14[0x18];
    void *ref2C;
#line 207
    void *ref30;
#line 208
    void *ref34;
#line 209
    void *ref38;
#line 210
    char pad3C[8];
    void *ref44;
#line 212
};

typedef struct t_dldc DrawArgsFrontendDrawVisibleWidgetClipped;

struct WidgetPointHitView;
typedef struct WidgetPointHitView WidgetPointHitView;


extern int g_textBatchFontId;






struct MenuWidget;

struct BatchRec;
struct CacheResourceBlockView;
struct TextSprite;
struct BatchRec {
    struct CacheResourceBlockView area;
    void *cursor;
#line 236
    s32 count;
};

char *Node_GetStringByIndex(s32);
struct Field_u16_14;
int Node_CompareRecordShortValues(struct Field_u16_14 *, struct Field_u16_14 *);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
