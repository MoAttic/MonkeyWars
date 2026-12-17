#include "PORT/STORAGE_VIEW.H"
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
#include "FRONTEND/FRONTEND_DISPATCHOPTIONSPAGEEVENT.H"

/* Dispatches event eventKind through this file's 12-byte handler table, whose rows hold an event at g_gameOptionsEventKinds, an actor kind at g_gameOptionsActorKinds and a handler at g_gameOptionsEventHandlers: the first row whose event equals eventKind and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*GameOptionsEventHandler)(void *, s32, s32, s32, s32);


extern GameOptionsEventHandler g_gameOptionsEventHandlers;




s32 Frontend_DispatchOptionsPageEvent(void *menuActor, s32 eventKind, s32 eventDataOne, s32 eventDataTwo, s32 eventDataThree) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_gameOptionsEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 28
    if (row->handler != 0) {
#endif
#line 29
        do {
            if (row->event == eventKind) {
                actor = menuActor;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(menuActor, eventKind, eventDataOne, eventDataTwo, eventDataThree);
#else
#line 34
                    return row->handler(menuActor, eventKind, eventDataOne, eventDataTwo, eventDataThree);
#endif
#line 35
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 38
        } while (row->handler != 0);
#endif
#line 39
    }
    return 0;
}

#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
#include "FRONTEND/GAME_OPTIONS_LABELS.H"
#include "TYPES.H"

/* Builds screen state g_gameOptionsScreenState: allocates its 0x10 bytes, registers resources (0x1BD - OPTIONS_RESOURCE_SHIFT) and (0x1C2 - OPTIONS_RESOURCE_SHIFT),
   creates list 0x1BB/0x1BC at 0x4 with the three texts gameOptionsLabel(0), gameOptionsLabel(1) and gameOptionsLabel(2) and
   selects byte 0x1B of the settings g_gameSettings, creates list (0x1BE - OPTIONS_RESOURCE_SHIFT)/(0x1BF - OPTIONS_RESOURCE_SHIFT) at 0x8 with gameOptionsLabel(3),
   plus gameOptionsLabel(4) and gameOptionsLabel(5) unless Defs_GetMemorySize reports 0x400000, and selects settings byte
   0x580, creates the 0x80-step slider (0x1C0 - OPTIONS_RESOURCE_SHIFT)/(0x1C1 - OPTIONS_RESOURCE_SHIFT) at 0x0 set to the settings word at 0x10,
   registers (0x1C3 - OPTIONS_RESOURCE_SHIFT) and (0x1C4 - OPTIONS_RESOURCE_SHIFT), clears the word at 0xC, resets through Tsmos_DeactivateControllerState and returns
   zero. */
struct SliderScreen {
    s32 slider;
    s32 first_list;
    s32 second_list;
    s32 state;
};

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameOptionsScreenState;
#else
#line 79
extern GUEST_PTR_FIELD(void *) g_gameOptionsScreenState;
#define g_gameOptionsScreenState STORAGE_VIEW(g_gameOptionsScreenState, struct SliderScreen *)
#endif
typedef struct SliderSettings { char pad0[0x10]; s32 value; char pad14[7]; u8 first; char pad1C[0x564]; u8 second; } SliderSettings;
extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, SliderSettings)
extern void *Cache_AllocateMemory(s32 size);
extern void SmpButton_WrapButtonWidget(s32);
extern void *SmpButton_CreateListWidget(s32, s32);
extern void SmpButton_AppendListText(void *, char *);
extern void SmpButton_SelectListEntry(void *, s32);
extern s32 Defs_GetMemorySize(void);
extern void *SmpSlider_CreateSliderWidget(s32, s32, s32);
extern void SmpSlider_SetSliderItem(void *, s32);
extern void Tsmos_DeactivateControllerState(void);


s32 Frontend_CreateGameOptionsScreen(void) {

    SliderSettings *settings;
#ifndef RAGE_NATIVE_SETTINGS
#if !RAGE_NATIVE_SETTINGS
#line 77
#endif
    s32 list;
#endif
#if !RAGE_NATIVE_SETTINGS
#line 78
#endif
    s32 slider;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_gameOptionsScreenState, Cache_AllocateMemory(16));
#else
#line 81
    g_gameOptionsScreenState = Cache_AllocateMemory(16);
#endif
    SmpButton_WrapButtonWidget((445 - OPTIONS_RESOURCE_SHIFT));
#ifdef RAGE_NATIVE_SETTINGS
    NativeOptions_WrapGatewayRows(GAME_PAGE_COMPACT_OPTIONS);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->first_list = 0;
#else
#line 85
    g_gameOptionsScreenState->first_list = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->second_list = 0;
