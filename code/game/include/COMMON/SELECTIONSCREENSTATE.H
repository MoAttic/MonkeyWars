#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SELECTIONSCREENSTATE_H
#define COMMON_SELECTIONSCREENSTATE_H
#include "TYPES.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

/* Selection items are menu widgets; w is the legacy width spelling. */
typedef MenuWidget SlotSelectionWidget;

struct SelectionScreenPlayer {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr highlight;
#else
#line 12
    SlotSelectionWidget *highlight;
#endif
#line 13
    s32 slotOverlay;
    s32 kind;
    s32 selectionState;
    s32 choice;
    char pad14[4];
    char model[0x4C0 - 0x18];
    s32 tintFramesLeft;
    s32 pad4C4;
};
typedef struct SelectionScreenPlayer SelectionScreenPlayer;

struct SelectionScreenState {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr screen;
#else
#line 25
    void *screen;
#endif
#line 26
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slotOverlay;
#else
#line 26
    struct SmpOverlaySlotsView *slotOverlay;
#endif
#line 27
    SelectionScreenPlayer players[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr header;
#else
#line 28
    SlotSelectionWidget *header;
#endif
#line 29
    s32 headerStep;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr footer;
#else
#line 30
    SlotSelectionWidget *footer;
#endif
#line 31
    s32 footerStep;
    s32 phase;
    s32 timer;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prompt;
#else
#line 34
    void *prompt;
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr promptItem;
#else
#line 35
    SlotSelectionWidget *promptItem;
#endif
#line 36
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pulse;
#else
#line 36
    SlotSelectionWidget *pulse;
#endif
#line 37
    s32 pulseStep;
    s32 clock;
    s32 result;
};
typedef struct SelectionScreenState SelectionScreenState;

struct SlotSelectionLayoutCell {
    u16 pad;
    u16 id;
};
typedef struct SlotSelectionLayoutCell SlotSelectionLayoutCell;

struct SlotSelectionLayout {
    s32 kind; /* the low half is the preview frame */
    u16 pad4;
    u16 cursor;
    u16 pad8;
    u16 title;
    SlotSelectionLayoutCell cells[3];
    SlotSelectionLayoutCell options[3];
};
typedef struct SlotSelectionLayout SlotSelectionLayout;


struct SlotSelectionPlayerConfig {
    s16 total, score, kills, selected, other;
    s16 rewardStatistic; /* +0x0A: end-of-match reward statistic */
    char padC[0x78 - 0xC];
    u8 active;
    char pad79[7];
    s8 kind;
    char pad81[3];
    char name[13];
    u8 out, rankPad, rank;
    char tail[2];
};
typedef struct SlotSelectionPlayerConfig SlotSelectionPlayerConfig;

/* The 528-byte menu block at g_profileStatisticsScreen that Frontend_CreateSlotSelectionMenu allocates: its owner names each
   slot it writes, and the neighbouring menu units keep their own view structs over the same block,
   so consumers reach it through casts from this canonical spelling. */
struct SlotSelectionMenuBlock {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr root;
#else
#line 79
    void *root;
#endif
#line 80
    s32 list;
    struct RecordFrontendSetPreviewModel record;
    char pad40[0xC8 - 0x40];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item492;
#else
#line 83
    SlotSelectionWidget *item492;
#endif
#line 84
    s32 round492;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item491;
#else
#line 85
    SlotSelectionWidget *item491;
#endif
#line 86
    s32 round491;
    s32 menuPhase;
    s32 reservedWord;
    s32 lookup486;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item486;
#else
#line 90
    SlotSelectionWidget *item486;
#endif
#line 91
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item563;
#else
#line 91
    SlotSelectionWidget *item563;
#endif
#line 92
    s32 focus;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item510;
#else
#line 93
    SlotSelectionWidget *item510;
#endif
#line 94
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item512;
#else
#line 94
    SlotSelectionWidget *item512;
#endif
#line 95
    s32 reservedWord1;
    s32 style;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item511;
#else
#line 97
    SlotSelectionWidget *item511;
#endif
#line 98
    s32 reservedWord2;
    s32 player;
    s32 activeSlot;
};
typedef struct SlotSelectionMenuBlock SlotSelectionMenuBlock;









#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_characterSelectionMenu;
#else
#line 210
extern SelectionScreenState *g_characterSelectionMenu;
#endif
extern SlotSelectionLayout g_characterSelectionMenuEntries[];


/* Focus_AdvanceActiveSlot_Menu advances the cursor word it is handed, the menu block's slot at +0x10C. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileStatisticsScreen;
#else
#line 215
extern SlotSelectionMenuBlock *g_profileStatisticsScreen;
#endif
extern void Focus_AdvanceActiveSlot(int *cursor);
extern unsigned char g_playerSettings[];
#define g_playerSettings STORAGE_VIEW(g_playerSettings, SlotSelectionPlayerConfig [])
extern void *Cache_AllocateMemory(s32 size);
extern NodeMenuCreateOverlayNode *SmpOverlay_CreateOverlayNode(MenuOverlayOwnerView *, s32);
extern void SmpOverlay_ShowSlotById(MenuMultiUserOwnerView *, s32, s32);
extern void Random_SetSelectedStage(s32, s32);
extern s32 Key_FindCharacterPreviewRow(s32);
extern MenuWidget *Node_FindWidgetByResourceId(void *, s32);
extern void Widget_SetWidgetFlag08(SlotSelectionWidget *, s32);
extern void Menu_ShowPlayerCharacterSelection(s32);
extern void Tsmos_DeactivateControllerState(void);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SELECTIONSCREENSTATE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SELECTIONSCREENSTATE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
