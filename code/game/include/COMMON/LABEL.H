#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_LABEL_H
#define COMMON_LABEL_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OBJECTRECAT28.H"
struct Label;
typedef struct Label Label;





struct MenuFrontendRefreshUnlockedFocusLabel;
typedef struct MenuFrontendRefreshUnlockedFocusLabel MenuFrontendRefreshUnlockedFocusLabel;

struct PreviewPositionView;
struct PreviewPositionView {
    char pad[0x480];
    CVector3 position;
};

struct ProfileStatisticsScreen;
typedef struct ProfileStatisticsScreen ProfileStatisticsScreen;

extern void Focus_RefreshUnlockedFocusLabel(void);

extern void Focus_RefreshProfileStatistics(void);

struct Object49C;
struct Object49C {
    char pad[0x49C];
    s32 value;
};

struct PreviewFacingView;
struct PreviewFacingView {
    char pad[0x48C];
    CVector3 facing;
};

struct PreviewFacingView;
typedef struct PreviewFacingView PreviewFacingView;



struct FrontendPanelTransitionView;
typedef struct FrontendPanelTransitionView FrontendPanelTransitionView;

struct PreviewPositionView;
typedef struct PreviewPositionView PreviewPositionView;





struct PreviewAngleView;
struct PreviewAngleView {
    char pad[0x498];
    s32 angle;
};




struct PreviewAngleView;
typedef struct PreviewAngleView PreviewAngleView;



struct NodeFrontendAnimateSlotSelectionMenu;
typedef struct NodeFrontendAnimateSlotSelectionMenu NodeFrontendAnimateSlotSelectionMenu;

struct FrontendPreviewMenuView;
struct FrontendPreviewMenuView {
    char pad0[8];
    char model[1];
};

struct ProfileStatisticsScreen;
struct ProfileStatisticsScreen {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handle;
#else
#line 84
    void *handle;
#endif
#line 85
    char pad4[0x10C - 4];
    s32 index;
    char kills[50];
    char wins[50];
    char deaths[50];
    char score[50];
    char count[50];
};



struct NodeFrontendAnimateSlotSelectionMenu;
struct NodeFrontendAnimateSlotSelectionMenu {
    char pad0[0x10];
    u8 style;
    char pad11[0x14 - 0x11];
    u16 x;
    u16 y;
};

struct Label;
struct MenuFrontendRefreshUnlockedFocusLabel;
struct MenuFrontendRefreshUnlockedFocusLabel {
    char pad0[0xEC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr focus;
#else
#line 109
    MenuActorInputView *focus;
#endif
#line 110
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr label;
#else
#line 110
    struct Label *label;
#endif
#line 111
    char padF4[0x18];
    s32 player;
};

struct OverlayWidgetListView;
typedef struct OverlayWidgetListView OverlayWidgetListView;

struct FrontendPreviewMenuView;
typedef struct FrontendPreviewMenuView FrontendPreviewMenuView;


struct OverlayWidgetListView;
struct OverlayWidgetListView {
    char pad[0x48];
    int count;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr items[1];
#else
#line 126
    void *items[1];
#endif
#line 127
};




struct FrontendPanelTransitionView;
struct NodeFrontendAnimateSlotSelectionMenu;
struct FrontendPanelTransitionView {
    char pad0[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handle;
#else
#line 136
    void *handle;
#endif
#line 137
    char pad8[0xC8 - 8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr left;
#else
#line 138
    struct NodeFrontendAnimateSlotSelectionMenu *left;
#endif
#line 139
    char padCC[2];
    u16 leftStep;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr right;
#else
#line 141
    struct NodeFrontendAnimateSlotSelectionMenu *right;
#endif
#line 142
    char padD4[2];
    u16 rightStep;
    s32 state;
    s32 timer;
    s32 fade;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr groupA;
#else
#line 147
    struct NodeFrontendAnimateSlotSelectionMenu *groupA;
#endif
#line 148
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cursor;
#else
#line 148
    struct NodeFrontendAnimateSlotSelectionMenu *cursor;
#endif
#line 149
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr focus;
#else
#line 149
    struct NodeFrontendAnimateSlotSelectionMenu *focus;
#endif
#line 150
    char padF0[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr groupB;
#else
#line 151
    struct NodeFrontendAnimateSlotSelectionMenu *groupB;
#endif
#line 152
    s32 styleStep;
    s32 styleValue;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr groupC;
#else
#line 154
    struct NodeFrontendAnimateSlotSelectionMenu *groupC;
#endif
#line 155
    char pad104[3];
    u8 alphaStep;
    s32 clock;
};

/* The screen builder stores each panel slide step as a 32 bit word of the slot block. The cartridge reads the low
 * half of that word through the view above. The Enhanced edition reads the low half by meaning, so the step is the
 * same on every host. The Original build keeps the cartridge view. */
#if RAGE_NATIVE_SETTINGS
#define FRONTEND_PANEL_LEFT_STEP(block) ((u16) ((SlotSelectionMenuBlock *) (block))->round492)
#define FRONTEND_PANEL_RIGHT_STEP(block) ((u16) ((SlotSelectionMenuBlock *) (block))->round491)
#else
#define FRONTEND_PANEL_LEFT_STEP(block) (((FrontendPanelTransitionView *) (block))->leftStep)
#define FRONTEND_PANEL_RIGHT_STEP(block) (((FrontendPanelTransitionView *) (block))->rightStep)
#endif

extern void Focus_UpdateFocusCaption(void);

extern void SmpOverlay_SetObjectValue(struct Object6C *object, s32 value);
extern void Focus_ShowUnlockedEntries(s32 style);

extern void Model_SetPreviewRenderFlags(struct ObjectB8 *, s32);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_LABEL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_LABEL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
