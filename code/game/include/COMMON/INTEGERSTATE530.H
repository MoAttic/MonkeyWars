#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_INTEGERSTATE530_H
#define COMMON_INTEGERSTATE530_H
#include "TYPES.H"
#include "COMMON/CALLBACK.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"



typedef s32 (*MenuElementHandler)(void *element, s32 event, s32 eventPayload, s32 eventValue, s32 eventExtra);

struct Element;
struct ScreenEventTreeNode;


struct ScreenManager;
typedef struct ScreenManager ScreenManager;




struct Element;
typedef struct Element Element;




/* Draw providers use several existing aggregate declarations. Registration
 * stores these functions; this type does not prescribe a call signature. */
typedef void (*MenuDrawHandler)();

struct MenuHandlerEntry {
    s32 id;
    void *default_handler;
#line 52
    void *override_handler;
#line 53
    void *draw_handler;
#line 54
    s32 flags;
};


extern int g_dispatchingScreenOwner;

struct MenuObjectContextEntry;
struct MenuObjectContextEntry {
    s32 id;
    void *object;
#line 67
    void *context;
};
struct MenuObjectContextEntry;

struct Widget;
struct Widget {
    void *parent;
#line 76
    void *next;
#line 77
    void *child;
#line 78
    s16 id;
    u16 kind;
    u16 reservedHalfword10;
    u16 flags;
    s16 x, y, width, height;
    s16 offsetX, offsetY;
    f32 scaleX, scaleY;
    s32 scaled;
    void *links[4];
#line 87
};

struct Widget;

extern int g_screenDrawWidth;



extern double g_menuTimeTickScale;


struct ScreenManager;



struct ScreenManager;

extern int g_screenDrawHeight;


struct ScreenManager;

extern double g_screenManagerFrameScale;

extern float g_menuDefaultEventWord;


struct ObjRecAt40V1;


struct MenuDrawEventArgs;



struct Element;
struct EntrySmosSetFocusedElement;
struct EntrySmosSetFocusedElement {
    void *primary;
#line 142
    s32 owner;
    void *focus;
#line 144
    StreamBuffer data;
};
typedef struct EntrySmosSetFocusedElement ScreenEntry;
struct EntrySmosSetFocusedElement;
struct ScreenManager;



extern int g_menuElementLoadPeak;

struct ScreenManager;
struct ScreenManager {
    void *callback;
#line 162
    s32 current;
    s32 lowIndex;
    void *screens;
#line 165
    void *callback2;
#line 166
    s32 limit;
    s32 screenCount;
    struct MenuHandlerEntry handlers[64];
    s32 handled;
    s32 frames;
    s32 focus;
    s32 paging;
    s32 screenChangePending;
    s32 eventArgument0;
    s32 eventArgument1;
    void *cache;
#line 178
    s32 cacheCount;
};
/* manual-region: screen-manager-word */
extern ScreenManager *g_screenManager;
#line 181

struct MenuDrawEventArgs;
typedef struct MenuDrawEventArgs MenuDrawEventArgs;


struct Widget;
typedef struct Widget Widget;

#if defined(__has_include)
#endif
#endif
