#include "PORT/STORAGE_VIEW.H"
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/SCREEN.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
extern Shared_MenuReply g_selectionMessageReply;
extern s32 g_frontendActiveVideoModeIndex;
extern s32 g_selectionMessageStage;
extern u32 Defs_GetMemorySize(void);
extern int n64c_match_video_mode(int resolution, int human_players, int expansion_pak);
#else
#line 5
#endif
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SCREEN.H"
#include "include_asm.h"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"
#include "COMMON/MENULISTSCREEN.H"
#include "FRONTEND/MENU_COMMITOPTIONSPAGE.H"
#include "FRONTEND/FRONTEND_HANDLETABOPTIONSSHORTCUT.H"
#include "SCENE/CACHE_FREEMEMORY.H"

/* Releases the object g_gameOptionsScreenState holds through Cache_FreeMemory, calls Tsmos_ActivateControllerState, clears
   g_gameOptionsScreenState and returns zero. */



extern void Tsmos_ActivateControllerState(void);

/* Sets the word at offset 0xC of the object g_gameOptionsScreenState points to and calls Tsmos_ActivateControllerState, once:
   nothing happens when the word is already set. Returns zero. */




/* Handles the menu message Menu_GetFocusedElementId reports after MarkMenuEventHandled: 0x1C3, 0x1BD, 0x1C2 and
   0x1C4 send codes -1, 13, 12 and 14 to Random_SetMenuChoiceResult; a handled message then runs Menu_CommitCompactOptionsPage
   and Menu_ReturnToPreviousScreen. Returns zero. */



extern void Menu_ReturnToPreviousScreen(void);

/* Calls MarkMenuEventHandled, Random_SetMenuChoiceResult with -1, Menu_CommitCompactOptionsPage and Menu_ReturnToPreviousScreen, and returns zero. */

extern void Menu_ReturnToPreviousScreen(void);

typedef s32 (*CompactOptionsEventHandler)(void *, s32, s32, s32, s32);

extern FieldRow g_compactOptionsEventKinds[];

extern FieldRow g_compactOptionsActorKinds[];

extern CompactOptionsEventHandler g_compactOptionsEventHandlers;

/* Releases the object g_optionsShortcutScreen holds through Cache_FreeMemory, calls Tsmos_ActivateControllerState, clears g_optionsShortcutScreen, calls
   Cinema_ReleaseSequenceContext_FrontendHandletaboptionsshortcut and returns zero. */


extern void Cinema_ReleaseSequenceContext(void);

/* Handles the menu message Menu_GetFocusedElementId reports after MarkMenuEventHandled, for its MESSAGE_COUNT messages from
   FIRST_MESSAGE (0x377 to 0x380 on us) through k_tabOptionsShortcutMessageJumpTable: one reopens screen g_optionsShortcutScreen (marking it shown with timer -1 and
   refreshing its two windows at 0x44 and 0x4C) and calls Cinema_ReleaseSequenceContext_FrontendHandletaboptionsshortcut; one tries ScenarioSetup_StartRandomCupStage
   and on failure sets the screen's modes 5 and 4 with timer 20, else reopens it with timer 0; the
   others pass codes 0x17, 13, 12 and 14 to Random_SetMenuChoiceResult. Any handled message then runs
   Menu_CommitTabOptionsPage. Returns zero. */
/* The first message this handles and how many it takes: eu-x numbers the messages 4 higher, de 4
   lower and takes only 8, as each cartridge's own bytes show; us, us-rev1 and eu share 0x377 and 10. */


extern void Tsmos_DeactivateControllerState(void);

