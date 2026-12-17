#include "PORT/STORAGE_VIEW.H"
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#define FromTabBotOptions(owner) NativeOptions_IsTabBotParent(owner)
#else
#define FromTabBotOptions(owner) owner == 22
#endif
#include "FRONTEND/JOIN_RANDOMIZEJOINREQUESTENTRIES.H"
#include "COMMON/MENULISTSCREEN.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "SCENE/CACHE_FREEMEMORY.H"

/* Resets the three 28-byte entries of g_joinRequestEntries: -1 in the first word and zero in the next
   three. */

/* Counts the four player records whose byte 0x78 is one and returns 3, 2 or 1 for one, two or three such players, otherwise zero. */

#if !RAGE_NATIVE_SETTINGS
#line 16
#endif
extern unsigned char g_playerSettings[];
#define g_playerSettings STORAGE_VIEW(g_playerSettings, PlayerFrontendCountOpenPlayerSlots [])

/* Counts how many of the three 28-byte entries of g_joinRequestEntries hold a non-negative first word. */

/* Returns entry column - 1 of row r in the five-word table g_rewardScoreBudgets, or zero when the column is
   not positive. */

/* Returns the score of the three entries: 5, 10 or 20 points by kind for each active one, repeating the previous award for other kinds. */

/* Returns the column of the first of the seventeen eight-byte entries in row r of g_rewardItemTiers whose
   identifier matches, or zero when none does. */

/* Releases the object g_courseOptionsScreen holds through Cache_FreeMemory, clears g_courseOptionsScreen and returns zero. */

/* Advances the join screen's pulse timer by delta and sets byte 0x10 of node 0x392 under the edited request's root to 150 plus 100 times the sine of the timer over 300; returns zero. */

/* Calls MarkMenuEventHandled, then passes -1 to Random_SetMenuChoiceResult when Menu_GetPreviousScreenOwner reports 0x16 for zero
   and 0x15 otherwise, then calls Menu_ReturnToPreviousScreen. Returns zero. */
extern void MarkMenuEventHandled(void);

extern void Menu_ReturnToPreviousScreen(void);

/* Steps the selected menu item backwards and updates its display state. */

extern void MarkMenuEventHandled(void),Widget_SetWidgetFlag08(MenuWidget *,int);

#if defined(VERSION_DE)
enum { MENU_RESOURCE = 908 };
#elif defined(VERSION_EU)
enum { MENU_RESOURCE = 914 };
#elif defined(VERSION_EU_X)
enum { MENU_RESOURCE = 918 };
#elif defined(VERSION_US)
enum { MENU_RESOURCE = 914 };
#elif defined(VERSION_US_REV1)
enum { MENU_RESOURCE = 914 };
#endif

/* Advances the selected menu item and updates its display state. */

/* Cycles a menu selection and updates the associated character setting. */

extern s32 g_joinRequestRanks[];

extern unsigned char g_joinRequestRankBytes[];

extern void MarkMenuEventHandled(void);
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_courseOptionsScreen;
#else
#line 73
extern GUEST_PTR_FIELD(void *) g_courseOptionsScreen;
#define g_courseOptionsScreen STORAGE_VIEW(g_courseOptionsScreen, struct CourseOptionsScreen *)
#endif
extern MenuWidget *Node_FindWidgetByResourceId(void *, s32);

void Join_ResetJoinRequestEntries(void) {
    s32 i;

    for (i = 0; i < 3; i++) {
        g_joinRequestEntries[i].id = -1;
        g_joinRequestEntries[i].variant = 0;
        g_joinRequestEntries[i].word8 = 0;
        g_joinRequestEntries[i].variantC = 0;
    }
}

s32 Join_CountOpenPlayerSlots(void) {
    s32 count;
    s32 i;
    s32 result;
    PlayerFrontendCountOpenPlayerSlots *player;

    count = 0;
    player = g_playerSettings;
    for (i = 0; i < 4; i++) {
        if (player[i].active == 1) {
            count++;
        }
    }
    result = 0;
    switch (count) {
    case 1:
        result = 3;
        break;
    case 2:
        result = 2;
        break;
    case 3:
        result = 1;
        break;
    }
    return result;
}

