#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_RESIDENT_EVENT_HANDLER_H
#define COMMON_RESIDENT_EVENT_HANDLER_H
#include "TYPES.H"

typedef s32 (*ResidentEventHandler)(void *, s32, s32, s32, s32);
typedef struct ResidentEventHandlerEntry {
    s32 event;
    s32 actorKind;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handler;
#else
#line 9
    ResidentEventHandler handler;
#endif
#line 10
} ResidentEventHandlerEntry;

/* A row whose actor kind is this matches every actor. */
#define RESIDENT_EVENT_ANY_ACTOR 30000

/* The resident event tables (each version's aliases.txt, derived from its row symbols; tools/test_event_tables.py):
 * each is an array of the rows above, ended by a row whose
 * handler is null. The original walks a table through three parallel scalars (the first row's event, kind and
 * handler); declared as one array, every row the dispatch reads lies inside the declared object. */
extern ResidentEventHandlerEntry g_alternatePlayerSettingsEventTable[];
extern ResidentEventHandlerEntry g_buttonWidgetEventTable[];
extern ResidentEventHandlerEntry g_characterSelectionEventTable[];
extern ResidentEventHandlerEntry g_compactOptionsEventTable[];
extern ResidentEventHandlerEntry g_confirmationMenuEventTable[];
extern ResidentEventHandlerEntry g_equipmentEventTable[];
extern ResidentEventHandlerEntry g_extraOptionsEventTable[];
extern ResidentEventHandlerEntry g_flickerWidgetEventTable[];
extern ResidentEventHandlerEntry g_frameAnimationEventTable[];
extern ResidentEventHandlerEntry g_germanMatchMenuEventTable[];
extern ResidentEventHandlerEntry g_gameOptionsEventTable[];
extern ResidentEventHandlerEntry g_listButtonEventTable[];
extern ResidentEventHandlerEntry g_matchMenuEventTable[];
extern ResidentEventHandlerEntry g_matchOptionsEventTable[];
extern ResidentEventHandlerEntry g_nodePairMenuEventTable[];
extern ResidentEventHandlerEntry g_numericWidgetEventTable[];
extern ResidentEventHandlerEntry g_optionsTransitionEventTable[];
extern ResidentEventHandlerEntry g_overlaySlotEventTable[];
extern ResidentEventHandlerEntry g_pakDialogEventTable[];
extern ResidentEventHandlerEntry g_pakProfileHandlersTable[];
extern ResidentEventHandlerEntry g_pauseMenuEventTable[];
extern ResidentEventHandlerEntry g_playModeEventTable[];
extern ResidentEventHandlerEntry g_playerCountEventTable[];
extern ResidentEventHandlerEntry g_playerSettingsEventTable[];
extern ResidentEventHandlerEntry g_profileResetEventTable[];
extern ResidentEventHandlerEntry g_residentActorEventTable[];
extern ResidentEventHandlerEntry g_resultsActorEventTable[];
extern ResidentEventHandlerEntry g_resultsEventTable[];
extern ResidentEventHandlerEntry g_scenarioCatalogueEventTable[];
extern ResidentEventHandlerEntry g_scrollingChoiceEventTable[];
extern ResidentEventHandlerEntry g_settingsColumnEventTable[];
extern ResidentEventHandlerEntry g_selectionMenuHandlersTable[];
extern ResidentEventHandlerEntry g_sixChoiceMenuEventTable[];
extern ResidentEventHandlerEntry g_sliderTransitionEventTable[];
extern ResidentEventHandlerEntry g_sliderWidgetEventTable[];
extern ResidentEventHandlerEntry g_soundOptionsEventTable[];
extern ResidentEventHandlerEntry g_soundSliderEventTable[];
extern ResidentEventHandlerEntry g_tabOptionsEventTable[];
extern ResidentEventHandlerEntry g_titleButtonEventTable[];
extern ResidentEventHandlerEntry g_titleButtonColumnEventTable[];
extern ResidentEventHandlerEntry g_trialCatalogueEventTable[];
extern ResidentEventHandlerEntry g_trialOptionsEventTable[];
extern ResidentEventHandlerEntry g_typedWidgetEventTable[];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_RESIDENT_EVENT_HANDLER_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_RESIDENT_EVENT_HANDLER_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
