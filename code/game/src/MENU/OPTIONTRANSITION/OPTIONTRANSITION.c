#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"
#include "MENU/MENU_DISPATCHOPTIONSTRANSITIONEVENT.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "FRONTEND/MENUIMAGE.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "MENU/OPTIONTRANSITION.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "PORT/NATIVE_OPTIONS.H"
#include "PORT/MENU_WHOOSH_SOUND.H"
extern s32 Frontend_GetMenuImageState(s32 *record);
extern void *Cache_AllocateMemory(s32 size);
extern void Frontend_InitMenuImage(s32 *, s32, s32, s32, s32);

extern void *Node_GetScreenData(s32 index);
static s32 s_quickmatchOptionsTransition;
/* The sweep that opens the Quickmatch notice: draw passes still to show (13 frames of image 103, frame 12 first). A host
 * static, never guest memory. */
enum { ENTRY_SWEEP_FRAMES = 13, ENTRY_SWEEP_IMAGE = 103 };
static s32 s_entryFramesLeft;
/* Set when the running match was started by Quickmatch, read once by the match exit, cleared by that read and by every
 * match start. A host static, never guest memory, so the 32 bit and 64 bit builds keep the same RDRAM. */
static s32 s_quickmatchOrigin;

enum { SCREEN_MAIN_MENU = 3, SCREEN_SCENARIO_SETUP = 20, SCREEN_MATCH_START = 25 };

void Menu_SetQuickmatchOptionsTransition(s32 active) {
    s_quickmatchOptionsTransition = active != 0;
}

/* Scenario setup and the trial catalogue build their match on the options scene (Menu_InitializeOptionsScene) with its
 * selection indicators, which the match start releases. Quickmatch builds its match from the main menu with no setup
 * open, so its start has neither to release. */
static s32 options_scene_open(void) {
    return !s_quickmatchOptionsTransition;
}

/* The match start remembers whether Quickmatch built the match, so every normal multiplayer match start clears it. */
static void remember_match_origin(void) {
    s_quickmatchOrigin = s_quickmatchOptionsTransition;
}

/* Whether the running match was started by Quickmatch: the pause menu and the results screen read it. */
int Menu_IsQuickmatchMatch(void) {
    return s_quickmatchOrigin != 0;
}

/* Every match exit that would open the multiplayer screen select (screen 20) goes through here. A Quickmatch match
 * returns to the main menu (screen 3) and clears the origin, any other match keeps its screen. */
s32 Menu_ResolveMatchExitScreen(s32 screen) {
    if (screen == SCREEN_SCENARIO_SETUP && s_quickmatchOrigin) {
        s_quickmatchOrigin = 0;
        return SCREEN_MAIN_MENU;
    }
    return screen;
}

s32 Menu_CreateOptionsImageTransition(void) {
    s32 *record = Cache_AllocateMemory(36);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsImageTransition, record);
#else
#line 22
    g_optionsImageTransition = record;
#endif
    record[7] = 0;
    record[8] = 0;
    Frontend_InitMenuImage(record, 103, 0, 0, 0);
    /* Every entry path to Screen 25 (Quickmatch, Trials and Multiplayer) shows the one host drawn notice. */
    NativeOptions_LayoutRumbleNotice(Node_GetScreenData(SCREEN_MATCH_START));
    /* Quickmatch opens Screen 25 from the main menu, where no setup frame lies under it. */
    if (s_quickmatchOptionsTransition) {
        /* The row that opened the notice is a menu transition: the whoosh sounds once and image 103 sweeps away from
         * the notice, solid frame 12 back to frame 0. The press on the notice has its own whoosh. */
        s_entryFramesLeft = ENTRY_SWEEP_FRAMES;
        SoundElement_PlayFlatSound(SOUND_MENU_WHOOSH);
    }
    return 0;
}

/* Releases the object g_optionsImageTransition_Optiontransition holds through Cache_FreeMemory, clears g_optionsImageTransition_Optiontransition and returns zero. */



/* Event callback for screen g_optionsImageTransition_Optiontransition: on event 1 while Frontend_GetMenuImageState reports the screen in state
   1 it advances the screen through Frontend_DrawMenuImage and Frontend_AdvanceMenuImageTransition, and when that leaves it in
   state 2 it tears the match display down through Menu_ReleaseOptionsScene and Stage_StartConfiguredMatch and calls
   Control_SetControllerMode_Optiontransition(1). Returns zero. */


extern void Frontend_DrawMenuImage(void *);


#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
#else
extern void Menu_ReleaseOptionsScene_Optiontransition(void);
#endif


extern void Stage_StartConfiguredMatch(void);

/* Unless Frontend_GetMenuImageState reports one for the object g_optionsImageTransition_Optiontransition holds, calls Tsmos_ActivateControllerState and, when
   the object's word at 0x20 is one, calls Tsmos_DeactivateControllerState, then Cinema_ReleaseSequenceContext_FrontendHandletaboptionsshortcut and ScenarioSetup_ResetSelectionIndicators unless
   the option byte g_gameControllerMode is set, and finally resets the object through Frontend_StartMenuImageTransition. Returns
   zero. */





extern void Tsmos_ActivateControllerState(void);

extern void Tsmos_DeactivateControllerState(void);


extern void ScenarioSetup_ResetSelectionIndicators(void);

extern void Frontend_StartMenuImageTransition(s32 *record);

/* On event 3 with value 0xB, calls MarkMenuEventHandled and sets the word at offset 0x20 of the object
   g_optionsImageTransition_Optiontransition points to. Returns zero. */




extern void MarkMenuEventHandled(void);

/* Sets the word at offset 0x20 of the object g_optionsImageTransition_Optiontransition points to and returns zero. */




