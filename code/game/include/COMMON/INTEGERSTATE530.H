#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_INTEGERSTATE530_H
#define COMMON_INTEGERSTATE530_H
#include "TYPES.H"
#include "COMMON/CALLBACK.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"



extern void Menu_ReturnToPreviousScreen(void);


typedef s32 (*MenuElementHandler)(void *element, s32 event, s32 eventPayload, s32 eventValue, s32 eventExtra);

struct Element;
struct ScreenEventTreeNode;
struct Element {
    char pad0[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr left;
#else
#line 20
    struct ScreenEventTreeNode *left; /* 0x4 */
#endif
#line 21
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr right;
#else
#line 21
    struct ScreenEventTreeNode *right; /* 0x8 */
#endif
#line 22
    s16 id;
    u16 kind;
    u16 reservedHalfword10;
    u16 flags;
    u8 unobserved14[0x3C - 0x14];
    s32 linked_id;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handler;
#else
#line 28
    MenuElementHandler handler;
#endif
#line 29
};

struct ScreenManager;
typedef struct ScreenManager ScreenManager;




struct Element;
typedef struct Element Element;




extern void Menu_PopScreen(void);

/* Draw providers use several existing aggregate declarations. Registration
 * stores these functions; this type does not prescribe a call signature. */
typedef void (*MenuDrawHandler)();

struct MenuHandlerEntry {
    s32 id;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr default_handler;
#else
#line 51
    MenuElementHandler default_handler;
#endif
#line 52
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr override_handler;
#else
#line 52
    MenuElementHandler override_handler;
#endif
#line 53
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr draw_handler;
#else
#line 53
    MenuDrawHandler draw_handler;
#endif
#line 54
    s32 flags;
};


extern void Menu_SetKindEventHandler(s32 id, s32 mode, MenuElementHandler handler);


extern int g_dispatchingScreenOwner;

struct MenuObjectContextEntry;
struct MenuObjectContextEntry {
    s32 id;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr object;
#else
#line 66
    struct Element *object;
#endif
#line 67
    s32 context;
};
struct MenuObjectContextEntry;

extern void Menu_DestroyScreenManager(void);

struct Widget;
struct Widget {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr parent;
#else
#line 75
    struct Widget *parent;
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 76
    struct Widget *next;
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr child;
#else
#line 77
    struct Widget *child;
#endif
#line 78
    s16 id;
    u16 kind;
    u16 reservedHalfword10;
    u16 flags;
    s16 x, y, width, height;
    s16 offsetX, offsetY;
    f32 scaleX, scaleY;
    s32 scaled;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr links[4];
#else
#line 86
    struct Widget *links[4];
#endif
#line 87
};

struct Screen;
struct Widget;
struct Screen {
    char pad0[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr focus;
#else
#line 93
    struct Widget *focus;
#endif
#line 94
    char padC[0x1C - 0xC];
};
struct Screen;

extern int g_screenDrawWidth;



extern double g_menuTimeTickScale;


struct ScreenManager;



struct ScreenManager;

extern s32 Menu_InvokeKindEventHandler(void *widget, s32 event, s32 itemId, s32 value, s32 context);

extern unsigned int Menu_GetScreenStackDepth(void);

extern int g_screenDrawHeight;



extern void Menu_SetPagingEnabled(s32 enabled);

struct ScreenManager;

extern double g_screenManagerFrameScale;

extern float g_menuDefaultEventWord;


struct ObjRecAt40V1;


extern MenuElementHandler FindKindHandler(s32 kind);

struct MenuDrawEventArgs;

extern unsigned int s_smackFormat[4];
#define s_smackFormat STORAGE_VIEW(s_smackFormat, int)


struct Element;
struct EntrySmosSetFocusedElement;
struct EntrySmosSetFocusedElement {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr primary;
#else
#line 141
    struct Element *primary;
#endif
#line 142
    s32 owner;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr focus;
#else
#line 143
    struct Element *focus;
#endif
#line 144
    StreamBuffer data;
};
typedef struct EntrySmosSetFocusedElement ScreenEntry;
struct EntrySmosSetFocusedElement;
struct ScreenManager;



extern int g_menuElementLoadPeak;

extern void Menu_SetKindHandlerFlags(s32 kind, s32 flags);


extern void Menu_DrawScreenStack(void);

struct ScreenManager;
struct ScreenManager {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callback;
#else
#line 161
    s32 (*callback)(s32 event, s32, s32, s32);
#endif
#line 162
    s32 current;
    s32 lowIndex;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr screens;
#else
#line 164
    ScreenEntry *screens;
#endif
#line 165
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callback2;
#else
#line 165
    s32 (*callback2)(s32);
#endif
#line 166
    s32 limit;
    s32 screenCount;
    struct MenuHandlerEntry handlers[64];
    char pad51C[0x4];
    s32 handled;
    s32 frames;
    s32 focus;
    s32 paging;
    s32 screenChangePending;
    s32 eventArgument0;
    s32 eventArgument1;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cache;
#else
#line 177
    struct MenuObjectContextEntry *cache;
#endif
#line 178
    s32 cacheCount;
};
#if __SIZEOF_POINTER__ > 4
/* manual-region: screen-manager-word */
/* The guest keeps the screen manager as a 32 bit word that the frame glue reads (code/sys/sys_sched_glue.c). The
 * symbol is that word, and the pointer is its checked conversion. Set it through g_screenManagerWord. */
extern u32 g_screenManagerWord __asm__("g_screenManager");
#define g_screenManager GUEST_PTR(g_screenManagerWord, ScreenManager *)
#else
#line 180
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_screenManager;
#else
#line 298
extern ScreenManager *g_screenManager;
#endif
#endif
#line 181

struct MenuDrawEventArgs;
typedef struct MenuDrawEventArgs MenuDrawEventArgs;


struct Widget;
typedef struct Widget Widget;



/* Callable low-address aliases of the native code providers. The cartridge
 * registers these entry addresses, not overlay file ranges or data objects. */
/* N64Eng_DispatchNumericWidgetEvent_Address: N64Eng_DispatchNumericWidgetEvent */
extern s32 N64Eng_DispatchNumericWidgetEvent_Address(void *, s32, s32, s32, s32);
/* N64Eng_DrawNumericWidgetChildren_Address: N64Eng_DrawNumericWidgetChildren */
extern void N64Eng_DrawNumericWidgetChildren_Address();
/* Menu_KindNineDrawHandlerAddress: second return stub in Menu_ReturnStubPairGerman (+8) */
extern s32 Menu_KindNineDrawHandlerAddress(void *, s32, s32, s32, s32);
/* Menu_KindNineEventHandlerAddress: Menu_DrawClippedWidgetSiblings */
extern void Menu_KindNineEventHandlerAddress();
/* Menu_KindElevenDrawHandlerAddress: Node_DispatchTypedWidgetEvent */
extern s32 Menu_KindElevenDrawHandlerAddress(void *, s32, s32, s32, s32);
/* Menu_KindElevenEventHandlerAddress: Node_DrawGridListCells */
extern void Menu_KindElevenEventHandlerAddress();
/* g_SmpFrameAnim_DispatchEventAddress: SmpFrameAnim_DispatchEvent */
extern s32 g_SmpFrameAnim_DispatchEventAddress(void *, s32, s32, s32, s32);
/* g_SmpFrameAnim_IgnoreEventAddress: SmpFrameAnim_IgnoreEvent */
extern void g_SmpFrameAnim_IgnoreEventAddress();
/* g_SmpFlicker_DispatchEventAddress: SmpFlicker_DispatchEvent */
extern s32 g_SmpFlicker_DispatchEventAddress(void *, s32, s32, s32, s32);
/* g_SmpFlicker_IgnoreEventAddress: SmpFlicker_IgnoreEvent */
extern void g_SmpFlicker_IgnoreEventAddress();
/* g_SmpSlider_DispatchTransitionEventAddress: SmpSlider_DispatchTransitionEvent */
extern s32 g_SmpSlider_DispatchTransitionEventAddress(void *, s32, s32, s32, s32);
/* g_SmpSlider_IgnoreFormattedMessageAddress: SmpSlider_IgnoreFormattedMessage */
extern void g_SmpSlider_IgnoreFormattedMessageAddress();
/* g_SmpSlider_DispatchSliderEventAddress: SmpSlider_DispatchSliderEvent */
extern s32 g_SmpSlider_DispatchSliderEventAddress(void *, s32, s32, s32, s32);
/* g_SmpSlider_DrawSliderWidgetAddress: SmpSlider_DrawSliderWidget_Integerstate530 */
extern void g_SmpSlider_DrawSliderWidgetAddress();
/* g_SmpButton_DispatchListEventAddress: SmpButton_DispatchListEvent */
extern s32 g_SmpButton_DispatchListEventAddress(void *, s32, s32, s32, s32);
/* g_SmpButton_DrawListWidgetAddress: SmpButton_DrawListWidget_Integerstate530 */
extern void g_SmpButton_DrawListWidgetAddress();
/* g_SmpButton_DispatchButtonEventAddress: SmpButton_DispatchButtonEvent */
extern s32 g_SmpButton_DispatchButtonEventAddress(void *, s32, s32, s32, s32);
/* g_SmpButton_DrawButtonWidgetAddress: SmpButton_DrawButtonWidget_Integerstate530 */
extern void g_SmpButton_DrawButtonWidgetAddress();
/* g_SmpOverlay_DispatchSlotEventAddress: SmpOverlay_DispatchSlotEvent */
extern s32 g_SmpOverlay_DispatchSlotEventAddress(void *, s32, s32, s32, s32);
/* g_SmpOverlay_DrawOverlayWidgetAddress: SmpOverlay_DrawOverlayWidget_FrontendOpenresourcearchive */
extern void g_SmpOverlay_DrawOverlayWidgetAddress();

extern s32 GetMenuScreenOwner(void);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_INTEGERSTATE530_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_INTEGERSTATE530_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
