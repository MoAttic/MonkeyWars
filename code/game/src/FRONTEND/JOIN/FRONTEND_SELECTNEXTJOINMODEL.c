#include "PORT/STORAGE_VIEW.H"
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#define FromTabBotOptions(owner) NativeOptions_IsTabBotParent(owner)
#else
#define FromTabBotOptions(owner) owner == 22
#endif
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/REQUESTRECAT10.H"
#include "TYPES.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"

/* 8040C640_6.CPP */
#if defined(VERSION_US)
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
extern ResidentEventHandlerEntry g_joinOptionsEventHandlers[];

s32 Frontend_DispatchUsJoinOptionsEvent(ActorDefinitionHeader *actor, s32 event, s32 eventData, s32 eventValue, s32 eventContext) {
    s32 index;
    index = 0;
    if (g_joinOptionsEventHandlers[index].handler != 0) {
        do {
            if (g_joinOptionsEventHandlers[index].event == event) {
                if (g_joinOptionsEventHandlers[index].actorKind == actor->character || g_joinOptionsEventHandlers[index].actorKind == 30000) {
                    return g_joinOptionsEventHandlers[index].handler(actor, event, eventData, eventValue, eventContext);
                }
            }
            index++;
        } while (g_joinOptionsEventHandlers[index].handler != 0);
    }
    return 0;
}
#endif

#if defined(VERSION_US)
char s_FrontendSelectnextjoinmodelIANIMGText[8] =
    "I_ANIM_G";
#endif

/* 8041DF04_5.CPP */
#if !(defined(VERSION_US))
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif

/* Steps the model of the join request the screen g_courseOptionsScreen edits (index at 0x14) back on event 1
   unless Menu_GetPreviousScreenOwner reports 0x16: calls MarkMenuEventHandled, finds the request's place in the 3 by 17
   model table g_rewardItemTiers through Join_FindJoinModelIndex, walks back through its variants and, before the
   first, to the last variant of the previous model (wrapping to the last), skipping entries whose
   id is -1, then stores the variant at 0x4 and 0xC and the id at 0x0 of the 28-byte request in
   g_joinRequestEntries, copies the name of the entry the found id selects in that variant row to 0x10, redraws through Join_UpdateJoinRequestDisplay and plays sound
   0xE81. Returns zero. */

#if !RAGE_NATIVE_SETTINGS
#line 49
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_courseOptionsScreen;
#else
#line 59
extern GUEST_PTR_FIELD(void *) g_courseOptionsScreen;
#define g_courseOptionsScreen STORAGE_VIEW(g_courseOptionsScreen, struct LinkedWorldFlagsView *)
#endif
extern unsigned int g_rewardItemTiers[102];
#define g_rewardItemTiers STORAGE_VIEW(g_rewardItemTiers, struct TextEntry [][17])
extern void MarkMenuEventHandled(void);
extern void XPlus_CopyString(char *, char *);

s32 Frontend_SelectPreviousJoinModel(void *unused0, void *unused1, void *unused2, s32 event) {
    s32 variant;
    s32 model;
    s32 id;

    if (event != 1) {
        return 0;
    }
    MarkMenuEventHandled();
    if (FromTabBotOptions(Menu_GetPreviousScreenOwner(0))) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    variant = g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].variant;
#else
#line 76
    variant = g_joinRequestEntries[g_courseOptionsScreen->flags].variant;
#endif
#if __SIZEOF_POINTER__ > 4
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].id);
#else
#line 77
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[g_courseOptionsScreen->flags].id);
#endif
    do {
        variant--;
        if (variant < 0) {
            variant = 2;
            model--;
            if (model < 0) {
                model = 16;
            }
        }
        id = g_rewardItemTiers[variant][model].id;
    } while (id == -1);
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].variant = variant;
#else
#line 89
    g_joinRequestEntries[g_courseOptionsScreen->flags].variant = variant;
#endif
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].id = id;
#else
#line 90
    g_joinRequestEntries[g_courseOptionsScreen->flags].id = id;
#endif
#if __SIZEOF_POINTER__ > 4
    XPlus_CopyString(g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].name,
