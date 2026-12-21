#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCREEN.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/OPTIONS.H"
#include "COMMON/MENULISTSCREEN.H"
#include "TYPES.H"
#include "FRONTEND/RESULTS_REFRESHTRIALCATALOGUEWIDGETS.H"
#include "FRONTEND/RESULTS_UPDATERESULTSHEADING.H"
#include "FRONTEND/RESULTS_FILLPROFILEWEAPONROWS.H"
#include "FRONTEND/CTRIALCATALOGUE_SHOWTRIALOPTIONCHILDREN.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "TRIAL_MAP_OPACITY.h"

extern void *g_trialCatalogueScreen;

/* Opens the five option windows of screen g_trialCatalogueScreen: for each of options 0 to 4 it picks window
   0x149, 0x14C, 0x14D, 0x14E or 0x14F through k_trialOptionWindowIdJumpTable, opens it under the screen's parent at
   0x970, opens its 0x14B child and shows that through Widget_SetWidgetFlag08_EquipActivateequipmentpanel. The loop walks the table with
   its own pointer, as the cartridge's strength-reduced dispatch does. */


extern void Widget_SetWidgetFlag08(void *, s32);

#if defined(VERSION_DE)
enum { RESULTS_OPTION_329 = 327, RESULTS_OPTION_331 = 329, RESULTS_OPTION_332 = 330, RESULTS_OPTION_333 = 331, RESULTS_OPTION_334 = 332, RESULTS_OPTION_335 = 333 };
#elif defined(VERSION_EU_X)
enum { RESULTS_OPTION_329 = 333, RESULTS_OPTION_331 = 335, RESULTS_OPTION_332 = 336, RESULTS_OPTION_333 = 337, RESULTS_OPTION_334 = 338, RESULTS_OPTION_335 = 339 };
#else
enum { RESULTS_OPTION_329 = 329, RESULTS_OPTION_331 = 331, RESULTS_OPTION_332 = 332, RESULTS_OPTION_333 = 333, RESULTS_OPTION_334 = 334, RESULTS_OPTION_335 = 335 };
#endif

/* Releases the object g_trialCatalogueScreen holds through Cache_FreeMemory, calls Tsmos_ActivateControllerState, clears g_trialCatalogueScreen, calls
   Cinema_ReleaseSequenceContext_FrontendHandletaboptionsshortcut and returns zero. */



extern void Tsmos_ActivateControllerState(void);

/* On event 3 with value 0, calls MarkMenuEventHandled, sets the word at offset 0x988 of the object
   g_trialCatalogueScreen points to to 8 and the byte at 0x10 of its item at 0xA50 to 0x5A, and plays sound
   0xE7C through SoundElement_PlayFlatSound. Returns zero. */








/* Moves the menu cursor on event 1: when the current slot's successor in the 28-byte slot table
   (word at g_trialCatalogueNeighborTwo) exists and Defs_TestBit reports it set in the menu's flags at 0xA74, it
   plays sound 0xE7D, shades the old window 0x46 or 0xAA by whether the old slot is set in the
   flags at 0xA79, opens the successor's window (halfword at g_trialCatalogueStageIdLowHalves) under parent, refreshes
   through Results_RefreshTrialSelectionLabel and, by the mode byte at 0xD of g_gameSettings, through Results_ShowTrialPreviewBanner and
   Results_UpdateResultsHeading unless the mode is 2 and Results_RefreshTrialCharacterPreview when it is 4; returns zero. */








extern u8 g_gameSettings[];

extern s32 Defs_TestBit(void *bitArray, s32 index);

/* Moves the menu cursor on event 1: when the current slot's successor in the 28-byte slot table
   (word at g_trialCatalogueNeighborThree) exists and Defs_TestBit reports it set in the menu's flags at 0xA74, it
   plays sound 0xE7D, shades the old window 0x46 or 0xAA by whether the old slot is set in the
   flags at 0xA79, opens the successor's window (halfword at g_trialCatalogueStageIdLowHalves) under parent, refreshes
   through Results_RefreshTrialSelectionLabel and, by the mode byte at 0xD of g_gameSettings, through Results_ShowTrialPreviewBanner and
   Results_UpdateResultsHeading unless the mode is 2 and Results_RefreshTrialCharacterPreview when it is 4; returns zero. Adapted from CTrialCatalogue_SelectNeighborTwo with the successor word changed. */







/* Moves the menu cursor on event 1: when the current slot's successor in the 28-byte slot table
   (word at g_trialCatalogueNeighborOne) exists and Defs_TestBit reports it set in the menu's flags at 0xA74, it
   plays sound 0xE7D, shades the old window 0x46 or 0xAA by whether the old slot is set in the
   flags at 0xA79, opens the successor's window (halfword at g_trialCatalogueStageIdLowHalves) under parent, refreshes
   through Results_RefreshTrialSelectionLabel and, by the mode byte at 0xD of g_gameSettings, through Results_ShowTrialPreviewBanner and
   Results_UpdateResultsHeading unless the mode is 2 and Results_RefreshTrialCharacterPreview when it is 4; returns zero. Adapted from CTrialCatalogue_SelectNeighborTwo with the successor word changed. */







