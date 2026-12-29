#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SELECTIONSCREENSTATE_H
#define COMMON_SELECTIONSCREENSTATE_H
#include "TYPES.H"
#include "COMMON/OWNERRECAT8V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "qcommon/com_seat.h"
#include "ui/screens/select_corners.h"

/* A pack character is MENU_KIND_PACK plus its number. The character keys are 128 to 146, so none meets it. */
enum { MENU_KIND_PACK = 1000 };

/**
 * Tells which pack character the kind of an entry names.
 * @param kind A character key, or MENU_KIND_PACK plus the number of a pack character.
 * @return The number, or -1 for a character key.
 */
static inline int Menu_PackNumber(s32 kind) {
    return kind >= MENU_KIND_PACK ? (int)(kind - MENU_KIND_PACK) : -1;
}

struct SelectionScreenPlayer {
    void *highlight;
#line 13
    s32 slotOverlay;
    s32 kind; /* a character key, or MENU_KIND_PACK plus the number of a pack character */
    s32 selectionState;
    s32 choice;
    ModelPreview model;
    s32 tintFramesLeft;
    s32 pad4C4;
    bool bot;     /* somebody else chooses for it */
    bool leveled; /* a bot of a match, which plays on a level and waits in a join request */
    s32 level;    /* that level, 0 to 2 */
    s32 wanted;   /* the level chosen last, which stands again on a character that plays on it */
    s32 request;  /* its join request */
    SelectStep step; /* what is chosen for it now */
    s32 team;     /* its team, or the one the cursor stands on */
};
typedef struct SelectionScreenPlayer SelectionScreenPlayer;

struct SelectionScreenState {
    void *screen;
#line 26
    void *slotOverlay;
#line 27
    SelectionScreenPlayer players[COM_SEAT_MAX]; /* every fighter of the match, the people first */
    SelectCrew crew;
    s32 first; /* the first fighter of the set on show */
    s32 teams; /* the teams to choose from, 0 for a match without them */
    double all_ready; /* the seconds every fighter has been ready */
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
    int selection; /* 0x1B40C: the items preview selection */
    int changed; /* 0x1B41C: the items preview selection changed */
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


/* The 528-byte menu block at g_profileStatisticsScreen that Frontend_CreateSlotSelectionMenu allocates: its owner names each
   slot it writes, and the neighbouring menu units keep their own view structs over the same block,
   so consumers reach it through casts from this canonical spelling. */


extern void *g_characterSelectionMenu;
extern SlotSelectionLayout g_characterSelectionMenuEntries[];


/* Focus_AdvanceActiveSlot_Menu advances the cursor word it is handed, the menu block's slot at +0x10C. */
extern void *g_profileStatisticsScreen;
extern void *Cache_AllocateMemory(s32 size);
extern void Random_SetSelectedStage(s32, s32);
extern s32 Key_FindCharacterPreviewRow(s32);
#if defined(__has_include)
#endif
#endif
