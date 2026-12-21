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

#include "ACHIEVE/MODELPREVIEWSCREEN.H"
#include "COMMON/CONTROL.H"
#include "COMMON/INTEGERSTATE530.H"
#include "ui/ui_pointer.h"
enum { ARENA_CATEGORY_COUNT = 4, ARENA_CATALOGUE_SIZE = 40,
       ARENA_CONFIRM = ARENA_CATEGORY_COUNT * ARENA_CATALOGUE_SIZE, ARENA_COMPACT_OPTIONS };
static s32 *const arena_pointer_categories[] = {
    g_cupCategoryTwoArenaControls, g_cupCategoryThreeArenaControls,
    g_cupCategoryOneArenaControls, g_cupCategoryZeroArenaControls
};

int Frontend_ArenaPointerIndex(const Element *element)
{
    s32 category, i;
    const SetupScreen *screen = ((SetupScreen *)(g_setupScreen));
    if (!screen || screen->screenState != 3 || element->id < 0) return -1;
    /* The compact options cue is the widget the screen keeps and its C-Up image, a child of it. */
    const void *compact = ((const void *)(screen->widget30C));
    if (compact && (element == compact || ((const void *)(((const Widget *)(const void *)element)->parent)) == compact))
        return ARENA_COMPACT_OPTIONS;
    if (element == (const void *)((const void *)(screen->label)) || element == (const void *)((const void *)(screen->widget30B)) ||
        element == (const void *)((const void *)(screen->widget30D)))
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
    if (index == ARENA_CONFIRM) return MENU_CONFIRM;
    SetupScreen *screen = ((SetupScreen *)(g_setupScreen));
    const s32 category = index / ARENA_CATALOGUE_SIZE;
    const s32 selection = index % ARENA_CATALOGUE_SIZE;
    if (screen->category != category || screen->selection != selection) {
        ((MenuWidget *)(screen->item))->alpha = 65;
        screen->category = category;
        screen->selection = selection;
        ScenarioSetup_ResetSelectionIndicators();
        screen->pulsePhase = 0;
        screen->reservedWord1 = 0;
        ScenarioSetup_RefreshSelectedArenaLabel();
        Widget_SetWidgetFlag08(((void *)(screen->widget30B)), selection == 0);
        Widget_SetWidgetFlag08(((void *)(screen->widget30D)), selection != 0);
        Widget_SetWidgetFlag08(((void *)(screen->widget35D)), selection == 0);
        if (selection == 0) {
            ((MenuWidget *)(screen->widget35D))->x = category * 34 + 124;
            Model_SetPreviewModel(&screen->models[4], category + 3750);
        }
        SoundElement_PlayFlatSound(3709);
    }
    return MENU_CONFIRM;
}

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

    ((g_setupScreen) = (Cache_AllocateMemory(sizeof(SetupScreen))));
    ((((SetupScreen *)(g_setupScreen))->window) = (window));
#line 84
    ((((SetupScreen *)(g_setupScreen))->list) = (SmpOverlay_CreateOverlayNode(window, 4)));
#line 85
    SmpOverlay_ShowSlotById(window, 0, ID_2FF);
    SmpOverlay_ShowSlotById(window, 1, ID_2FF);
    SmpOverlay_ShowSlotById(window, 2, ID_2FF);
    SmpOverlay_ShowSlotById(window, 3, ID_2FF);
    ((SetupScreen *)(g_setupScreen))->screenState = 1;
    ((SetupScreen *)(g_setupScreen))->pulsePhase = 0;
    ((SetupScreen *)(g_setupScreen))->stateCountdown = 4;

    item1 = Node_FindWidgetByResourceId(window, ID_306);
    ((((SetupScreen *)(g_setupScreen))->left) = (item1));
#line 95
    item1->x -= item1->width;
    ((SetupScreen *)(g_setupScreen))->leftCount = ((ListScreenItem *)(((SetupScreen *)(g_setupScreen))->left))->width / 4;
#line 97
    x = ((ListScreenItem *)(((SetupScreen *)(g_setupScreen))->left))->width - ((SetupScreen *)(g_setupScreen))->leftCount * 4;
#line 98
    ((struct MenuMarker *)(((SetupScreen *)(g_setupScreen))->left))->x += x;
#line 99

    item2 = Node_FindWidgetByResourceId(window, ID_30F);
    ((((SetupScreen *)(g_setupScreen))->right) = (item2));
#line 102
    item2->x += item2->width;
    ((SetupScreen *)(g_setupScreen))->rightCount = ((ListScreenItem *)(((SetupScreen *)(g_setupScreen))->right))->width / 4;
