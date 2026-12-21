#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
extern int Graphu64_NextRandom(void);
#include "include_asm.h"
#include "COMMON/SCREEN.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "FRONTEND/WIDGET_FINDWIDGETATPOINT.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "TYPES.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "FRONTEND/MENU_IMAGE.H"
#include "FRONTEND/EQUIP_ACTIVATEEQUIPMENTPANEL.H"
#include "FRONTEND/PLAYER.H"
#include "gbi.h"

/* 800E1FC0.CPP */
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_PlayerWords2_Player.c */
const float g_PlayerWords2[1] = {
    1.0f,
};
#endif

/* 800E1FC4.CPP */
const float g_PlayerWords1[7] = {
    0.0035f, 5.0f, -1.0e+02f, 28.0f, 12.0f, -3.0f,
    -18.0f,
};

/* 8043A0B0_6.CPP */

/* Player_CreateFourPlayerResults_Player.CPP */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_equipmentAndResultsScreen;
#else
#line 35
extern GUEST_PTR_FIELD(void *) g_equipmentAndResultsScreen;
#define g_equipmentAndResultsScreen STORAGE_VIEW(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)
#endif
extern unsigned char g_playerSettings[];
#define g_playerSettings STORAGE_VIEW(g_playerSettings, Shared_PlayerSettingsRecord [])
extern struct PlayerSettingsOptionRow g_characterPortraitRecords[];
extern struct StateFlags g_equipmentPanelWidgetIds[][19];
extern f32 g_fourPlayerBadgeScale;
extern void *Cache_AllocateMemory(s32 size);
extern void *SmpOverlay_CreateOverlayNode(void *, s32);
extern void SmpOverlay_ShowSlotById(void *, s32, s32);
extern MenuWidget *Node_FindWidgetByResourceId(void *, s32);
extern void Widget_SetWidgetFlag08(MenuWidget *, s32);
extern s32 Key_FindKeyIndex(s32);
extern void *SmpFlicker_CreateFlickerWidget(s32, s32);
extern void Tsmos_DeactivateControllerState(void);
extern struct StateFlags g_equipmentPrimaryWidgetIds[][19];
extern s32 SmpFlicker_IsFlickerIdle(void *);
extern void SmpFlicker_RestoreFlickerValue(void *);
extern void SmpFlicker_StartFlicker(void *, int);
extern void SmXlate_SwitchScreen(s32);
extern void Tsmos_ActivateControllerState(void);

/* Construct the four-player results/loadout menu and animate its panels into view. */
s32 Player_CreateFourPlayerResults(void *window) {
#if defined(VERSION_DE)
    enum { slotResource = 198, leftResource = 204, rightResource = 244,
           titleResource = 201, messageResource = 199 };
#elif defined(VERSION_EU_X)
    enum { slotResource = 204, leftResource = 210, rightResource = 250,
           titleResource = 207, messageResource = 205 };
#else
    enum { slotResource = 200, leftResource = 206, rightResource = 246,
           titleResource = 203, messageResource = 201 };
#endif
    s32 player;
    s32 delta;
    struct FourPlayerResultsScreen *screen;
    MenuWidget *widget;
    MenuWidget *bar;
    s32 row;
    CVector3 scale;
    Shared_PlayerSettingsRecord *config;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_equipmentAndResultsScreen, Cache_AllocateMemory(sizeof(struct FourPlayerResultsScreen)));
#else
#line 76
    g_equipmentAndResultsScreen = Cache_AllocateMemory(sizeof(struct FourPlayerResultsScreen));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->window, window);
#else
#line 77
    g_equipmentAndResultsScreen->window = window;
#endif
#line 78
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->menu, SmpOverlay_CreateOverlayNode(window, 4));
#else
#line 78
    g_equipmentAndResultsScreen->menu = SmpOverlay_CreateOverlayNode(window, 4);
