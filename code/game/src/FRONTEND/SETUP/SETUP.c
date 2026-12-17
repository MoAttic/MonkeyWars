#include "include_asm.h"
#include "COMMON/MENU_SCREEN_SETUP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

/* Opens the screen g_setupScreen: allocates its 0x470-byte state for the window, sets up the list,
   the left and right arrows (shifted by their width and snapped to 4 pixels), the labels and
   items of the window with their alpha and visibility, resets the selection and the counters at
   g_selectionMessageReply.ready, clears the pending flag at 0x91 of the eight g_playerSettings_Achieve records, places the four
   character models (ids 0xEA6 to 0xEA9, x 0, -6, -13, -19) and a fifth model 0xEA6, then issues
   request 0xE78 through SoundElement_PlayFlatSound and calls Menu_InitializeOptionsScene; returns zero. */
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "SCENARIOSETUPSCREEN/SCENARIOSETUPSCREEN.H"

#if defined(VERSION_DE)
#define ID_2FE 762
#define ID_2FF 764
#define ID_300 763
#define ID_301 765
#define ID_303 767
#define ID_306 770
#define ID_308 772
#define ID_309 773
#define ID_30A 775
#define ID_30B 776
#define ID_30C 774
#define ID_30D 777
#define ID_30E 778
#define ID_30F 779
#define ID_310 780
#define ID_35D 857
#elif defined(VERSION_EU_X)
#define ID_2FE 771
#define ID_2FF 772
#define ID_300 568
#define ID_301 773
#define ID_303 775
#define ID_306 778
#define ID_308 780
#define ID_309 781
#define ID_30A 783
#define ID_30B 784
#define ID_30C 782
#define ID_30D 785
#define ID_30E 787
#define ID_30F 786
#define ID_310 788
#define ID_35D 865
#else
#define ID_2FE 766
#define ID_2FF 767
#define ID_300 768
#define ID_301 769
#define ID_303 771
#define ID_306 774
#define ID_308 776
#define ID_309 777
#define ID_30A 778
#define ID_30B 779
#define ID_30C 780
#define ID_30D 781
#define ID_30E 782
#define ID_30F 783
#define ID_310 784
#define ID_35D 861
#endif

#if RAGE_NATIVE_SETTINGS
#include "ACHIEVE/MODELPREVIEWSCREEN.H"
#include "COMMON/CONTROL.H"
#include "COMMON/INTEGERSTATE530.H"
#include "ui/n64c_menu_pointer.h"
enum { ARENA_CATEGORY_COUNT = 4, ARENA_CATALOGUE_SIZE = 40,
       ARENA_CONFIRM = ARENA_CATEGORY_COUNT * ARENA_CATALOGUE_SIZE, ARENA_COMPACT_OPTIONS };
static s32 *const arena_pointer_categories[] = {
    g_cupCategoryTwoArenaControls, g_cupCategoryThreeArenaControls,
    g_cupCategoryOneArenaControls, g_cupCategoryZeroArenaControls
};

int Frontend_ArenaPointerIndex(const Element *element)
{
    s32 category, i;
#if __SIZEOF_POINTER__ > 4
    const SetupScreen *screen = GUEST_GET(g_setupScreen, SetupScreen *);
#else
#line 84
    const SetupScreen *screen = g_setupScreen;
#endif
    if (!screen || screen->screenState != 3 || element->id < 0) return -1;
    /* The compact options cue is the widget the screen keeps and its C-Up image, a child of it. */
    const void *compact = GUEST_GET(screen->widget30C, const void *);
    if (compact && (element == compact || GUEST_GET(((const Widget *)(const void *)element)->parent, const void *) == compact))
        return ARENA_COMPACT_OPTIONS;
    if (element == (const void *)GUEST_GET(screen->label, const void *) || element == (const void *)GUEST_GET(screen->widget30B, const void *) ||
        element == (const void *)GUEST_GET(screen->widget30D, const void *))
        return ARENA_CONFIRM;
    for (category = 0; category < ARENA_CATEGORY_COUNT; ++category) {
        const s32 count = ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(category));
        for (i = 0; i < count; ++i) {
            if (element->id == arena_pointer_categories[category][i])
                return category * ARENA_CATALOGUE_SIZE + i;
        }
    }
    return -1;
}

