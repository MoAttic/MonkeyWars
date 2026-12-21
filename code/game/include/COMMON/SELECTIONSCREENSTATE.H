#include "PORT/STORAGE_VIEW.H"
#include "PORT/PTR_OPS.H"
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
    void *highlight;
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
    void *screen;
#line 26
    void *slotOverlay;
#line 27
    SelectionScreenPlayer players[4];
    void *header;
#line 29
    s32 headerStep;
    void *footer;
#line 31
    s32 footerStep;
    s32 phase;
    s32 timer;
    void *prompt;
#line 35
    void *promptItem;
#line 36
    void *pulse;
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
    void *root;
#line 80
    void *list;
    struct RecordFrontendSetPreviewModel record;
    char pad40[0xC8 - 0x40];
    void *item492;
#line 84
    s32 round492;
    void *item491;
#line 86
    s32 round491;
    s32 menuPhase;
    s32 reservedWord;
    void *lookup486;
    void *item486;
#line 91
    void *item563;
#line 92
    void *focus;
    void *item510;
#line 94
    void *item512;
#line 95
    s32 reservedWord1;
    s32 style;
    void *item511;
#line 98
    s32 reservedWord2;
    s32 player;
    s32 activeSlot;
    char kills[50], wins[50], deaths[50], score[50], count[50];
};
typedef struct SlotSelectionMenuBlock SlotSelectionMenuBlock;









extern void *g_characterSelectionMenu;
extern SlotSelectionLayout g_characterSelectionMenuEntries[];


/* Focus_AdvanceActiveSlot_Menu advances the cursor word it is handed, the menu block's slot at +0x10C. */
extern void *g_profileStatisticsScreen;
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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
