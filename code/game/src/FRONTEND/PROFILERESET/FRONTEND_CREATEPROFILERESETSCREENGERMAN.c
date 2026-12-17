#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "include_asm.h"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "FRONTEND/FRONTEND_DISPATCHPROFILERESETEVENT.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#if RAGE_NATIVE_SETTINGS
#include "FRONTEND/TEXT_RENDER.H"
extern int n64c_menu_title_take(void);
extern void n64c_menu_sequence_begin(void); extern void n64c_menu_sequence_end(void);
extern s32 Frontend_HandleProfileResetConfirm(void *, void *, u32, s32);
#endif
#line 17

/* 80408AC4_37.CPP */
#if RAGE_NATIVE_SETTINGS
/* The screen asks for the start button. The port takes any button, so the prompt says so. It is set once, when the
   screen builds its widget. */
void Frontend_PrepareProfileResetPrompt(void *widgetNode) {
    static u8 press_any_button[] = "PRESS ANY BUTTON";
    MenuWidget *widget = widgetNode;
    TextWidget *prompt = (TextWidget *)widget;
    int width, height;
    if (!widgetNode) {
        return;
    }
    N64Eng_GetScreenSize(&width, &height);
#if __SIZEOF_POINTER__ > 4
    /* The array is host data. GUEST_SET of it stores 0 on a 64 bit host and the widget falls back to the ROM string
     * PRESS START, so the word is a pin token. */
    GUEST_SET_WORD(prompt->text, n64c_guest_pin(press_any_button));
#else
    prompt->text = press_any_button;
#endif
    prompt->stringId = -1;
    prompt->align = (prompt->align & ~3) | 1;
    widget->x = 0;
    widget->width = width;
}
#endif
#if defined(VERSION_DE)
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/WORLD.H"
extern void *Cache_AllocateMemory(s32 size);
extern void Player_InitializeProfile(Profile *);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileResetScreen;
#else
#line 27
extern Pulse *g_profileResetScreen;
#endif
extern void Pools_ResetActorPools(void *, s32);
extern void Player_InitializePlayerPool(void *, s32, s32);
extern void Scene_LoadLevelResources(void *, s32, s32);
extern s32 Cache_GetResourceActivityState(void);
extern void Cache_SetResourceActivityState(u32);
extern void Frontend_RequestScreenMode(s32);
extern void Tsmos_DeactivateControllerState(void);
extern void Tsmos_SetIdleTimer(f32);

s32 Frontend_CreateProfileResetScreenGerman(MenuWidget *tree) {
    s32 i;
    Shared_Game *settings;
    Shared_PlayerSettingsRecord *record;
    Shared_MenuObject *object;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_profileResetScreen, Cache_AllocateMemory(sizeof(*GUEST_GET(g_profileResetScreen, Pulse *))));
#else
#line 43
    g_profileResetScreen = Cache_AllocateMemory(sizeof(*g_profileResetScreen));
#endif
    object = &g_playerViewRenderContext.object;
    Pools_ResetActorPools(object, 0);
    Player_InitializePlayerPool(&g_playerViewRenderContext, 0, 0);
    Scene_LoadLevelResources(&g_world, 0, 0);
    if (Cache_GetResourceActivityState() == 0) {
        Cache_SetResourceActivityState(1);
    }
    Frontend_RequestScreenMode(0);
    i = 7;
    Tsmos_DeactivateControllerState();
    record = &object->playerSettings[7];
    do {
        record->enabled = 0;
        i--;
        record--;
    } while (i >= 0);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileResetScreen, Pulse *)->widget = Node_FindWidgetByResourceId(tree, 913);
#else
#line 60
    g_profileResetScreen->widget = Node_FindWidgetByResourceId(tree, 913);
#endif
#if RAGE_NATIVE_SETTINGS
    Frontend_PrepareProfileResetPrompt(Node_FindWidgetByResourceId(tree, 913));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileResetScreen, Pulse *)->phase = 0;
#else
#line 61
    g_profileResetScreen->phase = 0;
