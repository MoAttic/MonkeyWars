#include "include_asm.h"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "COMMON/PLAYERPROFILES.H"



#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LABEL.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
extern void Cache_SetResourceActivityState(unsigned int value);
extern int Cache_GetResourceActivityState(void);
#include "COMMON/PROFILE_FIELDS.H"
extern int mwui_enable_all_unlocks(void);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern s32 Model_SetPreviewModel(void *, s32);

static SlotSelectionMenuBlock *screen(void) {
    return g_profileStatisticsScreen;
}


#if defined(VERSION_DE)
enum { PROFILE_RESOURCE_498 = 494, PROFILE_RESOURCE_499 = 495, PROFILE_RESOURCE_500 = 496, PROFILE_RESOURCE_502 = 498, PROFILE_RESOURCE_505 = 501, PROFILE_RESOURCE_506 = 502, PROFILE_RESOURCE_509 = 505 };
#elif defined(VERSION_EU_X)
enum { PROFILE_RESOURCE_498 = 502, PROFILE_RESOURCE_499 = 503, PROFILE_RESOURCE_500 = 504, PROFILE_RESOURCE_502 = 507, PROFILE_RESOURCE_505 = 509, PROFILE_RESOURCE_506 = 511, PROFILE_RESOURCE_509 = 513 };
#else
enum { PROFILE_RESOURCE_498 = 498, PROFILE_RESOURCE_499 = 499, PROFILE_RESOURCE_500 = 500, PROFILE_RESOURCE_502 = 502, PROFILE_RESOURCE_505 = 505, PROFILE_RESOURCE_506 = 506, PROFILE_RESOURCE_509 = 509 };
#endif


extern char g_longAndIntFormats[];

extern char g_profileStatisticsNumberFormat[];

extern int XStdio_FormatBuffer(void *, const char *, ...);

extern char *Match_UpdateRankText(s32);

extern s32 Achieve_CountEarnedAchievements(s32);

#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
#elif defined(VERSION_EU) || defined(VERSION_EU_X)
#include "COMMON/MENU_MATCH_GLOBALS.H"
#endif

extern TextEntry g_focusUnlockEntries[];



#include "COMMON/PROFILE_FIELDS.H"


void Focus_UpdateFocusCaption(void) {
    s32 index;
    s32 count;
    s32 text;
    if (((uintptr_t)(screen()->focus))== 0) {
#line 65
        Model_SetPreviewModel(&screen()->record, 0);
        return;
    }
    for (index = 0; index < 50; index++) {
        if (g_focusUnlockEntries[index].id == ((MenuActorInputView *)(screen()->focus))->input) {
#line 70
            if (mwui_enable_all_unlocks() || Defs_TestBit(g_localPlayerProfiles[screen()->activeSlot].achievementFlags, index) == 1) {
                text = 0;
                count = 0;
                switch (index) {
                case 36: text = 3701; break;
                case 37: text = 3702; break;
                case 38: text = 3703; break;
                case 39: text = 3704; break;
                case 40: text = 3705; break;
                case 41: text = 3706; break;
                case 42: text = 3707; break;
                case 43: text = 3708; break;
                case 44: text = 3709; break;
                case 45: text = 3710; break;
                case 46: text = 3711; break;
                case 47: text = 3712; break;
                case 48: text = 3713; break;
                case 49: text = 3714; break;
                default: text = 3700; count = index; break;
                }
                Model_SetPreviewModel(&screen()->record, text);
                Model_SetPreviewRenderFlags(&screen()->record, count);
                if (Cache_GetResourceActivityState() == 0) Cache_SetResourceActivityState(1);
            } else {
                Model_SetPreviewModel(&screen()->record, 0);
            }
            return;
        }
    }
}

/* Fills the player record screen for the selected record g_localPlayerProfiles[index]: shows the record's
   name in item 0x1F3 and its rank text from Match_UpdateRankText in item 0x1F2, and formats into the
   screen's text buffers the record's counters at 0x70, 0x6C and 0x74, the value Achieve_CountEarnedAchievements
   reports and the byte at 0x17 for items 0x1FD, 0x1F4, 0x1F6, 0x1F9 and 0x1FA, making each item
   visible through Widget_SetWidgetFlag08_EquipActivateequipmentpanel. */
