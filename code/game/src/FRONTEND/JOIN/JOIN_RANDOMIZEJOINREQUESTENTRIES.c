/* Deals out random rewards for count entries at difficulty level: starts every entry at 5 points
   from the level's budget in g_rewardScoreBudgets, then for up to 10001 random picks doubles an entry below
   20 points while the budget covers it; each entry then records mode 4 and its tier (points / 10)
   in g_joinRequestEntries and draws random tier items from the seventeen per tier in
   g_rewardItemTiers, copying the item's name in the current language, until it gets one that exists. */
#include "qcommon/com_format.h"
#include "TYPES.H"
#include "include_asm.h"
#include "FRONTEND/JOIN_RANDOMIZEJOINREQUESTENTRIES.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"

extern s32 Graphu64_NextRandom(void);

/* The skins of a character. The name table has a row of seventeen names for each. */
enum { JOIN_SKINS = 3 };

/* Fills a join request with a tier, a random model of that tier that exists and a random skin, whose name it takes. The skin says
   nothing of the tier. */
static void deal_request(struct PlayerJoinRequestEntry *entry, s32 tier) {
    const s32 skin = Graphu64_NextRandom() % JOIN_SKINS;
    s32 pick;

    entry->word8 = 4;
    entry->variant = tier;
    entry->variantC = skin;
    do {
        pick = Graphu64_NextRandom() % 17;
        entry->id = g_rewardItemTiers[tier * 17 + pick].id;
        Com_Text(entry->name, sizeof entry->name, "%s",
                 g_rewardItemTiers[skin * 17 + pick].text[g_gameSettings.language]);
    } while (entry->id == -1);
}

void Join_SpreadJoinRequestEntries(s32 count) {
    s32 tiers[3] = {0, 1, 2};
    s32 i;

    if (count <= 0 || count > JOIN_REQUESTS) {
        return;
    }
    /* Each three bots in a row hold every tier once. A draw only moves the tiers, so the next three start from any order. */
    for (i = 0; i < count; i++) {
        const s32 at = i % 3;
        const s32 place = at + Graphu64_NextRandom() % (3 - at);
        const s32 tier = tiers[place];
        tiers[place] = tiers[at];
        tiers[at] = tier;
        deal_request(&g_joinRequestEntries[i], tier);
    }
}

s32 Join_Budget(s32 level, s32 count) {
    enum { LEVELS = 5, COLUMNS = 5 };

    const bool known = level >= 0 && level < LEVELS;
    if (!known || count <= 0 || count > JOIN_REQUESTS) {
        return 0;
    }
    /* The table ends at five bots. More of them spend its last column again for each five. */
    const s32 rest = (count - 1) % COLUMNS;
    return (count - 1) / COLUMNS * g_rewardScoreBudgets[level][COLUMNS - 1] + g_rewardScoreBudgets[level][rest];
}

void Join_RandomizeJoinRequestEntries(s32 count, s32 level) {
    s32 points[JOIN_REQUESTS];
    s32 budget;
    s32 i;
    s32 *entry;
    s32 value;

    budget = Join_Budget(level, count);
    if (budget == 0) {
        return;
    }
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