#endif
    settings = &g_gameSettings;
    settings->laps = 10;
    settings->players = 10;
    for (i = 0; i < 4; i++) {
        Player_InitializeProfile(&g_localPlayerProfiles[i]);
    }
    Tsmos_SetIdleTimer(0.0f);
    return 0;
}
#endif

/* 8043962C_2.CPP */
/* Releases the object g_profileResetScreen holds through Cache_FreeMemory, clears g_profileResetScreen and returns zero. */

extern void Tsmos_ActivateControllerState(void);

/* On event 3 with value 0xD, calls MarkMenuEventHandled and SmXlate_SwitchScreen with 3. Returns zero. */
extern void MarkMenuEventHandled(void);

extern void SmXlate_SwitchScreen(s32);

s32 Frontend_FreeProfileResetScreen(void) {
#if __SIZEOF_POINTER__ > 4
    extern N64cGuestPtr g_profileResetScreen;
#else
#line 84
    extern Pulse *g_profileResetScreen;
#endif
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_profileResetScreen, Pulse *));
#else
#line 85
    Cache_FreeMemory(g_profileResetScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_profileResetScreen, 0);
#else
#line 86
    g_profileResetScreen = 0;
#endif
    return 0;
}

/* Advances a sine-driven pulse phase and writes the resulting display intensity byte. */
s32 Frontend_PulseProfileResetWidget(s32 unused0, s32 unused1, s32 phaseStep) {
#if __SIZEOF_POINTER__ > 4
    extern N64cGuestPtr g_profileResetScreen;
#else
#line 92
    extern Pulse *g_profileResetScreen;
#endif
#if RAGE_NATIVE_SETTINGS
    if (n64c_menu_title_take()) {
        enum { CONTROLLER_INPUT = 3 << 16, START_BUTTON = 13 };
        return Frontend_HandleProfileResetConfirm(0, 0, CONTROLLER_INPUT, START_BUTTON);
    }
#endif
#line 91
    if (g_selectionMessageStage >= 2) {
        return 0;
    }
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileResetScreen, Pulse *)->phase += phaseStep;
#else
#line 95
    g_profileResetScreen->phase += phaseStep;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_profileResetScreen, Pulse *)->light, struct WidgetFlagsView *)->alpha = (u32)(Math_Cosf(GUEST_GET(g_profileResetScreen, Pulse *)->phase * 0.005f) * 100.0f + 150.0f);
#else
#line 96
    g_profileResetScreen->light->alpha = (u32)(Math_Cosf(g_profileResetScreen->phase * 0.005f) * 100.0f + 150.0f);
#endif
#line 115
    return 0;
}

s32 Frontend_HandleProfileResetConfirm(void *first, void *second, u32 event, s32 value) {
    if ((event >> 16) == 3) {
        if (value != 13) {
            return 0;
        }
#if RAGE_NATIVE_SETTINGS
        n64c_menu_sequence_end();
#endif
#line 123
        MarkMenuEventHandled();
        SmXlate_SwitchScreen(3);
    }
    return 0;
}

s32 Frontend_AcknowledgeProfileResetEvent(void) {
    MarkMenuEventHandled();
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 ProfileReset_ReturnUnhandledEvent(void) {
    return 0;
}

/* Dispatches event eventId through this file's resident event table g_profileResetEventTable: the first row whose event equals eventId and whose actor kind equals the widget's kind, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

s32 Frontend_DispatchProfileResetEvent(Shared_Body *widget, s32 eventId, s32 eventData0, s32 eventData1, s32 eventData2) {
    const ResidentEventHandlerEntry *row = g_profileResetEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 145
    if (row->handler != 0) {
#endif
#line 146
        do {
            if (row->event == eventId) {
                if ((row->actorKind == widget->kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(widget, eventId, eventData0, eventData1, eventData2);
#else
#line 149
                    return row->handler(widget, eventId, eventData0, eventData1, eventData2);
#endif
#line 150
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 153
        } while (row->handler != 0);
#endif
#line 154
    }
    return 0;
}