#endif
#line 79
    SmpOverlay_ShowSlotById(window, 0, slotResource);
    SmpOverlay_ShowSlotById(window, 1, slotResource);
    SmpOverlay_ShowSlotById(window, 2, slotResource);
    SmpOverlay_ShowSlotById(window, 3, slotResource);
    scale.x = g_fourPlayerBadgeScale;
    scale.y = g_fourPlayerBadgeScale;
    scale.z = g_fourPlayerBadgeScale;
    for (player = 0; player < 4; player++) {
        Shared_PlayerSettingsRecord *config;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->panels[player].state = 0;
#else
#line 88
        g_equipmentAndResultsScreen->panels[player].state = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->panels[player].selection = 5;
#else
#line 89
        g_equipmentAndResultsScreen->panels[player].selection = 5;
#endif
#if __SIZEOF_POINTER__ > 4
        bar = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->window, void *), g_equipmentPanelWidgetIds[player][1].value);
#else
#line 90
        bar = Node_FindWidgetByResourceId(g_equipmentAndResultsScreen->window, g_equipmentPanelWidgetIds[player][1].value);
#endif
#line 91
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->panels[player].item, bar);
#else
#line 91
        g_equipmentAndResultsScreen->panels[player].item = bar;
#endif
#line 92
        bar->alpha = 100;
        Widget_SetWidgetFlag08(bar, 0);
#if __SIZEOF_POINTER__ > 4
        widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->window, void *), g_equipmentPanelWidgetIds[player][0].value);
#else
#line 94
        widget = Node_FindWidgetByResourceId(g_equipmentAndResultsScreen->window, g_equipmentPanelWidgetIds[player][0].value);
#endif
#line 95
        widget->alpha = 110;
        config = &g_playerSettings[player];
        if (config->enabled == 1) {
            row = Key_FindKeyIndex(config->character);
            scale.x = g_characterPortraitRecords[row].scale[player];
            scale.y = g_characterPortraitRecords[row].scale[player];
            scale.z = g_characterPortraitRecords[row].scale[player];
#if __SIZEOF_POINTER__ > 4
            Preview_InitModelPreview(&GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->panels[player], 9, config->character + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[player], g_characterPortraitRecords[row].distance[player], g_characterPortraitRecords[row].light[player]);
#else
#line 102
            Preview_InitModelPreview(&g_equipmentAndResultsScreen->panels[player], 9, config->character + 911, 75, 24000, scale, g_characterPortraitRecords[row].position[player], g_characterPortraitRecords[row].distance[player], g_characterPortraitRecords[row].light[player]);
#endif
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->state = 1;
#else
#line 105
    g_equipmentAndResultsScreen->state = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->timer = 4;
#else
#line 106
    g_equipmentAndResultsScreen->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, Node_FindWidgetByResourceId(window, leftResource));
#else
#line 107
    g_equipmentAndResultsScreen->leftArrow = Node_FindWidgetByResourceId(window, leftResource);
