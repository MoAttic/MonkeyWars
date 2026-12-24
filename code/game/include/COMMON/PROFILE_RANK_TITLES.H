#ifndef COMMON_PROFILE_RANK_TITLES_H
#define COMMON_PROFILE_RANK_TITLES_H

/* The titles a profile earns with its achievements, lowest rank first, in the order the game stores them.
 * Match_UpdateRankText picks the rank. */
enum { PROFILE_RANK_COUNT = 20 };

extern char *g_profileRankTitles[PROFILE_RANK_COUNT];
#endif