/* The message screen g_gameOptionsScreenState; its word at 0xC marks the message handled. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameOptionsScreenState;
#else
#line 74
extern GUEST_PTR_FIELD(void *) g_gameOptionsScreenState;
#define g_gameOptionsScreenState STORAGE_VIEW(g_gameOptionsScreenState, struct CompactOptionsPageView *)
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsShortcutScreen;
#else
#line 75
extern GUEST_PTR_FIELD(void *) g_optionsShortcutScreen;
#define g_optionsShortcutScreen STORAGE_VIEW(g_optionsShortcutScreen, struct MessageScreen *)
#endif
extern void Frontend_StartMenuImageTransition(struct MessageScreen *);

extern void Widget_SetWidgetFlag08(void *object, int enabled);

extern void Cinema_ReleaseSequenceContext(void);

extern s32 ScenarioSetup_StartRandomCupStage(void);

/* Dispatches event eventKind through this file's 12-byte handler table, whose rows hold an event at g_tabOptionsEventKinds, an actor kind at g_tabOptionsActorKinds and a handler at g_tabOptionsEventHandlers: the first row whose event equals eventKind and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*TabOptionsEventHandler)(void *, s32, s32, s32, s32);

extern FieldRow g_tabOptionsEventKinds[];

extern FieldRow g_tabOptionsActorKinds[];

extern TabOptionsEventHandler g_tabOptionsEventHandlers;

s32 Frontend_DestroyCompactOptionsPage(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_gameOptionsScreenState, struct CompactOptionsPageView *));
#else
#line 95
    Cache_FreeMemory(g_gameOptionsScreenState);
#endif
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_gameOptionsScreenState, 0);
#else
#line 97
    g_gameOptionsScreenState = 0;
#endif
    return 0;
}

s32 Frontend_ActivateCompactOptionsPage(void) {
#if __SIZEOF_POINTER__ > 4
    struct CompactOptionsPageView *state = GUEST_GET(g_gameOptionsScreenState, struct CompactOptionsPageView *);
#else
#line 102
    struct CompactOptionsPageView *state = g_gameOptionsScreenState;
#endif

#if RAGE_NATIVE_SETTINGS
    if (state == 0) {
        return 0;
    }
#endif
#if !RAGE_NATIVE_SETTINGS
#line 100
#endif
    if (state->flagWord == 0) {
        state->flagWord = 1;
        Tsmos_ActivateControllerState();
    }
#ifdef RAGE_NATIVE_SETTINGS
    if (Menu_GetPreviousScreenOwner(-1) == GAME_PAGE_COMPACT_OPTIONS) {
        NativeOptions_CompactOptionsFrame(g_selectionMessageReply.value, &g_selectionMessageReply.ready);
    }
#endif
#if !RAGE_NATIVE_SETTINGS
#line 107
#endif
    return 0;
}

s32 Frontend_HandleCompactOptionsShortcut(void) {
#ifdef RAGE_NATIVE_SETTINGS
    s32 choice;
#else
#if !RAGE_NATIVE_SETTINGS
#line 111
#endif
    s32 handled;
#endif
#if !RAGE_NATIVE_SETTINGS
#line 112
#endif
    MarkMenuEventHandled();
#ifdef RAGE_NATIVE_SETTINGS
    if (NativeOptions_GatewayChoice(GAME_PAGE_COMPACT_OPTIONS, Menu_GetFocusedElementId(), &choice)) {
        Random_SetMenuChoiceResult(choice);
        Menu_CommitCompactOptionsPage();
        if (!NativeOptions_IsPauseOptionsChoice(choice))
            Menu_ReturnToPreviousScreen();
    }
#else
#if !RAGE_NATIVE_SETTINGS
#line 113
#endif
    handled = 1;
    switch (Menu_GetFocusedElementId()) {
#if defined(VERSION_DE)
    case 447:
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
#if !RAGE_NATIVE_SETTINGS
#line 124
#endif
    case 451:
#elif defined(VERSION_EU_X)
    case 455:
#endif
        Random_SetMenuChoiceResult(-1);
        break;
#if defined(VERSION_DE)
    case 441:
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    case 445:
#elif defined(VERSION_EU_X)
    case 449:
#endif
        Random_SetMenuChoiceResult(13);
        break;
#if defined(VERSION_DE)
    case 446:
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    case 450:
#elif defined(VERSION_EU_X)
    case 454:
#endif
        Random_SetMenuChoiceResult(12);
        break;
#if defined(VERSION_DE)
    case 448:
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    case 452:
#elif defined(VERSION_EU_X)
    case 456:
#endif
        Random_SetMenuChoiceResult(14);
        break;
    default:
        handled = 0;
        break;
    }
    if (handled == 1) {
        Menu_CommitCompactOptionsPage();
        Menu_ReturnToPreviousScreen();
    }
#endif
#if !RAGE_NATIVE_SETTINGS
#line 165
#endif
    return 0;
}

s32 Frontend_CloseCompactOptionsPage(void) {
    MarkMenuEventHandled();
    Random_SetMenuChoiceResult(-1);
    Menu_CommitCompactOptionsPage();
    Menu_ReturnToPreviousScreen();
    return 0;
}

s32 Frontend_DispatchCompactOptionsEvent(void *menuActor, s32 eventKind, s32 eventDataOne, s32 eventDataTwo, s32 eventDataThree) {
    MenuActorInputView *actor;
    s32 actor_kind;
    const ResidentEventHandlerEntry *row = g_compactOptionsEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 182
    if (row->handler != 0) {
#endif
#line 183
        do {
            if (row->event == eventKind) {
                actor = menuActor;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(menuActor, eventKind, eventDataOne, eventDataTwo, eventDataThree);
#else
#line 188
                    return row->handler(menuActor, eventKind, eventDataOne, eventDataTwo, eventDataThree);
#endif
#line 189
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 192
        } while (row->handler != 0);
#endif
#line 193
    }
    return 0;
}

s32 Frontend_DestroyTabOptionsPage(void) {
#ifdef RAGE_NATIVE_SETTINGS
    NativeOptions_ResetTabSubmenuTransition();
#endif
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *));
#else
#line 198
    Cache_FreeMemory(g_optionsShortcutScreen);
#endif
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_optionsShortcutScreen, 0);
#else
#line 200
    g_optionsShortcutScreen = 0;
#endif
    Cinema_ReleaseSequenceContext();
    return 0;
}

s32 Frontend_HandleTabOptionsShortcut(void) {
    s32 handled;
    u32 message;
    MarkMenuEventHandled();
#ifdef RAGE_NATIVE_SETTINGS
    if (NativeOptions_TabSubmenuTransitionActive()) {
        return 0;
    }
#endif
    handled = 1;
#ifdef RAGE_NATIVE_SETTINGS
    {
        s32 choice;
        s32 focused = Menu_GetFocusedElementId();
        if (NativeOptions_GatewayChoice(GAME_PAGE_TAB_OPTIONS, focused, &choice)) {
            NativeOptions_NoteTabSubmenuFocus(focused);
            Random_SetMenuChoiceResult(choice);
            goto done;
        }
    }
#endif
#if !RAGE_NATIVE_SETTINGS
#line 215
#endif
    message = Menu_GetFocusedElementId() -
#if defined(VERSION_DE)
        883;
#elif defined(VERSION_EU_X)
        891;
#else
        887;
#endif
    if (message >=
#if defined(VERSION_DE)
        8
#else
        10
#endif
    ) {
        goto other;
    }
    switch (message) {
#if defined(VERSION_DE)
        case 0: goto reopen;
        case 1: goto retry;
        case 2: goto code_14;
        case 3: goto code_17;
        case 4: goto other;
        case 5: goto other;
        case 6: goto code_13;
        case 7: goto code_12;
#else
#ifdef RAGE_NATIVE_SETTINGS
        case 6: goto reopen;
        case 7: goto retry;
        default: goto other;
#else
#if !RAGE_NATIVE_SETTINGS
#line 243
#endif
        case 0: goto code_13;
        case 1: goto other;
        case 2: goto other;
        case 3: goto other;
        case 4: goto other;
        case 5: goto code_12;
        case 6: goto reopen;
        case 7: goto retry;
        case 8: goto code_14;
        case 9: goto code_17;
#endif
#endif
#if !RAGE_NATIVE_SETTINGS
#line 254
#endif
        }
reopen:
    Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
    Frontend_StartMenuImageTransition(GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *));
#else
#line 258
    Frontend_StartMenuImageTransition(g_optionsShortcutScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *)->shown = 1;
#else
#line 259
    g_optionsShortcutScreen->shown = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *)->timer = -1;
#else
#line 260
    g_optionsShortcutScreen->timer = -1;
#endif
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *)->window, void *), 1);
#else
#line 261
    Widget_SetWidgetFlag08(g_optionsShortcutScreen->window, 1);
#endif
#line 262
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *)->second_window, void *), 1);
#else
#line 262
    Widget_SetWidgetFlag08(g_optionsShortcutScreen->second_window, 1);
#endif
#line 263
    Cinema_ReleaseSequenceContext();
    goto done;
#ifndef RAGE_NATIVE_SETTINGS
#if !RAGE_NATIVE_SETTINGS
#line 264
#endif
code_17:
    Random_SetMenuChoiceResult(23);
    goto done;
#endif
#if !RAGE_NATIVE_SETTINGS
#line 267
#endif
retry:
    Tsmos_DeactivateControllerState();
    if (ScenarioSetup_StartRandomCupStage() == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *)->mode = 5;
#else
#line 271
        g_optionsShortcutScreen->mode = 5;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *)->next_mode = 4;
#else
#line 272
        g_optionsShortcutScreen->next_mode = 4;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *)->timer = 20;
#else
#line 273
        g_optionsShortcutScreen->timer = 20;
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        Frontend_StartMenuImageTransition(GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *));
#else
#line 275
        Frontend_StartMenuImageTransition(g_optionsShortcutScreen);
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *)->shown = 1;
#else
#line 276
        g_optionsShortcutScreen->shown = 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_optionsShortcutScreen, struct MessageScreen *)->timer = 0;
#else
#line 277
        g_optionsShortcutScreen->timer = 0;
#endif
    }
    goto done;
#ifndef RAGE_NATIVE_SETTINGS
#if !RAGE_NATIVE_SETTINGS
#line 279
#endif
code_13:
    Random_SetMenuChoiceResult(13);
    goto done;
code_12:
    Random_SetMenuChoiceResult(12);
    goto done;
code_14:
    Random_SetMenuChoiceResult(14);
    goto done;
#endif
#if !RAGE_NATIVE_SETTINGS
#line 288
#endif
other:
    handled = 0;
done:
    if (handled == 1) {
        Menu_CommitTabOptionsPage();
    }
    return 0;
}

#ifdef RAGE_NATIVE_SETTINGS
/* The pause menu (Frontend_OpenGameplayFrontend switches to it). Its OPTIONS row opens this page with a switch to
   screen 22 (Menu_RequestOptionsScreen22), as QUIT opens its confirmation with a switch to screen 31. */