#endif
#line 108
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->x = (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->x - (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->width;
#else
#line 108
    g_equipmentAndResultsScreen->leftArrow->x = (u16)g_equipmentAndResultsScreen->leftArrow->x - (u16)g_equipmentAndResultsScreen->leftArrow->width;
#endif
#line 109
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftStep = GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->width / 4;
#else
#line 109
    g_equipmentAndResultsScreen->leftStep = g_equipmentAndResultsScreen->leftArrow->width / 4;
#endif
#line 110
#if __SIZEOF_POINTER__ > 4
    delta = GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->width - GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftStep * 4;
#else
#line 110
    delta = g_equipmentAndResultsScreen->leftArrow->width - g_equipmentAndResultsScreen->leftStep * 4;
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->x = (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->x + delta;
#else
#line 111
    g_equipmentAndResultsScreen->leftArrow->x = (u16)g_equipmentAndResultsScreen->leftArrow->x + delta;
#endif
#line 112
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, Node_FindWidgetByResourceId(window, rightResource));
#else
#line 112
    g_equipmentAndResultsScreen->rightArrow = Node_FindWidgetByResourceId(window, rightResource);
#endif
#line 113
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->x = (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->x + (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->width;
#else
#line 113
    g_equipmentAndResultsScreen->rightArrow->x = (u16)g_equipmentAndResultsScreen->rightArrow->x + (u16)g_equipmentAndResultsScreen->rightArrow->width;
#endif
#line 114
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightStep = GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->width / 4;
#else
#line 114
    g_equipmentAndResultsScreen->rightStep = g_equipmentAndResultsScreen->rightArrow->width / 4;
#endif
#line 115
#if __SIZEOF_POINTER__ > 4
    delta = GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->width - GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightStep * 4;
#else
#line 115
    delta = g_equipmentAndResultsScreen->rightArrow->width - g_equipmentAndResultsScreen->rightStep * 4;
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->x = (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->x - delta;
#else
#line 116
    g_equipmentAndResultsScreen->rightArrow->x = (u16)g_equipmentAndResultsScreen->rightArrow->x - delta;
#endif
#line 117
    Node_FindWidgetByResourceId(window, titleResource)->alpha = 110;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->resource, SmpFlicker_CreateFlickerWidget(messageResource, 0xFF));
#else
#line 118
    g_equipmentAndResultsScreen->resource = SmpFlicker_CreateFlickerWidget(messageResource, 0xFF);
#endif
#line 119
    widget = Node_FindWidgetByResourceId(window, messageResource);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->message, widget);
#else
#line 120
    g_equipmentAndResultsScreen->message = widget;
#endif
#line 121
    Widget_SetWidgetFlag08(widget, 0);
#if __SIZEOF_POINTER__ > 4
    screen = GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *);
#else
#line 122
    screen = g_equipmentAndResultsScreen;
#endif
    for (player = 0; player < 4; player++) {
        config = &g_playerSettings[player];
        if (config->enabled == 1) {
            switch (config->character) {
            case 14:
            case 17:
            case 18:
                screen->panels[player].mode = 0;
                break;
            default:
                screen->panels[player].mode = 2;
                break;
            }
        }
    }
    Frontend_ResetEquipmentFromCharacter();
    for (player = 0; player < 4; player++) {
        config = &g_playerSettings[player];
        if (config->enabled == 1) {
            Equip_ActivateEquipmentPanel(player);
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->next = -1;
#else
#line 145
    g_equipmentAndResultsScreen->next = -1;
#endif
    Tsmos_DeactivateControllerState();
    return 0;
}

extern s32 Frontend_InitModelPreviewTransform(void *, s32, CVector3, CVector3);
extern void Frontend_SetPreviewRotation(void *, CVector3);
extern void Frontend_SetPreviewRotationSpeed(void *, CVector3);
#if defined(VERSION_EU)
/* eu keeps these two floats elsewhere: g_matchResult5027TextEu/g_matchResult5011TextEu name its string tables */
#define g_matchResult5027TextEu g_fourPlayerBadgeScaleEu
#define g_matchResult5011TextEu g_fourPlayerBadgeSecondYEu
#endif
extern f32 g_matchResult5027TextEu;
extern f32 g_fourPlayerBadgeAngularVelocity;
extern f32 g_matchResult5011TextEu;
extern f32 g_fourPlayerBadgeUpperY;
extern f32 g_fourPlayerBadgeLowerY;
/* Initialize four rotating result badges and reveal enabled player cards. */
s32 Player_StartFourPlayerResults(void) {
    CVector3 scale;
    CVector3 position;
    CVector3 rotation;
    CVector3 angularVelocity;
    struct FourPlayerResultsScreen *screen;
    MenuWidget *widget;
    s32 i;
    s32 baseAngle;
    s32 badgeOffset;
    Shared_PlayerSettingsRecord *config;
    Tsmos_SetModeOneFlag(1);
    i = 0;
    badgeOffset = ((ptrdiff_t)offsetof(struct FourPlayerResultsScreen, badges));
    scale.x = g_matchResult5027TextEu;
    scale.y = g_matchResult5027TextEu;
    scale.z = g_matchResult5027TextEu;
    rotation.x = 0;
    rotation.y = 0;
    rotation.z = 0;
    angularVelocity.x = 0;
    angularVelocity.z = 0;
    position.x = 0;
    position.y = 0;
    angularVelocity.y = g_fourPlayerBadgeAngularVelocity;
    position.z = g_fourPlayerBadgeDepth;
    baseAngle = i;
    for (; i < 4; i++) {
        switch (i) {
        case 0:
            position.y = g_fourPlayerBadgeBaseY;
            break;
        case 1:
            position.y = g_matchResult5011TextEu;
            break;
        case 2:
            position.y = g_fourPlayerBadgeUpperY;
            break;
        case 3:
            position.y = g_fourPlayerBadgeLowerY;
            break;
        }
        rotation.y = (f32)(baseAngle + Graphu64_NextRandom() % 10);
        baseAngle += 45;
#if __SIZEOF_POINTER__ > 4
        Frontend_InitModelPreviewTransform((u8 *)GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *) + badgeOffset, 0, scale, position);
#else
#line 208
        Frontend_InitModelPreviewTransform((u8 *)g_equipmentAndResultsScreen + badgeOffset, 0, scale, position);
#endif
#if __SIZEOF_POINTER__ > 4
        Frontend_SetPreviewRotation((u8 *)GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *) + badgeOffset, rotation);
#else
#line 209
        Frontend_SetPreviewRotation((u8 *)g_equipmentAndResultsScreen + badgeOffset, rotation);
#endif
#if __SIZEOF_POINTER__ > 4
        Frontend_SetPreviewRotationSpeed((u8 *)GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *) + badgeOffset, angularVelocity);
#else
#line 210
        Frontend_SetPreviewRotationSpeed((u8 *)g_equipmentAndResultsScreen + badgeOffset, angularVelocity);
#endif
#if __SIZEOF_POINTER__ > 4
        badgeOffset += sizeof(((struct FourPlayerResultsScreen *)0)->badges[0]);
#else
#line 211
        badgeOffset += sizeof(g_equipmentAndResultsScreen->badges[0]);
#endif
    }
    for (i = 0; i < 4; i++) {
        config = &g_playerSettings[i];
        if (config->enabled == 1) {
#if __SIZEOF_POINTER__ > 4
            widget = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->window, void *), g_fourPlayerResultsWidgetIds[i * 38]);
#else
#line 216
            widget = Node_FindWidgetByResourceId(g_equipmentAndResultsScreen->window, g_fourPlayerResultsWidgetIds[i * 38]);
#endif
#line 217
            Widget_SetWidgetFlag40(widget, 0);
            widget->alpha = 35;
#if __SIZEOF_POINTER__ > 4
            screen = GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *);