s32 Join_CountUsedSlots(void) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < 3; i++) {
        if (g_joinRequestEntries[i].id >= 0) {
            count++;
        }
    }
    return count;
}

s32 Join_GetJoinRankThreshold(s32 column, s32 row) {
    s32 previous = column - 1;

    if (column <= 0) {
        return 0;
    }
    return g_rewardScoreBudgets[row * 5 + previous];
}

s32 Join_ScoreJoinRequestEntries(void) {
    s32 score;
    s32 points;
    s32 i;

    score = 0;
    points = 0;
    for (i = 0; i < 3; i++) {
        if (g_joinRequestEntries[i].id >= 0) {
            switch (g_joinRequestEntries[i].variant) {
            case 0:
                points = 5;
                break;
            case 1:
                points = 10;
                break;
            case 2:
                points = 20;
                break;
            }
            score += points;
        }
    }
    return score;
}

s32 Join_FindJoinModelIndex(s32 row, s32 id) {
    s32 i;

    for (i = 0; i < 17; i++) {
        if (g_rewardItemTiers[row][i].first == id) {
            return i;
        }
    }
    return 0;
}

s32 Join_DestroyJoinOptionsMenu(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *));
#else
#line 174
    Cache_FreeMemory(g_courseOptionsScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_courseOptionsScreen, 0);
#else
#line 175
    g_courseOptionsScreen = 0;
#endif
    return 0;
}

s32 Join_PulseJoinSelectionHighlight(void *unused0, void *unused1, s32 delta) {
    MenuWidget *node;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->timer += delta;
#else
#line 181
    g_courseOptionsScreen->timer += delta;
#endif
#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
    node = Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection], 908);
#else
#line 183
    node = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[g_courseOptionsScreen->selection], 908);
#endif
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
    node = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection], void *), 914);
#else
#line 176
    node = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[g_courseOptionsScreen->selection], 914);
#endif
#line 177
#elif defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    node = Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection], 918);
#else
#line 178
    node = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[g_courseOptionsScreen->selection], 918);
#endif
#endif
#if __SIZEOF_POINTER__ > 4
    node->alpha = (u32)(Math_Cosf(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->timer * 0.0033333334f) * 100.0f + 150.0f);
#else
#line 180
    node->alpha = (u32)(Math_Cosf(g_courseOptionsScreen->timer * 0.0033333334f) * 100.0f + 150.0f);
#endif
    return 0;
}

s32 Join_RequestJoinOptionsExit(void) {
    MarkMenuEventHandled();
    Random_SetMenuChoiceResult(FromTabBotOptions(Menu_GetPreviousScreenOwner(0)) ? -1 : 21);
    Menu_ReturnToPreviousScreen();
    return 0;
}

s32 Join_RequestJoinOptionsExitAlternate(void) {
    MarkMenuEventHandled();
    Random_SetMenuChoiceResult(FromTabBotOptions(Menu_GetPreviousScreenOwner(0)) ? -1 : 21);
    Menu_ReturnToPreviousScreen();
    return 0;
}

s32 Join_SelectPreviousJoinRow(s32 unused0, s32 unused1, s32 unused2, s32 eventValue) {
    s32 prevSelection;
    s32 idx;
    MenuWidget *oldItem;
    MenuWidget *newItem;
    if (eventValue == 1) {
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        idx = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection;
#else
#line 205
        idx = g_courseOptionsScreen->selection;
#endif
#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
        oldItem = Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[idx], 908);
#else
#line 207
        oldItem = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[idx], 908);
#endif
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
        oldItem = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[idx], void *), 914);
#else
#line 209
        oldItem = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[idx], 914);
#endif
#line 210
#elif defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
        oldItem = Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[idx], 918);
#else
#line 211
        oldItem = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[idx], 918);
#endif
#endif
        oldItem->alpha = 0xFF;
        Widget_SetWidgetFlag08(oldItem, 0);