#else
#line 91
    XPlus_CopyString(g_joinRequestEntries[g_courseOptionsScreen->flags].name,
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        g_rewardItemTiers[variant][id].text[g_languageIndex]
#else
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(*GUEST_GET(g_rewardItemTiers[variant][id].text, N64cGuestPtr *), char *)
#else
#line 86
        *g_rewardItemTiers[variant][id].text
#endif
#line 87
#endif
    );
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].variantC = variant;
#else
#line 89
    g_joinRequestEntries[g_courseOptionsScreen->flags].variantC = variant;
#endif
#if __SIZEOF_POINTER__ > 4
    Join_UpdateJoinRequestDisplay(GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags);
#else
#line 90
    Join_UpdateJoinRequestDisplay(g_courseOptionsScreen->flags);
#endif
    SoundElement_PlayFlatSound(3713);
    return 0;
}

#if defined(VERSION_EU) || defined(VERSION_EU_X)
#endif

/* Steps the model of the join request the screen g_courseOptionsScreen edits (index at 0x14) forward on event 1
   unless Menu_GetPreviousScreenOwner reports 0x16: calls MarkMenuEventHandled, finds the request's place in the 3 by 17
   model table g_rewardItemTiers through Join_FindJoinModelIndex, walks forward through its variants and, past the
   last, to the first variant of the next model (wrapping to the first), skipping entries whose
   id is -1, then stores the variant at 0x4 and 0xC and the id at 0x0 of the 28-byte request in
   g_joinRequestEntries, copies the name of the entry the found id selects in that variant row to 0x10, redraws through Join_UpdateJoinRequestDisplay and plays sound
   0xE81. Returns zero. Adapted from Frontend_SelectPreviousJoinModel with the walk direction reversed. */

s32 Frontend_SelectNextJoinModel(void *unused0, void *unused1, void *unused2, s32 event) {
    s32 variant;
    s32 model;
    s32 id;

    if (event != 1) {
        return 0;
    }
    MarkMenuEventHandled();
    if (FromTabBotOptions(Menu_GetPreviousScreenOwner(0))) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    variant = g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].variant;
#else
#line 118
    variant = g_joinRequestEntries[g_courseOptionsScreen->flags].variant;
#endif
#if __SIZEOF_POINTER__ > 4
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].id);
#else
#line 119
    model = Join_FindJoinModelIndex(variant, g_joinRequestEntries[g_courseOptionsScreen->flags].id);
#endif
    do {
        variant++;
        if (variant >= 3) {
            variant = 0;
            model++;
            if (model >= 17) {
                model = 0;
            }
        }
        id = g_rewardItemTiers[variant][model].id;
    } while (id == -1);
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].variant = variant;
#else
#line 131
    g_joinRequestEntries[g_courseOptionsScreen->flags].variant = variant;
#endif
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].id = id;
#else
#line 132
    g_joinRequestEntries[g_courseOptionsScreen->flags].id = id;
#endif
#if __SIZEOF_POINTER__ > 4
    XPlus_CopyString(g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].name,
#else
#line 133
    XPlus_CopyString(g_joinRequestEntries[g_courseOptionsScreen->flags].name,
#endif
#if defined(VERSION_EU) || defined(VERSION_EU_X)
        g_rewardItemTiers[variant][id].text[g_languageIndex]
#else
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(*GUEST_GET(g_rewardItemTiers[variant][id].text, N64cGuestPtr *), char *)
#else
#line 137
        *g_rewardItemTiers[variant][id].text
#endif
#line 138
#endif
    );
#if __SIZEOF_POINTER__ > 4
    g_joinRequestEntries[GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags].variantC = variant;
#else
#line 140
    g_joinRequestEntries[g_courseOptionsScreen->flags].variantC = variant;
#endif
#if __SIZEOF_POINTER__ > 4
    id = GUEST_GET(g_courseOptionsScreen, struct LinkedWorldFlagsView *)->flags;
#else
#line 141
    id = g_courseOptionsScreen->flags;
#endif
    Join_UpdateJoinRequestDisplay(id);
    SoundElement_PlayFlatSound(3713);
    return 0;
}
#endif