#else
#line 219
            screen = g_equipmentAndResultsScreen;
#endif
            switch (screen->panels[i].mode) {
            case 0:
                Frontend_SelectEquipmentColumn(i, screen->panels[i].selection = 5);
                break;
            case 1:
                screen->panels[i].selection = 0;
                Frontend_SelectEquipmentColumn(i, 0);
                break;
            case 2:
                screen->panels[i].selection = 0;
                Frontend_SelectEquipmentColumn(i, 0);
                break;
            }
        }
    }
    SoundElement_PlayFlatSound(3704);
    return 0;
}

/* Advance the four-player results screen one frame: slide the arrows, count the timer down, step the state. */
s32 Player_UpdateFourPlayerResults(void) {
    s32 i;
    s32 player;
    s32 left;
    s32 timer;
    struct FourPlayerResultsScreen *screen;
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->state) {
#else
#line 246
    switch (g_equipmentAndResultsScreen->state) {
#endif
    case 1:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->x = (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->x + (u16)GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftStep;
#else
#line 248
        g_equipmentAndResultsScreen->leftArrow->x = (u16)g_equipmentAndResultsScreen->leftArrow->x + (u16)g_equipmentAndResultsScreen->leftStep;
#endif
#line 249
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->x = (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->x - (u16)GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightStep;
#else
#line 249
        g_equipmentAndResultsScreen->rightArrow->x = (u16)g_equipmentAndResultsScreen->rightArrow->x - (u16)g_equipmentAndResultsScreen->rightStep;
#endif
#line 250
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->timer--;
#else
#line 250
        g_equipmentAndResultsScreen->timer--;
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->timer <= 0) {
#else
#line 251
        if (g_equipmentAndResultsScreen->timer <= 0) {
#endif
            SoundElement_PlayFlatSound(3705);
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->message, MenuWidget *), 1);
#else
#line 253
            Widget_SetWidgetFlag08(g_equipmentAndResultsScreen->message, 1);
#endif
#line 254
#if __SIZEOF_POINTER__ > 4
            SmpFlicker_StartFlicker(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->resource, void *), 4);
#else
#line 254
            SmpFlicker_StartFlicker(g_equipmentAndResultsScreen->resource, 4);
#endif
#line 255
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->state = 4;
#else
#line 255
            g_equipmentAndResultsScreen->state = 4;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->timer = 4;
#else
#line 256
            g_equipmentAndResultsScreen->timer = 4;
#endif
        }
        break;
    case 2:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->x = (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftArrow, MenuWidget *)->x - (u16)GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->leftStep;
#else
#line 260
        g_equipmentAndResultsScreen->leftArrow->x = (u16)g_equipmentAndResultsScreen->leftArrow->x - (u16)g_equipmentAndResultsScreen->leftStep;
#endif
#line 261
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->x = (u16)GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightArrow, MenuWidget *)->x + (u16)GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->rightStep;
#else
#line 261
        g_equipmentAndResultsScreen->rightArrow->x = (u16)g_equipmentAndResultsScreen->rightArrow->x + (u16)g_equipmentAndResultsScreen->rightStep;