#if __SIZEOF_POINTER__ > 4
        prevSelection = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection - 1;
#else
#line 215
        prevSelection = g_courseOptionsScreen->selection - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection = prevSelection;
#else
#line 216
        g_courseOptionsScreen->selection = prevSelection;
#endif
        if (prevSelection < 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->step - 1;
#else
#line 218
            g_courseOptionsScreen->selection = g_courseOptionsScreen->step - 1;
#endif
        }
#if __SIZEOF_POINTER__ > 4
        idx = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection;
#else
#line 220
        idx = g_courseOptionsScreen->selection;
#endif
#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
        newItem = Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[idx], 908);
#else
#line 222
        newItem = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[idx], 908);
#endif
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
        newItem = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[idx], void *), 914);
#else
#line 224
        newItem = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[idx], 914);
#endif
#line 225
#elif defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
        newItem = Node_FindWidgetByResourceId(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[idx], 918);
#else
#line 226
        newItem = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[idx], 918);
#endif
#endif
        newItem->alpha = 0xFF;
        Widget_SetWidgetFlag08(newItem, 1);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->timer = 0;
#else
#line 230
        g_courseOptionsScreen->timer = 0;
#endif
        SoundElement_PlayFlatSound(3712);
        return 0;
    }
    return 0;
}

s32 Join_SelectNextJoinRow(s32 unusedObject, s32 unusedEvent, s32 unusedEventData, s32 eventValue) {
    s32 nextSelection;
    s32 followingRow;
    s32 rowCount;
    MenuWidget *oldItem;
    MenuWidget *newItem;

    if (eventValue == 1) {
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        oldItem = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection], void *), MENU_RESOURCE);
#else
#line 246
        oldItem = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[g_courseOptionsScreen->selection], MENU_RESOURCE);
#endif
#line 247
        oldItem->alpha = 0xFF;
        Widget_SetWidgetFlag08(oldItem, 0);
#if __SIZEOF_POINTER__ > 4
        rowCount = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->step;
#else
#line 249
        rowCount = g_courseOptionsScreen->step;
#endif
#if __SIZEOF_POINTER__ > 4
        followingRow = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection + 1;
#else
#line 250
        followingRow = g_courseOptionsScreen->selection + 1;
#endif
        nextSelection = followingRow % rowCount;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection = nextSelection;
#else
#line 252
        g_courseOptionsScreen->selection = nextSelection;
#endif
#if __SIZEOF_POINTER__ > 4
        newItem = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[nextSelection], void *), MENU_RESOURCE);
#else
#line 253
        newItem = Node_FindWidgetByResourceId(g_courseOptionsScreen->rows[nextSelection], MENU_RESOURCE);
#endif
#line 254
        newItem->alpha = 0xFF;
        Widget_SetWidgetFlag08(newItem, 1);
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->timer = 0;
#else
#line 256
        g_courseOptionsScreen->timer = 0;
#endif
        SoundElement_PlayFlatSound(3712);
        return 0;
    }
    return 0;
}

#if RAGE_NATIVE_SETTINGS
#include "COMMON/INTEGERSTATE530.H"
#include "PORT/MENU_POINTER_IDS.H"
static const MenuPointerIds k_pointer_ids = MENU_POINTER_IDS_RUNNING;
int Frontend_BotPointerIndex(const Element *element, int *rank)
{
    s32 i;
#if __SIZEOF_POINTER__ > 4
    if (!GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)) return -1;
#else
#line 268
    if (!g_courseOptionsScreen) return -1;
#endif
    const Widget *widget = (const void *)element;
    /* Two repeated archive images display the current bot rank. */
    *rank = element->id == k_pointer_ids.rank_image || element->id == k_pointer_ids.rank_frame;
    if (*rank) widget = GUEST_GET(widget->parent, const Widget *);