int Frontend_ArenaPointerSelect(int index)
{
    if (index == ARENA_COMPACT_OPTIONS) return 0;
    if (index == ARENA_CONFIRM) return N64C_MENU_CONFIRM;
#if __SIZEOF_POINTER__ > 4
    SetupScreen *screen = GUEST_GET(g_setupScreen, SetupScreen *);
#else
#line 105
    SetupScreen *screen = g_setupScreen;
#endif
    const s32 category = index / ARENA_CATALOGUE_SIZE;
    const s32 selection = index % ARENA_CATALOGUE_SIZE;
    if (screen->category != category || screen->selection != selection) {
        GUEST_GET(screen->item, MenuWidget *)->alpha = 65;
        screen->category = category;
        screen->selection = selection;
        ScenarioSetup_ResetSelectionIndicators();
        screen->pulsePhase = 0;
        screen->reservedWord1 = 0;
        ScenarioSetup_RefreshSelectedArenaLabel();
        Widget_SetWidgetFlag08(GUEST_GET(screen->widget30B, void *), selection == 0);
        Widget_SetWidgetFlag08(GUEST_GET(screen->widget30D, void *), selection != 0);
        Widget_SetWidgetFlag08(GUEST_GET(screen->widget35D, void *), selection == 0);
        if (selection == 0) {
            GUEST_GET(screen->widget35D, MenuWidget *)->x = category * 34 + 124;
            Model_SetPreviewModel(&screen->models[4], category + 3750);
        }
        SoundElement_PlayFlatSound(3709);
    }
    return N64C_MENU_CONFIRM;
}
#else
#line 67
#endif

s32 CScenarioSetup_OpenScenarioSetupScreen(void *window) {
    SetupModelVector scale;
    SetupModelVector position;
    SetupModelVector rotation;
    SetupModelVector offset;
    MenuWidget *item1, *item2, *item3, *item4, *item5, *item6, *item7, *item8;
    MenuWidget *opacityItem;
    f32 z;
    ListScreenRecord *record;
    s32 i;
    s32 x;
    s32 id;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_setupScreen, Cache_AllocateMemory(sizeof(SetupScreen)));
#else
#line 82
    g_setupScreen = Cache_AllocateMemory(sizeof(SetupScreen));
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->window, window);
#else
#line 83
    g_setupScreen->window = window;
#endif
#line 84
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->list, SmpOverlay_CreateOverlayNode(window, 4));
#else
#line 84
    g_setupScreen->list = SmpOverlay_CreateOverlayNode(window, 4);
#endif
#line 85
    SmpOverlay_ShowSlotById(window, 0, ID_2FF);
    SmpOverlay_ShowSlotById(window, 1, ID_2FF);
    SmpOverlay_ShowSlotById(window, 2, ID_2FF);
    SmpOverlay_ShowSlotById(window, 3, ID_2FF);
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->screenState = 1;
#else
#line 89
    g_setupScreen->screenState = 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->pulsePhase = 0;
#else
#line 90
    g_setupScreen->pulsePhase = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->stateCountdown = 4;
#else
#line 91
    g_setupScreen->stateCountdown = 4;
#endif

    item1 = Node_FindWidgetByResourceId(window, ID_306);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->left, item1);
#else
#line 94
    g_setupScreen->left = item1;
#endif
#line 95
    item1->x -= item1->width;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->leftCount = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->left, ListScreenItem *)->width / 4;
#else
#line 96
    g_setupScreen->leftCount = g_setupScreen->left->width / 4;
#endif
#line 97
#if __SIZEOF_POINTER__ > 4
    x = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->left, ListScreenItem *)->width - GUEST_GET(g_setupScreen, SetupScreen *)->leftCount * 4;
#else
#line 97
    x = g_setupScreen->left->width - g_setupScreen->leftCount * 4;
#endif
#line 98
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->left, struct MenuMarker *)->x += x;
#else
#line 98
    g_setupScreen->left->x += x;
#endif
#line 99

    item2 = Node_FindWidgetByResourceId(window, ID_30F);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->right, item2);
#else
#line 101
    g_setupScreen->right = item2;
#endif
#line 102
    item2->x += item2->width;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->rightCount = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->right, ListScreenItem *)->width / 4;