enum { PAUSE_MENU_SCREEN = 1 };
extern void SmXlate_SwitchScreen(s32);
#endif

/* Every cartridge binds B on this page here, and the cartridge only consumes it. The native edition goes back to the
   pause menu, as the pause menu's confirmations do (Frontend_HandlePage67Choice, Timed_UpdateTimedScreen). GO BACK
   keeps the cartridge's closing transition, which resumes the match. */
s32 Frontend_ConsumeTabOptionsEvent(void) {
    MarkMenuEventHandled();
#ifdef RAGE_NATIVE_SETTINGS
    if (NativeOptions_TabSubmenuTransitionActive()) {
        return 0;
    }
    Menu_CommitTabOptionsPage();
    /* Entering Screen 22 dropped the match video mode (e.g. 480x360 mode 1) to low-res menu mode 0 and switched
       music in Menu_FinishTabOptionsTransition. Restore the match music and video mode immediately before
       rebuilding the Pause menu so Pause and resumed gameplay never get stuck at low-res ~2x pixelated scale. */
    {
#if __SIZEOF_POINTER__ > 4
        struct ScreenMenuFinishTabOptionsTransition *tab_screen =
            GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *);
#else
        struct ScreenMenuFinishTabOptionsTransition *tab_screen =
            (struct ScreenMenuFinishTabOptionsTransition *)(void *)g_optionsShortcutScreen;
#endif
        int humans = 0;
        int i;
        s32 mode;
        if (tab_screen != 0) {
            if (tab_screen->arena == 0 && SoundElement_GetMusicPlaybackEnabled() != 0) {
                SoundElement_SetMusicPlaybackEnabled(Graphu64_NextRandom() % MUSIC_TRACK_RESULTS_COUNT +
                                                     MUSIC_TRACK_RESULTS_FIRST);
            } else {
                SoundElement_SetMusicPlaybackEnabled(tab_screen->arena);
            }
        }
        for (i = 0; i < 4; ++i) {
            if (g_gameSettings.playerSettings[i].locked == 0 && g_gameSettings.playerSettings[i].enabled == 1) {
                humans++;
            }
        }
        mode = n64c_match_video_mode(g_gameSettings.resolution, humans, Defs_GetMemorySize() != 0x400000);
        g_selectionMessageStage = 0;
        Frontend_ApplyScreenModeValue(mode);
        g_frontendActiveVideoModeIndex = mode;
    }
    SmXlate_SwitchScreen(PAUSE_MENU_SCREEN);
#endif
    return 0;
}

s32 Frontend_DispatchTabOptionsEvent(void *menuActor, s32 eventKind, s32 eventDataOne, s32 eventDataTwo, s32 eventDataThree) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_tabOptionsEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 308
    if (row->handler != 0) {
#endif
#line 309
        do {
            if (row->event == eventKind) {
                actor = menuActor;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(menuActor, eventKind, eventDataOne, eventDataTwo, eventDataThree);
#else
#line 314
                    return row->handler(menuActor, eventKind, eventDataOne, eventDataTwo, eventDataThree);
#endif
#line 315
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 318
        } while (row->handler != 0);
#endif
#line 319
    }
    return 0;
}

#if defined(VERSION_DE)
unsigned int k_FrontendHandletaboptionsshortcutEncodedWords[2] = {
    0x00424034, 0x0042405C,
};
#endif
