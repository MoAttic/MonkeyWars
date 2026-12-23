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

struct Widget;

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





struct Widget;

struct Widget;

struct BatchRec;
typedef struct BatchRec BatchRec;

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
    struct WidgetBoundsRect Rgn;
};

struct WidgetLayout;
typedef struct WidgetLayout WidgetLayout;


typedef struct t_dldc DrawArgsFrontendDrawVisibleWidgetClipped;


extern int g_textBatchFontId;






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
#if defined(__has_include)
#endif
#endif