#else
#line 103
    g_setupScreen->rightCount = g_setupScreen->right->width / 4;
#endif
#line 104
#if __SIZEOF_POINTER__ > 4
    x = GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->right, ListScreenItem *)->width - GUEST_GET(g_setupScreen, SetupScreen *)->rightCount * 4;
#else
#line 104
    x = g_setupScreen->right->width - g_setupScreen->rightCount * 4;
#endif
#line 105
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->right, struct MenuMarker *)->x -= x;
#else
#line 105
    g_setupScreen->right->x -= x;
#endif
#line 106

    opacityItem = Node_FindWidgetByResourceId(window, ID_30A);
    opacityItem->alpha = 110;
    item3 = Node_FindWidgetByResourceId(window, ID_35D);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, item3);
#else
#line 110
    g_setupScreen->widget35D = item3;
#endif
#line 111
    item3->alpha = 65;
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget35D, SlotSelectionWidget *), 0);
#else
#line 112
    Widget_SetWidgetFlag08(g_setupScreen->widget35D, 0);
#endif
#line 113
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->text3E4, SmpFlicker_CreateFlickerWidget(ID_303, 110));
#else
#line 113
    g_setupScreen->text3E4 = SmpFlicker_CreateFlickerWidget(ID_303, 110);
#endif
#line 114
    item4 = Node_FindWidgetByResourceId(window, ID_301);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->widget301, item4);
#else
#line 115
    g_setupScreen->widget301 = item4;
#endif
#line 116
    Widget_SetWidgetFlag08(item4, 0);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->label, Node_FindWidgetByResourceId(window, ID_30E));
#else
#line 117
    g_setupScreen->label = Node_FindWidgetByResourceId(window, ID_30E);
#endif
#line 118
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->widget310, Node_FindWidgetByResourceId(window, ID_310));
#else
#line 118
    g_setupScreen->widget310 = Node_FindWidgetByResourceId(window, ID_310);
#endif
#line 119
    ScenarioSetup_HideSetupCatalogue();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->selection = 0;
#else
#line 120
    g_setupScreen->selection = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->category = 0;
#else
#line 121
    g_setupScreen->category = 0;
#endif
    ScenarioSetup_RefreshSelectedArenaLabel();
    ScenarioSetup_LoadSetupArenaLabel();
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = -1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->widget308, Node_FindWidgetByResourceId(window, ID_308));
#else
#line 126
    g_setupScreen->widget308 = Node_FindWidgetByResourceId(window, ID_308);
#endif
#line 127
    opacityItem = Node_FindWidgetByResourceId(window, ID_309);
    opacityItem->alpha = 110;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->reservedWord3 = 0;
#else
#line 129
    g_setupScreen->reservedWord3 = 0;
#endif
    item5 = Node_FindWidgetByResourceId(window, ID_30B);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30B, item5);
#else
#line 131
    g_setupScreen->widget30B = item5;
#endif
#line 132
    item5->alpha = 140;
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30B, SlotSelectionWidget *), 1);
#else
#line 133
    Widget_SetWidgetFlag08(g_setupScreen->widget30B, 1);
#endif
#line 134
    item6 = Node_FindWidgetByResourceId(window, ID_30D);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30D, item6);
#else
#line 135
    g_setupScreen->widget30D = item6;
#endif
#line 136
    item6->alpha = 140;
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30D, SlotSelectionWidget *), 0);
#else
#line 137
    Widget_SetWidgetFlag08(g_setupScreen->widget30D, 0);
#endif
#line 138
    item7 = Node_FindWidgetByResourceId(window, ID_30C);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->widget30C, item7);
#else
#line 139
    g_setupScreen->widget30C = item7;
#endif
#line 140
    item7->alpha = 0xFF;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->widget2FE, Node_FindWidgetByResourceId(window, ID_2FE));
#else
#line 141
    g_setupScreen->widget2FE = Node_FindWidgetByResourceId(window, ID_2FE);
#endif
#line 142
    item8 = Node_FindWidgetByResourceId(window, ID_300);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(GUEST_GET(g_setupScreen, SetupScreen *)->widget300, item8);
#else
#line 143
    g_setupScreen->widget300 = item8;
#endif
#line 144
    Widget_SetWidgetFlag08(item8, 1);
    Tsmos_DeactivateControllerState();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->controllerActivated = 0;