/* Moves the menu cursor on event 1: when the current slot's successor in the 28-byte slot table
   (word at g_trialCatalogueNeighborZero) exists and Defs_TestBit reports it set in the menu's flags at 0xA74, it
   plays sound 0xE7D, shades the old window 0x46 or 0xAA by whether the old slot is set in the
   flags at 0xA79, opens the successor's window (halfword at g_trialCatalogueStageIdLowHalves) under parent, refreshes
   through Results_RefreshTrialSelectionLabel and, by the mode byte at 0xD of g_gameSettings, through Results_ShowTrialPreviewBanner and
   Results_UpdateResultsHeading unless the mode is 2 and Results_RefreshTrialCharacterPreview when it is 4; returns zero. Adapted from CTrialCatalogue_SelectNeighborTwo with the successor word changed. */








/* Calls MarkMenuEventHandled and Results_HideTrialCatalogueWidgets, passes the two words after the identifier in the
   28-byte entry g_trialCatalogueScreen's selection at 0xA44 picks from g_trialCatalogueStages to Random_SetSelectedStage, then
   calls Random_SetMenuChoiceResult with 0x19. Returns zero. */






extern struct ResultsOptionEntry g_trialCatalogueStages[];
/* The window table stores word-valued resource identifiers: the key is the word cast to 16 bits. The halfword at
   word+2 (the table symbol g_trialCatalogueStageIdLowHalves) is only its low half on big-endian MIPS. */
#define entryWindowKey(index) ((u16)g_trialCatalogueStages[index].id)

#include "COMMON/INTEGERSTATE530.H"
enum { TRIAL_CATALOGUE_COUNT = 36, TRIAL_COMPACT_OPTIONS = TRIAL_CATALOGUE_COUNT };

int Frontend_TrialPointerIndex(const Element *element)
{
    s32 index;
    ResultsOptionsScreen *screen = ((ResultsOptionsScreen *)(g_trialCatalogueScreen));
    if (!screen) return -1;
    /* The compact options cue is the widget the screen keeps (item) and its C-Up child image. */
    const void *compact = ((const void *)(screen->item));
    if (screen->state == 3 && compact &&
        (element == compact || ((const void *)(((const Widget *)(const void *)element)->parent)) == compact))
        return TRIAL_COMPACT_OPTIONS;
    if (element->id < 0) return -1;
    for (index = 0; index < TRIAL_CATALOGUE_COUNT; ++index) {
        if (element->id == entryWindowKey(index) && Defs_TestBit(screen->owned, index))
            return index;
    }
    return -1;
}

int Frontend_TrialPointerSelect(int index)
{
    ResultsOptionsScreen *screen = ((ResultsOptionsScreen *)(g_trialCatalogueScreen));
    if (!screen) return -1;
    if (index == TRIAL_COMPACT_OPTIONS) return screen->state == 3 ? 0 : -1;
    if (index < 0 || index >= TRIAL_CATALOGUE_COUNT || !Defs_TestBit(screen->owned, index)) return -1;
    if (screen->selection == index) return 1;
    MenuWidget *window = Node_FindWidgetByResourceId(((void *)(screen->parent)), entryWindowKey(index));
    if (!window) return -1;
    ((MenuWidget *)(screen->window))->alpha = Defs_TestBit(screen->pending, screen->selection) ? TRIAL_MAP_PENDING : TRIAL_MAP_OWNED;
    screen->selection = index;
    ((screen->window) = ((void *)window));
    Results_RefreshTrialSelectionLabel();
    const u8 *options = (const void *)g_gameSettings;
    if (options[13] != 2) {
        Results_ShowTrialPreviewBanner();
        screen->frames = 0;
        Results_UpdateResultsHeading();
    }
    if (options[13] == 4) Results_RefreshTrialCharacterPreview();
    SoundElement_PlayFlatSound(3709);
    return 1;
}

extern void Random_SetSelectedStage(s32, s32);

/* Dispatches event event through this file's 12-byte handler table, whose rows hold an event at g_trialCatalogueEventIds, an actor kind at g_trialCatalogueEventKinds and a handler at g_trialCatalogueEventHandlers: the first row whose event equals event and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from ENG_DispatchNumericWidgetEvent. */

typedef s32 (*TrialCatalogueEventHandlerFn)(void *, s32, s32, s32, s32);

extern TrialCatalogueEventHandlerFn g_trialCatalogueEventHandlers;