/* Dispatches event event through this file's 12-byte handler table, whose rows hold an event at g_optionsTransitionEventCodes, an actor kind at g_optionsTransitionActorKinds and a handler at g_optionsTransitionEventCallbacks: the first row whose event equals event and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */






s32 Menu_DestroyOptionsImageTransition(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_optionsImageTransition, s32 *));
#else
#line 89
    Cache_FreeMemory(g_optionsImageTransition);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsImageTransition, 0);
#else
#line 90
    g_optionsImageTransition = 0;
#endif
    s_quickmatchOptionsTransition = 0;
    s_entryFramesLeft = 0;
    return 0;
}

s32 Menu_DrawOptionsImageTransition(s32 unused0, s32 unused1, s32 event) {
    if (event == 1) {
        NativeOptions_StepRumbleNotice(); /* one tick of the notice panel's open, on the screen's own draw event */
    }
    if (event == 1 && s_entryFramesLeft > 0) {
        MenuImageState shown = {ENTRY_SWEEP_IMAGE, {0, 0, 0}, 0, 0, 1};
        shown.frame = --s_entryFramesLeft;
        Frontend_DrawMenuImage((s32 *)&shown);
        return 0;
    }
    if (event == 1) {
#if __SIZEOF_POINTER__ > 4
        if (Frontend_GetMenuImageState(GUEST_GET(g_optionsImageTransition, s32 *)) != 1) {
#else
#line 96
        if (Frontend_GetMenuImageState(g_optionsImageTransition) != 1) {
#endif
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        Frontend_DrawMenuImage(GUEST_GET(g_optionsImageTransition, s32 *));
#else
#line 99
        Frontend_DrawMenuImage(g_optionsImageTransition);
#endif
#if __SIZEOF_POINTER__ > 4
        Frontend_AdvanceMenuImageTransition(GUEST_GET(g_optionsImageTransition, s32 *));
#else
#line 100
        Frontend_AdvanceMenuImageTransition(g_optionsImageTransition);
#endif
#if __SIZEOF_POINTER__ > 4
        if (Frontend_GetMenuImageState(GUEST_GET(g_optionsImageTransition, s32 *)) != 2) {
#else
#line 101
        if (Frontend_GetMenuImageState(g_optionsImageTransition) != 2) {
#endif
            return 0;
        }
        if (options_scene_open()) {
            NativeQuickMatch_ClearIntroOverlay();
#if defined(VERSION_DE)
        Menu_ReleaseOptionsScene();
#else

#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US) || defined(VERSION_US_REV1)
Menu_ReleaseOptionsScene
#else
Menu_ReleaseOptionsScene_Optiontransition
#endif
();
#endif
        }
        remember_match_origin();
        s_quickmatchOptionsTransition = 0;
        Stage_StartConfiguredMatch();
        Control_SetControllerMode(1);
    }
    return 0;
}

s32 Menu_StartOptionsImageTransition(void) {
    s32 one = 1;

    if (s_entryFramesLeft > 0) {
        return 0; /* the notice is still sweeping in: a press waits, so two whooshes never overlap */
    }

#if __SIZEOF_POINTER__ > 4
    if (Frontend_GetMenuImageState(GUEST_GET(g_optionsImageTransition, s32 *)) == one) {
#else
#line 124
    if (Frontend_GetMenuImageState(g_optionsImageTransition) == one) {
#endif
        return 0;
    }
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_optionsImageTransition, s32 *)[8] != one) {
#else
#line 128
    if (g_optionsImageTransition[8] != one) {
#endif
        return 0;
    }
    Tsmos_DeactivateControllerState();
    if (g_gameSettings.controllerMode == 0 && options_scene_open()) {
        Cinema_ReleaseSequenceContext();
        ScenarioSetup_ResetSelectionIndicators();
    }
#if __SIZEOF_POINTER__ > 4
    Frontend_StartMenuImageTransition(GUEST_GET(g_optionsImageTransition, s32 *));
#else
#line 136
    Frontend_StartMenuImageTransition(g_optionsImageTransition);
#endif
    return 0;
}

s32 Menu_HandleOptionsTransitionRequest(void *first, void *second, u32 event, s32 value) {
    if ((event >> 16) == 3 && value == 11) {
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_optionsImageTransition, s32 *)[8] = 1;
#else
#line 143
        g_optionsImageTransition[8] = 1;
#endif
    }
    return 0;
}

s32 Menu_RequestOptionsImageTransition(void) {
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsImageTransition, s32 *)[8] = 1;
#else
#line 149
    g_optionsImageTransition[8] = 1;
#endif
    return 0;
}

s32 Menu_ConsumeOptionsTransitionEvent(void) {
    MarkMenuEventHandled();
    return 0;
}

s32 Menu_DispatchOptionsTransitionEvent(void *object, s32 event, s32 eventData, s32 eventValue, s32 eventContext) {
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_optionsTransitionEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 162
    if (row->handler != 0) {
#endif
#line 163
        do {
            if (row->event == event) {
                actor_kind = ((struct MenuActorInputView *) ((char *) object))->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(object, event, eventData, eventValue, eventContext);
#else
#line 167
                    return row->handler(object, event, eventData, eventValue, eventContext);
#endif
#line 168
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 171
        } while (row->handler != 0);
#endif
#line 172
    }
    return 0;
}

#if defined(VERSION_EU)
unsigned int func_804229DC_eu_padding_1989DC[1] = {
    0x02331021,
};
#endif

#if defined(VERSION_DE)
unsigned int func_804224DC_de_padding_1884DC[1] = {
    0x0C0978B5,
};
#endif