#else
#line 86
    g_gameOptionsScreenState->second_list = 0;
#endif
    settings = &g_gameSettings;
#else
#if !RAGE_NATIVE_SETTINGS
#line 86
#endif
    SmpButton_WrapButtonWidget((450 - OPTIONS_RESOURCE_SHIFT));
#if !RAGE_NATIVE_SETTINGS
#line 88
#endif
    if (OPTIONS_HAS_FIRST_LIST) {
    list = GUEST_WORD(int, SmpButton_CreateListWidget(443, 444));
#if __SIZEOF_POINTER__ > 4
    {s32 *handle = &GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->first_list; *handle = list;}
#else
#line 91
    {s32 *handle = &g_gameOptionsScreenState->first_list; *handle = list;}
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_PTR(GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->first_list, void *), gameOptionsLabel(0));
#else
#line 92
    SmpButton_AppendListText(GUEST_PTR(g_gameOptionsScreenState->first_list, void *), gameOptionsLabel(0));
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_PTR(GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->first_list, void *), gameOptionsLabel(1));
#else
#line 93
    SmpButton_AppendListText(GUEST_PTR(g_gameOptionsScreenState->first_list, void *), gameOptionsLabel(1));
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_PTR(GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->first_list, void *), gameOptionsLabel(2));
#else
#line 94
    SmpButton_AppendListText(GUEST_PTR(g_gameOptionsScreenState->first_list, void *), gameOptionsLabel(2));
#endif
    settings = &g_gameSettings;
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_PTR(GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->first_list, void *), settings->first);
#else
#line 96
    SmpButton_SelectListEntry(GUEST_PTR(g_gameOptionsScreenState->first_list, void *), settings->first);
#endif
    }
#if !RAGE_NATIVE_SETTINGS
#line 98
#endif
    list = GUEST_WORD(int, SmpButton_CreateListWidget((446 - OPTIONS_RESOURCE_SHIFT), (447 - OPTIONS_RESOURCE_SHIFT)));
#if __SIZEOF_POINTER__ > 4
    {s32 *handle = &GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->second_list; *handle = list;}
#else
#line 100
    {s32 *handle = &g_gameOptionsScreenState->second_list; *handle = list;}
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_AppendListText(GUEST_PTR(GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->second_list, void *), gameOptionsLabel(3));
#else
#line 101
    SmpButton_AppendListText(GUEST_PTR(g_gameOptionsScreenState->second_list, void *), gameOptionsLabel(3));
#endif
    if (Defs_GetMemorySize() != 0x400000) {
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_PTR(GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->second_list, void *), gameOptionsLabel(4));
#else
#line 103
        SmpButton_AppendListText(GUEST_PTR(g_gameOptionsScreenState->second_list, void *), gameOptionsLabel(4));
#endif
#if __SIZEOF_POINTER__ > 4
        SmpButton_AppendListText(GUEST_PTR(GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->second_list, void *), gameOptionsLabel(5));
#else
#line 104
        SmpButton_AppendListText(GUEST_PTR(g_gameOptionsScreenState->second_list, void *), gameOptionsLabel(5));
#endif
    }
#if !RAGE_NATIVE_SETTINGS
#line 106
#endif
    if (!OPTIONS_HAS_FIRST_LIST) settings = &g_gameSettings;
#if !RAGE_NATIVE_SETTINGS
#line 108
#endif
#if __SIZEOF_POINTER__ > 4
    SmpButton_SelectListEntry(GUEST_PTR(GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->second_list, void *), settings->second);
#else
#line 109
    SmpButton_SelectListEntry(GUEST_PTR(g_gameOptionsScreenState->second_list, void *), settings->second);
#endif
#endif
    slider = GUEST_WORD(int, SmpSlider_CreateSliderWidget((448 - OPTIONS_RESOURCE_SHIFT), (449 - OPTIONS_RESOURCE_SHIFT), 128));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->slider = slider;
#else
#line 112
    g_gameOptionsScreenState->slider = slider;
#endif

    SmpSlider_SetSliderItem(GUEST_PTR(slider, void *), settings->value);
    SmpButton_WrapButtonWidget((451 - OPTIONS_RESOURCE_SHIFT));
    SmpButton_WrapButtonWidget((452 - OPTIONS_RESOURCE_SHIFT));
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_gameOptionsScreenState, struct SliderScreen *)->state = 0;
#else
#line 117
    g_gameOptionsScreenState->state = 0;
#endif
    Tsmos_DeactivateControllerState();
    return 0;
}
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_GAME_FRONTEND_CREATEGAMEOPTIONSSCREEN_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_GAME_FRONTEND_CREATEGAMEOPTIONSSCREEN_C.H"
#endif
#endif
/* end of guest layout checks */