#line 104
    x = ((ListScreenItem *)(((SetupScreen *)(g_setupScreen))->right))->width - ((SetupScreen *)(g_setupScreen))->rightCount * 4;
#line 105
    ((struct MenuMarker *)(((SetupScreen *)(g_setupScreen))->right))->x -= x;
#line 106

    opacityItem = Node_FindWidgetByResourceId(window, ID_30A);
    opacityItem->alpha = 110;
    item3 = Node_FindWidgetByResourceId(window, ID_35D);
    ((((SetupScreen *)(g_setupScreen))->widget35D) = (item3));
#line 111
    item3->alpha = 65;
    Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((SetupScreen *)(g_setupScreen))->widget35D)), 0);
#line 113
    ((((SetupScreen *)(g_setupScreen))->text3E4) = (SmpFlicker_CreateFlickerWidget(ID_303, 110)));
#line 114
    item4 = Node_FindWidgetByResourceId(window, ID_301);
    ((((SetupScreen *)(g_setupScreen))->widget301) = (item4));
#line 116
    Widget_SetWidgetFlag08(item4, 0);
    ((((SetupScreen *)(g_setupScreen))->label) = (Node_FindWidgetByResourceId(window, ID_30E)));
#line 118
    ((((SetupScreen *)(g_setupScreen))->widget310) = (Node_FindWidgetByResourceId(window, ID_310)));
#line 119
    ScenarioSetup_HideSetupCatalogue();
    ((SetupScreen *)(g_setupScreen))->selection = 0;
    ((SetupScreen *)(g_setupScreen))->category = 0;
    ScenarioSetup_RefreshSelectedArenaLabel();
    ScenarioSetup_LoadSetupArenaLabel();
    g_selectionMessageReply.ready = 0;
    g_selectionMessageReply.value = -1;
    ((((SetupScreen *)(g_setupScreen))->widget308) = (Node_FindWidgetByResourceId(window, ID_308)));
#line 127
    opacityItem = Node_FindWidgetByResourceId(window, ID_309);
    opacityItem->alpha = 110;
    ((SetupScreen *)(g_setupScreen))->reservedWord3 = 0;
    item5 = Node_FindWidgetByResourceId(window, ID_30B);
    ((((SetupScreen *)(g_setupScreen))->widget30B) = (item5));
#line 132
    item5->alpha = 140;
    Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((SetupScreen *)(g_setupScreen))->widget30B)), 1);
#line 134
    item6 = Node_FindWidgetByResourceId(window, ID_30D);
    ((((SetupScreen *)(g_setupScreen))->widget30D) = (item6));
#line 136
    item6->alpha = 140;
    Widget_SetWidgetFlag08(((SlotSelectionWidget *)(((SetupScreen *)(g_setupScreen))->widget30D)), 0);
#line 138
    item7 = Node_FindWidgetByResourceId(window, ID_30C);
    ((((SetupScreen *)(g_setupScreen))->widget30C) = (item7));
#line 140
    item7->alpha = 0xFF;
    ((((SetupScreen *)(g_setupScreen))->widget2FE) = (Node_FindWidgetByResourceId(window, ID_2FE)));
#line 142
    item8 = Node_FindWidgetByResourceId(window, ID_300);
    ((((SetupScreen *)(g_setupScreen))->widget300) = (item8));
#line 144
    Widget_SetWidgetFlag08(item8, 1);
    Tsmos_DeactivateControllerState();
    ((SetupScreen *)(g_setupScreen))->controllerActivated = 0;
    ((SetupScreen *)(g_setupScreen))->reservedWord1 = 0;
    ((SetupScreen *)(g_setupScreen))->reservedWord2 = -1;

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
        Frontend_InitModelPreviewTransform(&((SetupScreen *)(g_setupScreen))->models[i].initial, id, scale.value, position.value);
        Frontend_SetPreviewRotation(&((SetupScreen *)(g_setupScreen))->models[i].rotation, rotation.value);
        Frontend_SetPreviewRotationSpeed(&((SetupScreen *)(g_setupScreen))->models[i].offset, offset.value);
    }
    scale.value.x = g_setupSecondPreviewScale;
    scale.value.y = g_setupSecondPreviewScale;
    scale.value.z = g_setupSecondPreviewScale;
    position.value.z = z;
    position.value.x = g_setupSecondPreviewX;
    position.value.y = g_setupSecondPreviewY;
    Frontend_InitModelPreviewTransform(&((SetupScreen *)(g_setupScreen))->models[4].initial, 3750, scale.value, position.value);
    Frontend_SetPreviewRotation(&((SetupScreen *)(g_setupScreen))->models[4].rotation, rotation.value);
    Frontend_SetPreviewRotationSpeed(&((SetupScreen *)(g_setupScreen))->models[4].offset, offset.value);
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