#endif
#line 262
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->timer--;
#else
#line 262
        g_equipmentAndResultsScreen->timer--;
#endif
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->timer <= 0) {
#else
#line 263
        if (g_equipmentAndResultsScreen->timer <= 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->state = 3;
#else
#line 264
            g_equipmentAndResultsScreen->state = 3;
#endif
            MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
            SmXlate_SwitchScreen(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->next);
#else
#line 266
            SmXlate_SwitchScreen(g_equipmentAndResultsScreen->next);
#endif
            return 0;
        }
        break;
    case 3:
        Tsmos_ActivateControllerState();
        return 0;
    case 4:
#if __SIZEOF_POINTER__ > 4
        screen = GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *);
#else
#line 274
        screen = g_equipmentAndResultsScreen;
#endif
        timer = screen->timer;
        left = timer - 1;
        if (left >= 0) {
            left = timer - (timer < left ^ 1);
        } else {
            left = 0;
        }
        screen->timer = left;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->timer <= 0) {
#else
#line 283
        if (g_equipmentAndResultsScreen->timer <= 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            if (SmpFlicker_IsFlickerIdle(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->resource, void *))) {
#else
#line 284
            if (SmpFlicker_IsFlickerIdle(g_equipmentAndResultsScreen->resource)) {
#endif
#line 285
#if __SIZEOF_POINTER__ > 4
                SmpFlicker_RestoreFlickerValue(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->resource, void *));
#else
#line 285
                SmpFlicker_RestoreFlickerValue(g_equipmentAndResultsScreen->resource);
#endif
#line 286
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->state = 3;
#else
#line 286
                g_equipmentAndResultsScreen->state = 3;
#endif
            }
        }
        return 0;
    case 5:
        SoundElement_PlayFlatSound(3704);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->state = 2;
#else
#line 292
        g_equipmentAndResultsScreen->state = 2;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->timer = 4;
#else
#line 293
        g_equipmentAndResultsScreen->timer = 4;
#endif
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->message, MenuWidget *), 0);
#else
#line 294
        Widget_SetWidgetFlag08(g_equipmentAndResultsScreen->message, 0);
#endif
#line 295
        for (player = 0; player < 4; player++) {
            for (i = 0; i < 5; i++) {
#if __SIZEOF_POINTER__ > 4
                Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->window, void *), g_equipmentPrimaryWidgetIds[player][i].value), 0);
#else
#line 297
                Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_equipmentAndResultsScreen->window, g_equipmentPrimaryWidgetIds[player][i].value), 0);
#endif
#line 298
            }
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->panels[player].item, MenuWidget *), 0);
#else
#line 299
            Widget_SetWidgetFlag08(g_equipmentAndResultsScreen->panels[player].item, 0);