#else
#line 146
    g_setupScreen->controllerActivated = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->reservedWord1 = 0;
#else
#line 147
    g_setupScreen->reservedWord1 = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_setupScreen, SetupScreen *)->reservedWord2 = -1;
#else
#line 148
    g_setupScreen->reservedWord2 = -1;
#endif

    for (i = 0; i < 8; i++) {
        record = &g_playerSettings[i];
        if (record->m_IsBot == 1) {
            record->active = 0;
            record->m_IsBot = 0;
        }
    }
    Tsmos_SetModeOneFlag(1);

    x = 0;
    id = 0;
    scale.value.x = g_setupFirstPreviewScale;
    scale.value.y = g_setupFirstPreviewScale;
    scale.value.z = g_setupFirstPreviewScale;
    rotation.value.x = 0.0f;
    rotation.value.y = 0.0f;
    rotation.value.z = 0.0f;
    offset.value.x = 0.0f;
    offset.value.y = g_setupFirstPreviewYOffset;
    offset.value.z = 0.0f;
    for (i = 0; i < 4; i++) {
        switch (i) {
        case 0:
            x = 0;
            id = 3750;
            break;
        case 1:
            x = -6;
            id = 3751;
            break;
        case 2:
            x = -13;
            id = 3752;
            break;
        case 3:
            x = -19;
            id = 3753;
            break;
        }
        position.value.x = x;
        position.value.y = g_setupFirstPreviewY;
        z = g_setupPreviewDepth;
        position.value.z = z;
#if __SIZEOF_POINTER__ > 4
        Frontend_InitModelPreviewTransform(&GUEST_GET(g_setupScreen, SetupScreen *)->models[i].initial, id, scale.value, position.value);
#else
#line 193
        Frontend_InitModelPreviewTransform(&g_setupScreen->models[i].initial, id, scale.value, position.value);
#endif
#if __SIZEOF_POINTER__ > 4
        Frontend_SetPreviewRotation(&GUEST_GET(g_setupScreen, SetupScreen *)->models[i].rotation, rotation.value);
#else
#line 194
        Frontend_SetPreviewRotation(&g_setupScreen->models[i].rotation, rotation.value);
#endif
#if __SIZEOF_POINTER__ > 4
        Frontend_SetPreviewRotationSpeed(&GUEST_GET(g_setupScreen, SetupScreen *)->models[i].offset, offset.value);
#else
#line 195
        Frontend_SetPreviewRotationSpeed(&g_setupScreen->models[i].offset, offset.value);
#endif
    }
    scale.value.x = g_setupSecondPreviewScale;
    scale.value.y = g_setupSecondPreviewScale;
    scale.value.z = g_setupSecondPreviewScale;
    position.value.z = z;
    position.value.x = g_setupSecondPreviewX;
    position.value.y = g_setupSecondPreviewY;
#if __SIZEOF_POINTER__ > 4
    Frontend_InitModelPreviewTransform(&GUEST_GET(g_setupScreen, SetupScreen *)->models[4].initial, 3750, scale.value, position.value);
#else
#line 203
    Frontend_InitModelPreviewTransform(&g_setupScreen->models[4].initial, 3750, scale.value, position.value);
#endif
#if __SIZEOF_POINTER__ > 4
    Frontend_SetPreviewRotation(&GUEST_GET(g_setupScreen, SetupScreen *)->models[4].rotation, rotation.value);
#else
#line 204
    Frontend_SetPreviewRotation(&g_setupScreen->models[4].rotation, rotation.value);
#endif
#if __SIZEOF_POINTER__ > 4
    Frontend_SetPreviewRotationSpeed(&GUEST_GET(g_setupScreen, SetupScreen *)->models[4].offset, offset.value);
#else
#line 205
    Frontend_SetPreviewRotationSpeed(&g_setupScreen->models[4].offset, offset.value);
#endif
    SoundElement_PlayFlatSound(3704);
    Menu_InitializeOptionsScene();
    return 0;
}

#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US_REV1)
const float k_SetupEncodedWords[7] = {
    0.018f, 5.0f, 13.0f, -5.0e+01f, 0.04f, 17.0f,
    -1.0e+01f,
};
#endif
