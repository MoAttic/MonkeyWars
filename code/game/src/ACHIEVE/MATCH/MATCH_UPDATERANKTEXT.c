#include <string.h>
#include "include_asm.h"
#include "COMMON/LONE/G_LANGUAGEINDEX.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_RANK_TITLES.H"
#include "COMMON/RUNTIME_GLOBALS.H"


#include "TYPES.H"

#include "COMMON/PROFILE_FIELDS.H"
#include "ACHIEVE/MATCH/MATCH_UPDATERANKTEXT.H"
#define g_profileAchievementCountRows ((s32 (*)[100])(void *)(ProfileStorage() + 0x70))


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileAchievementCounters ((u8 *)(ProfileStorage() + 0x26))


#include "COMMON/PROFILE_FIELDS.H"
#define g_matchAchievementQualificationFlagA (*((s8 *)(SettingsStorage() + 0x24)))


#include "COMMON/PROFILE_FIELDS.H"
#define g_matchAchievementQualificationFlagB (*((s8 *)(SettingsStorage() + 0x25)))

extern s32 g_playerCountedShots[];
/* Whether a match counts for the levels of a profile: two people fired enough shots in it. A match that sets neither
 * qualification flag never counts. */
static bool match_qualifies(void) {
    s32 count = 0;
    if (g_matchAchievementQualificationFlagA <= 0 && g_matchAchievementQualificationFlagB <= 0) {
        return false;
    }
    for (s32 i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *rec = &g_gameSettings.playerSettings[i];
        if (rec->enabled == 1 && rec->locked != rec->enabled && g_playerCountedShots[i] >= 76) {
            count++;
        }
    }
    return count >= 2;
}

/* Increment the capped player match count and eligible level count. */
void Match_UpdateMatchCounters(s32 playerIndex, s32 counterIndex) {
    s32 value;
    enum { CARTRIDGE_LEVELS = 36 };
    if (playerIndex < 0 || playerIndex >= (s32)(sizeof g_localPlayerProfiles / sizeof g_localPlayerProfiles[0])) {
        return;
    }
    /* A match on a pack arena writes nothing to a profile. */
    if (counterIndex >= CARTRIDGE_LEVELS) {
        return;
    }
    if (g_gameSettings.playerSettings[playerIndex].locked == 1) {
        return;
    }
    /* The count comes from the card and may hold any value, so it is capped before it is raised. */
    value = g_profileAchievementCountRows[playerIndex][0];
    g_profileAchievementCountRows[playerIndex][0] = value < 99999 ? value + 1 : 99999;
    if (match_qualifies() && counterIndex >= 0 && counterIndex < (s32)sizeof g_localPlayerProfiles[0].plays) {
        if (g_gameSettings.laps >= 10 || g_gameSettings.players >= 10) {
            value = g_profileAchievementCounters[counterIndex + playerIndex * 400] + 1;
            if (value >= 6) {
                g_profileAchievementCounters[counterIndex + playerIndex * 400] = 5;
            } else {
                g_profileAchievementCounters[counterIndex + playerIndex * 400] = (u8)value;
            }
        }
    }
}


/* Count achievements, store the rank, and select its version-specific title. */

extern s32 Defs_TestBit(void *bitArray, s32 index);

#if defined(VERSION_EU) || defined(VERSION_EU_X)
extern void *g_profileRank0LocalizedTitles[];
extern void *g_profileRank1LocalizedTitles[];
extern void *g_profileRank2LocalizedTitles[];
extern void *g_profileRank3LocalizedTitles[];
extern void *g_profileRank4LocalizedTitles[];
extern void *g_profileRank5LocalizedTitles[];
extern void *g_profileRank6LocalizedTitles[];
extern void *g_profileRank7LocalizedTitles[];
extern void *g_profileRank8LocalizedTitles[];
extern void *g_profileRank9LocalizedTitles[];
extern void *g_profileRank10LocalizedTitles[];
extern void *g_profileRank11LocalizedTitles[];
extern void *g_profileRank12LocalizedTitles[];
extern void *g_profileRank13LocalizedTitles[];
extern void *g_profileRank14LocalizedTitles[];
extern void *g_profileRank15LocalizedTitles[];
extern void *g_profileRank16LocalizedTitles[];
extern void *g_profileRank17LocalizedTitles[];
extern char *g_profileRank18LocalizedTitles[];
extern void *g_profileRank19LocalizedTitles[];
#endif

/* The title of a rank in the language of the game. */
static char *rank_title(s32 rank) {
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
    return g_profileRankTitles[rank];
#elif defined(VERSION_EU) || defined(VERSION_EU_X)
    static void *const *const titles[] = {
        g_profileRank0LocalizedTitles,  g_profileRank1LocalizedTitles,  g_profileRank2LocalizedTitles,
        g_profileRank3LocalizedTitles,  g_profileRank4LocalizedTitles,  g_profileRank5LocalizedTitles,
        g_profileRank6LocalizedTitles,  g_profileRank7LocalizedTitles,  g_profileRank8LocalizedTitles,
        g_profileRank9LocalizedTitles,  g_profileRank10LocalizedTitles, g_profileRank11LocalizedTitles,
        g_profileRank12LocalizedTitles, g_profileRank13LocalizedTitles, g_profileRank14LocalizedTitles,
        g_profileRank15LocalizedTitles, g_profileRank16LocalizedTitles, g_profileRank17LocalizedTitles,
        (void *const *)g_profileRank18LocalizedTitles, g_profileRank19LocalizedTitles,
    };
    return titles[rank][g_languageIndex];
#endif
}

/* The rank of a player with a number of achievements: one step for each entry of the table that the number reaches. */
static s32 rank_for(s32 achievements) {
    static const u8 reached[] = {2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 25, 28, 31, 34, 37, 40, 45, 50};
    s32 rank = 0;
    while (rank < (s32)sizeof reached && achievements >= reached[rank]) {
        rank++;
    }
    return rank;
}

/* The rank a record has earned, from the achievements it holds. */
static s32 rank_of(const Profile *profile) {
    enum { ACHIEVEMENTS = 50 };
    u8 flags[sizeof profile->achievementFlags]; /* the bit test takes a writable array */
    s32 count = 0;
    memcpy(flags, profile->achievementFlags, sizeof flags);
    for (s32 i = 0; i < ACHIEVEMENTS; i++) {
        if (Defs_TestBit(flags, i) == 1) {
            count++;
        }
    }
    return rank_for(count);
}

/* The title of the rank of a record, which is not written. */
char *Match_RankTitleOf(const Profile *profile) {
    return rank_title(rank_of(profile));
}

char *Match_UpdateRankText(s32 index) {
    if (index < 0 || index >= IN_PLAYERS) {
        return rank_title(0);
    }
    const s32 rank = rank_of(&g_localPlayerProfiles[index]);
    g_localPlayerProfiles[index].rank = (u8)rank;
    return rank_title(rank);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
