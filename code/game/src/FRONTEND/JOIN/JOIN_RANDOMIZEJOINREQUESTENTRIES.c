/* Deals out random rewards for count entries at difficulty level: starts every entry at 5 points
   from the level's budget in g_rewardScoreBudgets, then for up to 10001 random picks doubles an entry below
   20 points while the budget covers it; each entry then records mode 4 and its tier (points / 10)
   in g_joinRequestEntries and draws random tier items from the seventeen per tier in
   g_rewardItemTiers, copying the item's name in the current language, until it gets one that exists. */
#include <stdio.h>
#include "TYPES.H"
#include "include_asm.h"
#include "FRONTEND/JOIN_RANDOMIZEJOINREQUESTENTRIES.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"

extern s32 Graphu64_NextRandom(void);

/* Fills a join request with a tier and a random model of that tier that exists. */
static void deal_request(struct PlayerJoinRequestEntry *entry, s32 tier) {
    s32 pick;

    entry->word8 = 4;
    entry->variant = tier;
    entry->variantC = tier;
    do {
        pick = Graphu64_NextRandom() % 17;
        entry->id = g_rewardItemTiers[tier * 17 + pick].id;
        (void)snprintf(entry->name, sizeof entry->name, "%s",
                       g_rewardItemTiers[tier * 17 + pick].text[g_gameSettings.language]);
    } while (entry->id == -1);
}

void Join_SpreadJoinRequestEntries(s32 count) {
    s32 tiers[3] = {0, 1, 2};
    s32 i;

    if (count <= 0 || count > 3) {
        return;
    }
    for (i = 0; i < count; i++) {
        const s32 place = i + Graphu64_NextRandom() % (3 - i);
        const s32 tier = tiers[place];
        tiers[place] = tiers[i];
        deal_request(&g_joinRequestEntries[i], tier);
    }
}

void Join_RandomizeJoinRequestEntries(s32 count, s32 level) {
    s32 points[3];
    s32 *p;
    s32 budget;
    s32 i;
    s32 *entry;
    s32 value;
    s32 last;

    /* Three join requests and five difficulty levels. */
    if (count <= 0 || count > 3 || level < 0 || level >= 5) {
        return;
    }
    for (i = 2, p = points + i; i >= 0; i--) {
        *p-- = 0;
    }
    last = count - 1;
    budget = g_rewardScoreBudgets[level][last];
    for (i = 0; i < count; i++) {
        points[i] = 5;
        budget -= 5;
    }
    i = 0;
    while (budget > 0) {
        entry = &points[Graphu64_NextRandom() % count];
        value = *entry;
        if (value < 20 && budget >= value) {
            *entry = value * 2;
            budget -= value;
        }
        if (++i >= 10001) {
            break;
        }
    }
    for (i = 0; i < count; i++) {
        deal_request(&g_joinRequestEntries[i], points[i] / 10);
    }
}