void Focus_RefreshProfileStatistics(void) {
    SlotSelectionWidget *item;
    s32 score;

    item = Node_FindWidgetByResourceId(((void *)(screen()->root)), PROFILE_RESOURCE_499);
#line 111
    Widget_SetWidgetFlag08(item, 1);
    ((((MenuWidget *) item)->text) = (g_localPlayerProfiles[screen()->activeSlot].name));
#line 113
    item = Node_FindWidgetByResourceId(((void *)(screen()->root)), PROFILE_RESOURCE_498);
#line 114
    Widget_SetWidgetFlag08(item, 1);
    ((((MenuWidget *) item)->text) = (Match_UpdateRankText(screen()->activeSlot)));
#line 116
    item = Node_FindWidgetByResourceId(((void *)(screen()->root)), PROFILE_RESOURCE_509);
#line 117
    Widget_SetWidgetFlag08(item, 1);
    XStdio_FormatBuffer(screen()->kills, g_longAndIntFormats, g_localPlayerProfiles[screen()->activeSlot].statistics.kills);
    ((((MenuWidget *) item)->text) = (screen()->kills));
#line 120
    item = Node_FindWidgetByResourceId(((void *)(screen()->root)), PROFILE_RESOURCE_500);
#line 121
    Widget_SetWidgetFlag08(item, 1);
    XStdio_FormatBuffer(screen()->wins, g_longAndIntFormats, g_localPlayerProfiles[screen()->activeSlot].statistics.wins);
    ((((MenuWidget *) item)->text) = (screen()->wins));
#line 124
    item = Node_FindWidgetByResourceId(((void *)(screen()->root)), PROFILE_RESOURCE_502);
#line 125
    Widget_SetWidgetFlag08(item, 1);
    XStdio_FormatBuffer(screen()->deaths, g_longAndIntFormats, g_localPlayerProfiles[screen()->activeSlot].statistics.deaths);
    ((((MenuWidget *) item)->text) = (screen()->deaths));
#line 128
    score = Achieve_CountEarnedAchievements(screen()->activeSlot);
    item = Node_FindWidgetByResourceId(((void *)(screen()->root)), PROFILE_RESOURCE_505);
#line 130
    Widget_SetWidgetFlag08(item, 1);
    XStdio_FormatBuffer(screen()->score, g_profileStatisticsNumberFormat, score);
    ((((MenuWidget *) item)->text) = (screen()->score));
#line 133
    item = Node_FindWidgetByResourceId(((void *)(screen()->root)), PROFILE_RESOURCE_506);
#line 134
    Widget_SetWidgetFlag08(item, 1);
    XStdio_FormatBuffer(screen()->count, g_profileStatisticsNumberFormat, g_localPlayerProfiles[screen()->activeSlot].count);
    ((((MenuWidget *) item)->text) = (screen()->count));
#line 137
}

/* Sets the label text for the focused node: the text of its entry in the 50-entry id table when the
   current player's unlock bit for that entry is set, otherwise the default text; the European
   cartridges hold each entry's text per language and pick the current language's. */
void Focus_RefreshUnlockedFocusLabel(void) {
    s32 i;
    if (((uintptr_t)(screen()->focus))== 0) {
#line 145
        ((((MenuWidget *)(screen()->item510))->text) = (""));
#line 146
        return;
    }
    for (i = 0; i < 50; i++) {
        if (g_focusUnlockEntries[i].id == ((MenuActorInputView *)(screen()->focus))->input) {
#line 150
            if (mwui_enable_all_unlocks() || Defs_TestBit(g_localPlayerProfiles[screen()->activeSlot].achievementFlags, i) == 1) {
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
                ((((MenuWidget *)(screen()->item510))->text) = (((char *)(((void **)(g_focusUnlockEntries[i].text))[0]))));
#line 153
#elif defined(VERSION_EU) || defined(VERSION_EU_X)
                ((MenuWidget *)screen()->item510)->text = g_focusUnlockEntries[i].text[g_frontendScreenStatus.settings.language];
#endif
            } else {
                ((((MenuWidget *)(screen()->item510))->text) = (""));
#line 158
            }
            return;
        }
    }
}

void Focus_ShowUnlockedEntries(s32 style) {
    MenuWidget *node;
    s32 i;
    for (i = 0; i < 50; i++) {
        node = Node_FindWidgetByResourceId(((void *)(screen()->root)), (u16)g_focusUnlockEntries[i].id);
#line 169
        if (mwui_enable_all_unlocks() || Defs_TestBit(g_localPlayerProfiles[screen()->activeSlot].achievementFlags, i) == 1) {
            Widget_SetWidgetFlag08(node, 1);
            node->alpha = style;
        } else {
            Widget_SetWidgetFlag08(node, 0);
        }
    }
}

/* Find an occupied profile, wrapping at the last slot. */
void Focus_AdvanceActiveSlot(int *cursor) {
    int steps;

    steps = 0;
    do {
        (*cursor)++;
        if (*cursor >= 4) {
            *cursor = 0;
        }
        steps++;
        if (steps >= 6) {
            *cursor = -1;
            return;
        }
    } while (g_localPlayerProfiles[*cursor].player < 0);
}


/* Releases the object g_profileStatisticsScreen holds through Cache_FreeMemory, clears g_profileStatisticsScreen and returns zero.
 * The hub names g_profileStatisticsScreen as the menu block it points at; the release helper takes a plain pointer
 * and the clear stores a null word. */
s32 Focus_FreeMenuBlock(void) {
    Cache_FreeMemory(screen());
    ((g_profileStatisticsScreen) = (0));
    return 0;
}
