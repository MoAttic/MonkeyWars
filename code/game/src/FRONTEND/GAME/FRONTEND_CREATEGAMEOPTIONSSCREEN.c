#include "PORT/STORAGE_VIEW.H"
#include "PORT/UI_OPTIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
#include "FRONTEND/FRONTEND_DISPATCHOPTIONSPAGEEVENT.H"

/* Dispatches event eventKind through this file's 12-byte handler table, whose rows hold an event at g_gameOptionsEventKinds, an actor kind at g_gameOptionsActorKinds and a handler at g_gameOptionsEventHandlers: the first row whose event equals eventKind and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from ENG_DispatchNumericWidgetEvent. */

typedef s32 (*GameOptionsEventHandler)(void *, s32, s32, s32, s32);


extern GameOptionsEventHandler g_gameOptionsEventHandlers;




s32 Frontend_DispatchOptionsPageEvent(void *menuActor, s32 eventKind, s32 eventDataOne, s32 eventDataTwo, s32 eventDataThree) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_gameOptionsEventTable;

    if (((uintptr_t)(row->handler))!= 0) {
#line 29
        do {
            if (row->event == eventKind) {
                actor = menuActor;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return ((ResidentEventHandler)(row->handler))(menuActor, eventKind, eventDataOne, eventDataTwo, eventDataThree);
#line 35
                }
            }
            row++;
        } while (((uintptr_t)(row->handler))!= 0);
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
    void *slider;
    s32 first_list;
    s32 second_list;
    s32 state;
};

extern void *g_gameOptionsScreenState;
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
    void *slider;

    ((g_gameOptionsScreenState) = (Cache_AllocateMemory(sizeof(struct SliderScreen))));
    SmpButton_WrapButtonWidget((445 - OPTIONS_RESOURCE_SHIFT));
    UI_Options_WrapGatewayRows(GAME_PAGE_COMPACT_OPTIONS);
    ((struct SliderScreen *)(g_gameOptionsScreenState))->first_list = 0;
    ((struct SliderScreen *)(g_gameOptionsScreenState))->second_list = 0;
    settings = &g_gameSettings;
    slider = ((void *)(SmpSlider_CreateSliderWidget((448 - OPTIONS_RESOURCE_SHIFT), (449 - OPTIONS_RESOURCE_SHIFT), 128)));
    ((struct SliderScreen *)(g_gameOptionsScreenState))->slider = slider;

    SmpSlider_SetSliderItem(((void *)(slider)), settings->value);
    SmpButton_WrapButtonWidget((451 - OPTIONS_RESOURCE_SHIFT));
    SmpButton_WrapButtonWidget((452 - OPTIONS_RESOURCE_SHIFT));
    ((struct SliderScreen *)(g_gameOptionsScreenState))->state = 0;
    Tsmos_DeactivateControllerState();
    return 0;
}
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