/* Dispatches event event through this file's 12-byte handler table, whose rows hold an event at g_trialOptionsEventIds, an actor kind at g_trialOptionsEventKinds and a handler at g_trialOptionsEventHandlers: the first row whose event equals event and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from ENG_DispatchNumericWidgetEvent. */

typedef s32 (*TrialOptionsEventHandlerFn)(void *, s32, s32, s32, s32);

extern TrialOptionsEventHandlerFn g_trialOptionsEventHandlers;

void CTrialCatalogue_ShowTrialOptionChildren(void) {
    s32 id = 0;
    s32 option;

    for (option = 0; option < 5; option++) {
        switch (option) {
        case 0:
            id = RESULTS_OPTION_329;
            break;
        case 1:
            id = RESULTS_OPTION_332;
            break;
        case 2:
            id = RESULTS_OPTION_333;
            break;
        case 3:
            id = RESULTS_OPTION_334;
            break;
        case 4:
            id = RESULTS_OPTION_335;
            break;
        }
        Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(Node_FindWidgetByResourceId(((void *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->parent)), id), RESULTS_OPTION_331), 1);
#line 166
    }
}

extern void Menu_ReleaseOptionsScene(void);
extern s32 Results_OptionsSceneInUse(void);

s32 CTrialCatalogue_CloseTrialOptionsScreen(void) {
    Cache_FreeMemory(((ResultsOptionsScreen *)(g_trialCatalogueScreen)));
    Tsmos_ActivateControllerState();
    ((g_trialCatalogueScreen) = (0));
    /* The match display Results_CreateResultsOptionsScreen opened (the selection scene, its actor pools and its
       viewport) goes with the screen, as ScenarioSetup_CloseSetupScreen releases its own. Left open, its viewport kept
       drawing over the main menu after Trials. */
    if (Results_OptionsSceneInUse()) {
        Menu_ReleaseOptionsScene();
    } else {
        Cinema_ReleaseSequenceContext();
    }
    return 0;
}

s32 CTrialCatalogue_HandleTrialOptionRelease(void *first, void *second, u32 event, s32 value) {
    ResultsOptionsScreen *state;

    if ((event >> 16) == 3 && value == 0) {
        MarkMenuEventHandled();
        state = ((ResultsOptionsScreen *)(g_trialCatalogueScreen));
        state->state = 8;
        ((MenuWidget *)(state->item))->alpha = 90;
#line 185
        SoundElement_PlayFlatSound(3708);
    }
    return 0;
}

s32 CTrialCatalogue_SelectNeighborTwo(void *parent, s32 unused1, s32 unused2, s32 event) {
    s32 next;
    s32 set;
    u8 *options;

    MarkMenuEventHandled();
    if (event != 1) {
        return 0;
    }
    next = g_trialCatalogueStages[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection].neighbors[2];
    if (next == -1) {
        return 0;
    }
    set = Defs_TestBit(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, next);
    if (set != 1) {
        return 0;
    }
    SoundElement_PlayFlatSound(3709);
    if (Defs_TestBit(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->pending, ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection) == set) {
        ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window))->alpha = TRIAL_MAP_PENDING;
#line 210
    } else {
        ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window))->alpha = TRIAL_MAP_OWNED;
#line 212
    }
    ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection = next;
    ((((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window) = (Node_FindWidgetByResourceId(parent, entryWindowKey(next))));
#line 215
    Results_RefreshTrialSelectionLabel();
    options = g_gameSettings;
    if (options[13] != 2) {
        Results_ShowTrialPreviewBanner();
        ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->frames = 0;
        Results_UpdateResultsHeading();
    }
    if (options[13] == 4) {
        Results_RefreshTrialCharacterPreview();
    }
    return 0;
}

s32 CTrialCatalogue_SelectNeighborThree(void *parent, s32 unused1, s32 unused2, s32 event) {
    s32 next;
    s32 set;
    u8 *options;

    MarkMenuEventHandled();
    if (event != 1) {
        return 0;
    }
    next = g_trialCatalogueStages[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection].neighbors[3];
    if (next == -1) {
        return 0;
    }
    set = Defs_TestBit(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, next);
    if (set != 1) {
        return 0;
    }
    SoundElement_PlayFlatSound(3709);
    if (Defs_TestBit(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->pending, ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection) == set) {
        ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window))->alpha = TRIAL_MAP_PENDING;
#line 248
    } else {
        ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window))->alpha = TRIAL_MAP_OWNED;
