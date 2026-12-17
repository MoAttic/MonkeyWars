#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/FRONTEND_RESOURCE_LOAD_STATE.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "FRONTEND/NODE_FINDWIDGETBYRESOURCEID.H"
#include "COMMON/PLAYERPROFILES.H"
#if RAGE_NATIVE_SETTINGS
extern void Frontend_PrepareProfileResetPrompt(void *widget);
#endif

/* 8040B45C_17.CPP */
#if defined(VERSION_DE)
unsigned char g_FrontendCreateprofileresetscreeneuropeanTrailingBytes[4] = { 0x8C, 0x48, 0x00, 0x08 };
#endif

/* 8040B45C_8.CPP */
#if !(defined(VERSION_DE) || defined(VERSION_EU))
/* Points a field's text at the label for the state word g_frontendResourceLoadStage: one of 3 strings through the jump table
   jtbl_Frontend_SelectPakActionLabel for states 0 to 4, and s_nodeDefaultFieldText for any other state. Returns zero. */

s32 Frontend_SelectPakActionLabel(struct PakActionLabelView *field) {
    u32 state = g_frontendResourceLoadStage;

    if (state >= 5) {
        goto state_other;
    }
    switch (state) {
        case 0: goto state_other;
        case 1: goto case_3;
        case 2: goto case_3;
        case 3: goto case_1;
        case 4: goto case_2;
        }
state_other:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, s_nodeDefaultFieldText);
#else
#line 34
    field->text = s_nodeDefaultFieldText;
#endif
#line 35
    goto done;
case_1:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, s_nodeDefaultFieldText);
#else
#line 37
    field->text = s_nodeDefaultFieldText;
#endif
#line 38
    goto done;
case_2:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, s_nodeDefaultFieldText);
#else
#line 40
    field->text = s_nodeDefaultFieldText;
#endif
#line 41
    goto done;
case_3:
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(field->text, s_nodeAlternateFieldText);
#else
#line 43
    field->text = s_nodeAlternateFieldText;
#endif
#line 44
done:
    return 0;
}
#endif

#if defined(VERSION_US)
unsigned int k_FrontendCreateprofileresetscreeneuropeanEncodedWordsBlock1[1] = {
    0x00009608,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_FrontendCreateprofileresetscreeneuropeanEncodedWords[1] = {
    0x0043D414,
};
#endif

/* 8042FBEC_9.CPP */
#if defined(VERSION_EU)
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/WORLD.H"
extern void *Cache_AllocateMemory(s32 size);
extern void Player_InitializeProfile(Profile *);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_profileResetScreen;
#else
#line 92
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

s32 Frontend_CreateProfileResetScreenEuropean(MenuWidget *tree) {
    s32 i;
    Shared_Game *settings;
    Shared_PlayerSettingsRecord *record;
    Shared_MenuObject *object;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_profileResetScreen, Cache_AllocateMemory(sizeof(*GUEST_GET(g_profileResetScreen, Pulse *))));
#else
#line 108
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
    GUEST_GET(g_profileResetScreen, Pulse *)->widget = Node_FindWidgetByResourceId(tree, 919);
#else
#line 125
    g_profileResetScreen->widget = Node_FindWidgetByResourceId(tree, 919);
#endif
#if RAGE_NATIVE_SETTINGS
    Frontend_PrepareProfileResetPrompt(Node_FindWidgetByResourceId(tree, 919));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_profileResetScreen, Pulse *)->phase = 0;
#else
#line 126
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
