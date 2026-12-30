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

struct SelectionScreenPlayer {
    s32 number; /* the character: a number of PORT/FIGHTER_ROSTER.H, of the cartridge or of a pack */
    s32 selectionState;
    s32 choice;
    ModelPreview model;
    double blink; /* the seconds left of the blink of a fighter who was just locked in (ui/preview_blink.h) */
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
    SelectionScreenPlayer players[COM_SEAT_MAX]; /* every fighter of the match, the people first */
    SelectCrew crew;
    s32 first; /* the first fighter of the set on show */
    s32 teams; /* the teams to choose from, 0 for a match without them */
    double all_ready; /* the seconds every fighter has been ready */
};
typedef struct SelectionScreenState SelectionScreenState;

/* The 528-byte menu block at g_profileStatisticsScreen that Frontend_CreateSlotSelectionMenu allocates: its owner names each
   slot it writes, and the neighbouring menu units keep their own view structs over the same block,
   so consumers reach it through casts from this canonical spelling. */


extern void *g_characterSelectionMenu;


/* Focus_AdvanceActiveSlot_Menu advances the cursor word it is handed, the menu block's slot at +0x10C. */
extern void *g_profileStatisticsScreen;
extern void *Cache_AllocateMemory(s32 size);
extern void Random_SetSelectedStage(s32, s32);
#if defined(__has_include)
#endif
#endif