#line 250
    }
    ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection = next;
    ((((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window) = (Node_FindWidgetByResourceId(parent, entryWindowKey(next))));
#line 253
    Results_RefreshTrialSelectionLabel();
    options = g_gameSettings;
    if (options[13] != 2) {
        Results_ShowTrialPreviewBanner();
        ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->frames = 0;
        Results_UpdateResultsHeading();
    }
    if (options[13] == 4) {
        Results_RefreshTrialCharacterPreview();
    }
    return 0;
}

s32 CTrialCatalogue_SelectNeighborOne(void *parent, s32 unused1, s32 unused2, s32 event) {
    s32 next;
    s32 set;
    u8 *options;

    MarkMenuEventHandled();
    if (event != 1) {
        return 0;
    }
    next = g_trialCatalogueStages[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection].neighbors[1];
    if (next == -1) {
        return 0;
    }
    set = Defs_TestBit(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, next);
    if (set != 1) {
        return 0;
    }
    SoundElement_PlayFlatSound(3709);
    if (Defs_TestBit(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->pending, ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection) == set) {
        ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window))->alpha = TRIAL_MAP_PENDING;
#line 286
    } else {
        ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window))->alpha = TRIAL_MAP_OWNED;
#line 288
    }
    ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection = next;
    ((((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window) = (Node_FindWidgetByResourceId(parent, entryWindowKey(next))));
#line 291
    Results_RefreshTrialSelectionLabel();
    options = g_gameSettings;
    if (options[13] != 2) {
        Results_ShowTrialPreviewBanner();
        ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->frames = 0;
        Results_UpdateResultsHeading();
    }
    if (options[13] == 4) {
        Results_RefreshTrialCharacterPreview();
    }
    return 0;
}

s32 CTrialCatalogue_SelectNeighborZero(void *parent, s32 unused1, s32 unused2, s32 event) {
    s32 next;
    s32 set;
    u8 *options;

    MarkMenuEventHandled();
    if (event != 1) {
        return 0;
    }
    next = g_trialCatalogueStages[((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection].neighbors[0];
    if (next == -1) {
        return 0;
    }
    set = Defs_TestBit(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->owned, next);
    if (set != 1) {
        return 0;
    }
    SoundElement_PlayFlatSound(3709);
    if (Defs_TestBit(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->pending, ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection) == set) {
        ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window))->alpha = TRIAL_MAP_PENDING;
#line 324
    } else {
        ((MenuWidget *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window))->alpha = TRIAL_MAP_OWNED;
#line 326
    }
    ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection = next;
    ((((ResultsOptionsScreen *)(g_trialCatalogueScreen))->window) = (Node_FindWidgetByResourceId(parent, entryWindowKey(next))));
#line 329
    Results_RefreshTrialSelectionLabel();
    options = g_gameSettings;
    if (options[13] != 2) {
        Results_ShowTrialPreviewBanner();
        ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->frames = 0;
        Results_UpdateResultsHeading();
    }
    if (options[13] == 4) {
        Results_RefreshTrialCharacterPreview();
    }
    return 0;
}

s32 CTrialCatalogue_ExitTrialCatalogue(void) {
    MarkMenuEventHandled();
    Results_HideTrialCatalogueWidgets();
    Random_SetMenuChoiceResult(14);
    return 0;
}

s32 CTrialCatalogue_ConfirmTrialStage(void) {
    s32 selection;

    MarkMenuEventHandled();
    Results_HideTrialCatalogueWidgets();
    selection = ((ResultsOptionsScreen *)(g_trialCatalogueScreen))->selection;
    Random_SetSelectedStage(g_trialCatalogueStages[selection].first, g_trialCatalogueStages[selection].second);
    /* Screen 25 confirms the trial over the catalogue and takes no options shortcut. The Enhanced edition hides the
     * OPTIONS cue the catalogue keeps, which the cartridge leaves under the prompt. */
    Widget_SetWidgetFlag08(((void *)(((ResultsOptionsScreen *)(g_trialCatalogueScreen))->item)), 0);
    Random_SetMenuChoiceResult(25);
    return 0;
}

s32 CTrialCatalogue_DispatchCatalogueEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_trialCatalogueEventTable;

    if (((uintptr_t)(row->handler))!= 0) {
#line 366
        do {
            if (row->event == eventId) {
                actor = eventObject;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return ((MenuElementHandler)(row->handler))(eventObject, eventId, eventPayload, eventValue, eventExtra);
#line 372
                }
            }
            row++;
        } while (((uintptr_t)(row->handler))!= 0);
#line 376
    }
    return 0;
}

s32 CTrialCatalogue_DispatchOptionsEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_trialOptionsEventTable;

    if (((uintptr_t)(row->handler))!= 0) {
#line 386
        do {
            if (row->event == eventId) {
                actor = eventObject;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return ((MenuElementHandler)(row->handler))(eventObject, eventId, eventPayload, eventValue, eventExtra);
#line 392
                }
            }
            row++;
        } while (((uintptr_t)(row->handler))!= 0);
#line 396
    }
    return 0;
}