#endif
#line 300
        }
        break;
    case 6:
    case 7:
        break;
    }
    return 0;
}

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 483
extern Gfx *g_displayListCursor;
#endif
extern s32 g_hudReferenceViewportWidth;
extern void Preview_DrawModelPreview(struct ResultsPlayerPanel *);
extern int Model_GetModelRecordCount(void *);
#if defined(VERSION_DE)
extern void Frontend_DrawResultModelPreviewDe(char *);
#else
extern void Preview_DrawMenuModelItem(char *);
#endif
extern unsigned int g_menuPlayerScissorRects[16];
#define g_menuPlayerScissorRects STORAGE_VIEW(g_menuPlayerScissorRects, struct MenuPlayerScissorRect [])
extern s32 Menu_IsDispatchingTopScreen(void);
/* Draw callback of the four-player results screen:on draw event 1 in state 3 it resets the fill colour g_menuModelFillEnabled
   and the colour table g_menuModelFillColor, scissors the display list to each active panel rectangle in g_menuPlayerScissorRects and draws
   the panel, then clips to the full screen and draws the badge of every panel whose state is 1. Returns zero. */
s32 Player_DrawFourPlayerResults(void *window, void *item, s32 event) {
    s32 i;
#if __SIZEOF_POINTER__ > 4
    if (event == 1 && Menu_IsDispatchingTopScreen() && GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->state == 3) {
#else
#line 498
    if (event == 1 && Menu_IsDispatchingTopScreen() && g_equipmentAndResultsScreen->state == 3) {
#endif
        g_menuModelFillEnabled = 0;
        g_menuModelFillColor[0] = 255.0f;
        g_menuModelFillColor[1] = 255.0f;
        g_menuModelFillColor[2] = 255.0f;
        g_menuModelFillColor[3] = 255.0f;
        for (i = 0; i < 4; i++) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->panels[i].state == 1 || GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->panels[i].state == 2) {
#else
#line 505
            if (g_equipmentAndResultsScreen->panels[i].state == 1 || g_equipmentAndResultsScreen->panels[i].state == 2) {
#endif
#if __SIZEOF_POINTER__ > 4
                gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, g_menuPlayerScissorRects[i].left, g_menuPlayerScissorRects[i].top, g_menuPlayerScissorRects[i].right, g_menuPlayerScissorRects[i].bottom);
#else
#line 506
                gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, g_menuPlayerScissorRects[i].left, g_menuPlayerScissorRects[i].top, g_menuPlayerScissorRects[i].right, g_menuPlayerScissorRects[i].bottom);
#endif
#if __SIZEOF_POINTER__ > 4
                Preview_DrawModelPreview(&GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->panels[i]);
#else
#line 507
                Preview_DrawModelPreview(&g_equipmentAndResultsScreen->panels[i]);
#endif
            }
        }
#if __SIZEOF_POINTER__ > 4
        gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#else
#line 510
        gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#endif
        for (i = 0; i < 4; i++) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->panels[i].state == 1 && Model_GetModelRecordCount(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->badges[i]) != 0) {
#else
#line 512
            if (g_equipmentAndResultsScreen->panels[i].state == 1 && Model_GetModelRecordCount(g_equipmentAndResultsScreen->badges[i]) != 0) {
#endif
                g_menuModelFillEnabled = 1;
                g_menuModelFillColor[3] = 150.0f;
#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
                Frontend_DrawResultModelPreviewDe(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->badges[i]);
#else
#line 516
                Frontend_DrawResultModelPreviewDe(g_equipmentAndResultsScreen->badges[i]);
#endif
#else
#if __SIZEOF_POINTER__ > 4
                Preview_DrawMenuModelItem(GUEST_GET(g_equipmentAndResultsScreen, struct FourPlayerResultsScreen *)->badges[i]);
#else
#line 518
                Preview_DrawMenuModelItem(g_equipmentAndResultsScreen->badges[i]);
#endif
#endif
                g_menuModelFillEnabled = 0;
                g_menuModelFillColor[3] = 255.0f;
            }
        }
    }
    return 0;
}

/* s_mitetText_Player.CPP */
#if defined(VERSION_US)
/* ROM-grounded data for us; supplied-list member has no us-rev1 placement. */
unsigned int s_mitetText[4] = {
    0x52595F4D, 0x49544554, 0x00000400, 0x3F800000,
};
#endif
