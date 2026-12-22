#include "PORT/STORAGE_VIEW.H"
#include "PORT/PTR_OPS.H"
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
    void *default_handler;
#line 52
    void *override_handler;
#line 53
    void *draw_handler;
#line 54
    s32 flags;
};


extern void Menu_SetKindEventHandler(s32 id, s32 mode, MenuElementHandler handler);


extern int g_dispatchingScreenOwner;

struct MenuObjectContextEntry;
struct MenuObjectContextEntry {
    s32 id;
    void *object;
#line 67
    void *context;
};
struct MenuObjectContextEntry;

extern void Menu_DestroyScreenManager(void);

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

struct Screen;
struct Widget;
struct Screen {
    char pad0[8];
    void *focus;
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

extern void Menu_SetKindHandlerFlags(s32 kind, s32 flags);


extern void Menu_DrawScreenStack(void);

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
    char pad51C[0x4];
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



/* Callable low-address aliases of the native code providers. The cartridge
 * registers these entry addresses, not overlay file ranges or data objects. */
/* ENG_DispatchNumericWidgetEvent_Address: ENG_DispatchNumericWidgetEvent */
struct Tree;
extern s32 ENG_DispatchNumericWidgetEvent(struct Tree *, s32, s32, s32, s32);
/* ENG_DrawNumericWidgetChildren_Address: ENG_DrawNumericWidgetChildren */
extern void ENG_DrawNumericWidgetChildren();
/* Menu_KindNineDrawHandlerAddress: second return stub in Menu_ReturnStubPairGerman (+8) */
extern s32 Frontend_ReturnZeroCallback();
/* Menu_KindNineEventHandlerAddress: Menu_DrawClippedWidgetSiblings */
extern void Frontend_DrawChildListWithClip();
/* Menu_KindElevenDrawHandlerAddress: Node_DispatchTypedWidgetEvent */
extern s32 Node_DispatchTypedWidgetEvent(void *element, s32 event, s32 source, s32 parameter, s32 value);
/* Menu_KindElevenEventHandlerAddress: Node_DrawGridListCells */
extern void Node_DrawGridListCells();
/* g_SmpFrameAnim_DispatchEventAddress: SmpFrameAnim_DispatchEvent */
extern s32 SmpFrameAnim_DispatchEvent(void *, s32, s32, s32, s32);
/* g_SmpFrameAnim_IgnoreEventAddress: SmpFrameAnim_IgnoreEvent */
extern void SmpFrameAnim_IgnoreEvent();
/* g_SmpFlicker_DispatchEventAddress: SmpFlicker_DispatchEvent */
extern s32 SmpFlicker_DispatchEvent(void *, s32, s32, s32, s32);
/* g_SmpFlicker_IgnoreEventAddress: SmpFlicker_IgnoreEvent */
extern void SmpFlicker_IgnoreEvent();
/* g_SmpSlider_DispatchTransitionEventAddress: SmpSlider_DispatchTransitionEvent */
extern s32 SmpSlider_DispatchTransitionEvent(void *, s32, s32, s32, s32);
/* g_SmpSlider_IgnoreFormattedMessageAddress: SmpSlider_IgnoreFormattedMessage */
extern void SmpSlider_IgnoreFormattedMessage(void *, const char *, ...);
/* g_SmpSlider_DispatchSliderEventAddress: SmpSlider_DispatchSliderEvent */
extern s32 SmpSlider_DispatchSliderEvent(void *, s32, s32, s32, s32);
/* g_SmpSlider_DrawSliderWidgetAddress: SmpSlider_DrawSliderWidget_Integerstate530 */
extern void SmpSlider_DrawSliderWidget();
/* g_SmpButton_DispatchListEventAddress: SmpButton_DispatchListEvent */
extern s32 SmpButton_DispatchListEvent(void *, s32, s32, s32, s32);
/* g_SmpButton_DrawListWidgetAddress: SmpButton_DrawListWidget_Integerstate530 */
extern void SmpButton_DrawListWidget();
/* g_SmpButton_DispatchButtonEventAddress: SmpButton_DispatchButtonEvent */
extern s32 SmpButton_DispatchButtonEvent(void *, s32, s32, s32, s32);
/* g_SmpButton_DrawButtonWidgetAddress: SmpButton_DrawButtonWidget_Integerstate530 */
extern void SmpButton_DrawButtonWidget();
/* g_SmpOverlay_DispatchSlotEventAddress: SmpOverlay_DispatchSlotEvent */
extern s32 SmpOverlay_DispatchSlotEvent(void *, s32, s32, s32, s32);
/* g_SmpOverlay_DrawOverlayWidgetAddress: SmpOverlay_DrawOverlayWidget_FrontendOpenresourcearchive */
extern void SmpOverlay_DrawOverlayWidget();

extern s32 GetMenuScreenOwner(void);
#if defined(__has_include)
#endif
#endif