#if __SIZEOF_POINTER__ > 4
    for (i = 0; i < GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->step; ++i) {
#else
#line 273
    for (i = 0; i < g_courseOptionsScreen->step; ++i) {
#endif
#if __SIZEOF_POINTER__ > 4
        if (widget && widget == GUEST_GET(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->rows[i], const Widget *)) return i;
#else
#line 274
        if (widget && widget == GUEST_GET(g_courseOptionsScreen->rows[i], const Widget *)) return i;
#endif
    }
    return -1;
}

void Frontend_BotPointerSelect(int row)
{
#if __SIZEOF_POINTER__ > 4
    struct CourseOptionsScreen *screen = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *);
#else
#line 282
    struct CourseOptionsScreen *screen = g_courseOptionsScreen;
#endif
    if (screen->selection == row) return;
    /* The same highlight and state as keyboard navigation, set on the row itself. */
    MenuWidget *oldItem = Node_FindWidgetByResourceId(GUEST_GET(screen->rows[screen->selection], void *), MENU_RESOURCE);
    oldItem->alpha = 0xFF;
    Widget_SetWidgetFlag08(oldItem, 0);
    screen->selection = row;
    MenuWidget *newItem = Node_FindWidgetByResourceId(GUEST_GET(screen->rows[row], void *), MENU_RESOURCE);
    newItem->alpha = 0xFF;
    Widget_SetWidgetFlag08(newItem, 1);
    screen->timer = 0;
    SoundElement_PlayFlatSound(3712);
}
#else
#line 261
#endif

s32 Join_CycleJoinRequestRank(s32 unused0, s32 unused1, u32 eventData, s32 eventValue) {
    s32 rowByteOffset;
    s32 selectedRow;
    u32 eventKind;

    eventKind = eventData >> 16;
    if ((eventKind == 3) && (eventValue == 0)) {
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        rowByteOffset = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection * 28;
#else
#line 271
        rowByteOffset = g_courseOptionsScreen->selection * 28;
#endif
        *(s32 *)((char *)g_joinRequestRanks + rowByteOffset) = (*(s32 *)((char *)g_joinRequestRanks + rowByteOffset) + 1) % 5;
#if __SIZEOF_POINTER__ > 4
        Join_UpdateJoinRequestDisplay(GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection);
#else
#line 273
        Join_UpdateJoinRequestDisplay(g_courseOptionsScreen->selection);
#endif
        if (FromTabBotOptions(Menu_GetPreviousScreenOwner(0))) {
#if __SIZEOF_POINTER__ > 4
            selectedRow = GUEST_GET(g_courseOptionsScreen, struct CourseOptionsScreen *)->selection;
#else
#line 275
            selectedRow = g_courseOptionsScreen->selection;
#endif
            g_gameSettings.playerSettings[7 - selectedRow].rank = *(g_joinRequestRankBytes + (selectedRow * sizeof(struct PlayerJoinRequestEntry)));
        }
    }
    return 0;
}

#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US)
const unsigned int k_joinCycleRankFloatOne[1] = {
    0x3F800000,
};
#endif

#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
extern ResidentEventHandlerEntry g_joinOptionsEventHandlers[];

s32 Join_DispatchJoinOptionsEvent(MenuWidget *object, s32 event, s32 eventData, s32 eventValue, s32 eventContext) {
    s32 i = 0;
#if __SIZEOF_POINTER__ > 4
    while (GUEST_GET_WORD(g_joinOptionsEventHandlers[i].handler) != 0) {
#else
#line 294
    while (g_joinOptionsEventHandlers[i].handler != 0) {
#endif
#line 295
        if (g_joinOptionsEventHandlers[i].event == event &&
            (g_joinOptionsEventHandlers[i].actorKind == object->resource || g_joinOptionsEventHandlers[i].actorKind == 30000)) {
#if __SIZEOF_POINTER__ > 4
            return GUEST_GET_CB(g_joinOptionsEventHandlers[i].handler, s32 (*)(MenuWidget *, s32, s32, s32, s32))(object, event, eventData, eventValue, eventContext);
#else
#line 297
            return g_joinOptionsEventHandlers[i].handler(object, event, eventData, eventValue, eventContext);
#endif
#line 298
        }
        i++;
    }
    return 0;
}
#endif
