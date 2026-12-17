#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_courseOptionsScreen;
#else
#line 11
extern void *g_courseOptionsScreen;
#endif
extern unsigned int g_rewardItemTiers[102];
#define g_rewardItemTiers STORAGE_VIEW(g_rewardItemTiers, struct TextEntry [][17])
extern u8 *XPlus_CopyString(u8 *, u8 *);
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
struct JoinNameEntry { N64cGuestPtr names; s32 pad; };
#else
#line 15
struct JoinNameEntry { u8 **names; s32 pad; };
#endif
extern struct JoinNameEntry g_joinPlayerNamesLocalized[];
#endif
#if defined(VERSION_EU_X)
enum { DRAW_ICON=913, DRAW_NAME=915, DRAW_VARIANT=914, DRAW_FIRST=916, DRAW_SECOND=917 };
#elif defined(VERSION_DE)
enum { DRAW_ICON=903, DRAW_NAME=905, DRAW_VARIANT=904, DRAW_FIRST=906, DRAW_SECOND=907 };
#else
enum { DRAW_ICON=909, DRAW_NAME=911, DRAW_VARIANT=910, DRAW_FIRST=912, DRAW_SECOND=913 };
#endif
void Join_UpdateJoinRequestDisplay(s32 index) {
    void *window;
    RequestDrawScreen *screen;
    MenuWidget *widget;
    s32 model;
    char *name;
    Shared_Game *game;
    void *widgetObject;
    void *variantObject;
    char ***variantSlot;
#if __SIZEOF_POINTER__ > 4
    screen = GUEST_GET(g_courseOptionsScreen, void *);
#else
#line 35
    screen = g_courseOptionsScreen;
#endif
#if __SIZEOF_POINTER__ > 4
    window = GUEST_GET(screen->roots[index], void *);
#else
#line 36
    window = screen->roots[index];
#endif
#line 37
    if (screen->count < index || g_joinRequestEntries[index].id < 0) {
        Widget_SetWidgetFlag08(window, 0);
    } else {
        widgetObject = Node_FindWidgetByResourceId(window, DRAW_ICON);
        widget = widgetObject;
        widget->alpha = 125;
        model = Key_FindKeyIndex(g_joinRequestEntries[index].id);
        widget->value = g_characterPortraitRecords[model].portrait;
        widgetObject = Node_FindWidgetByResourceId(window, DRAW_NAME);
        widget = widgetObject;
        widget->alpha = 125;
        model = Join_FindJoinModelIndex(g_joinRequestEntries[index].variant, g_joinRequestEntries[index].id);
    name = g_joinRequestEntries[index].name;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        game = &g_gameSettings;
        XPlus_CopyString((u8 *)name, g_joinPlayerNamesLocalized[g_joinRequestEntries[index].variant * 17 + model].names[game->language]);
#else
        XPlus_CopyString((u8 *)name,
#if __SIZEOF_POINTER__ > 4
          (u8 *)GUEST_GET(*GUEST_GET(g_rewardItemTiers[g_joinRequestEntries[index].variant][model].text, N64cGuestPtr *), char *)
#else
#line 55
          (u8 *)*g_rewardItemTiers[g_joinRequestEntries[index].variant][model].text
#endif
#line 56
        );
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(widget->text, name);
#else
#line 58
        widget->text = name;
#endif
#line 59
        widgetObject = Node_FindWidgetByResourceId(window, DRAW_VARIANT);
        widget = widgetObject;
        widget->alpha = 125;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        widget->text = g_resultsRankTexts[g_joinRequestEntries[index].variant][game->language];
#else
        variantObject = &g_resultsRankTexts[g_joinRequestEntries[index].variant];
        variantSlot = variantObject;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(widget->text, GUEST_GET(*GUEST_GET(*(N64cGuestPtr *)variantObject, N64cGuestPtr *), char *));
#else
#line 67
        widget->text = **variantSlot;
#endif
#line 68
#endif
        widgetObject = Node_FindWidgetByResourceId(window, DRAW_FIRST);
        widget = widgetObject;
        widget->alpha = 125;
        widget->value = g_joinRequestDrawPairs[g_joinRequestEntries[index].word8].first;
        widgetObject = Node_FindWidgetByResourceId(window, DRAW_SECOND);
        widget = widgetObject;
        widget->alpha = 125;
        widget->value = g_joinRequestDrawPairs[g_joinRequestEntries[index].word8].second;
    }
}

/* Seats the three join requests in free player settings slots, searching down from slot 7. */
extern u8 *XPlus_CopyString(u8 *, u8 *);
void Join_SeatJoinRequests(void) {
    Shared_PlayerSettingsRecord *player;
    s32 slot = 7;
    s32 i = 0;
    Shared_Game *g = &g_gameSettings;
    Shared_PlayerSettingsRecord *settings = g->playerSettings;
    do {
        if (slot <= 0) return;
        if (g_joinRequestEntries[i].id >= 0) {
            while (slot > 0 && g->playerSettings[slot].enabled == 1) {
                slot--;
            }
            if (slot >= 0) {
                player = &settings[slot];
                player->locked = 1;
                player->enabled = 1;
                player->slot = slot;
                player->character = g_joinRequestEntries[i].id;
                player->team = g_joinRequestEntries[i].variant;
                player->rank = g_joinRequestEntries[i].word8;
                player->variant = g_joinRequestEntries[i].variantC;
                XPlus_CopyString(player->name, (u8 *)g_joinRequestEntries[i].name);
                slot--;
            }
        }
        i++;
    } while (i < 3);
}

#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/QUICKPLAY.H"
/* Gives a human the model and costume of the first join request. The request dealer only deals models the game offers. */
void Join_TakeFirstJoinRequestModel(Shared_PlayerSettingsRecord *player) {
    if (g_joinRequestEntries[0].id >= 0) {
        player->character = g_joinRequestEntries[0].id;
        player->variant = g_joinRequestEntries[0].variantC;
    }
}

/* Applies Quickmatch rolled character ids to the pending join requests, refreshing each bot name from the full
 * 17 character table regardless of tier or profile unlock state. */
void Join_ApplyQuickplayBotCharacters(const int *characters, s32 count) {
    s32 i;
    if (Quickplay_BotsOrStop(count) < 0) {
        return;
    }
    for (i = 0; i < count; i++) {
        s32 id = characters[i];
        s32 tier = Quickplay_TierOrStop(g_joinRequestEntries[i].variant);
        s32 col = Key_FindKeyIndex(id);
        if (tier < 0) {
            return;
        }
        g_joinRequestEntries[i].id = id;
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        XPlus_CopyString((u8 *)g_joinRequestEntries[i].name,
                         g_joinPlayerNamesLocalized[tier * 17 + col].names[g_gameSettings.language]);
#else
        XPlus_CopyString(
            (u8 *)g_joinRequestEntries[i].name,
#if __SIZEOF_POINTER__ > 4
            (u8 *)GUEST_GET(*GUEST_GET(g_rewardItemTiers[tier][col].text, N64cGuestPtr *), char *)
#else
            (u8 *)*g_rewardItemTiers[tier][col].text
#endif
        );
#endif
    }
}
#endif
