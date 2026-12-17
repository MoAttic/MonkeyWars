#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "include_asm.h"
#include "COMMON/PLAYERPROFILES.H"
#if RAGE_NATIVE_SETTINGS
extern void Frontend_PrepareProfileResetPrompt(void *widget);
#endif

#if defined(VERSION_EU_X)
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/WORLD.H"
extern void *Cache_AllocateMemory(s32 size);
extern void Player_InitializeProfile(Profile *);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileResetScreen;
#else
#line 11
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

s32 Frontend_CreateProfileResetScreenExtended(MenuWidget *tree) {
    s32 i;
    Shared_Game *settings;
    Shared_PlayerSettingsRecord *record;
    Shared_MenuObject *object;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_profileResetScreen, Cache_AllocateMemory(sizeof(*GUEST_GET(g_profileResetScreen, Pulse *))));
#else
#line 27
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
    GUEST_GET(g_profileResetScreen, Pulse *)->widget = Node_FindWidgetByResourceId(tree, 923);
#else
#line 44
    g_profileResetScreen->widget = Node_FindWidgetByResourceId(tree, 923);
#endif
#if RAGE_NATIVE_SETTINGS
    Frontend_PrepareProfileResetPrompt(Node_FindWidgetByResourceId(tree, 923));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileResetScreen, Pulse *)->phase = 0;
#else
#line 45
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
